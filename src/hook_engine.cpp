#include "hook_engine.h"
#include "log.h"

#include <tlhelp32.h>

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstring>

namespace arena_ui {

std::atomic<std::int32_t> g_activeDetours{0};

bool WaitForDetoursToDrain(std::uint32_t timeoutMs) {
    if (g_activeDetours.load(std::memory_order_acquire) <= 0) {
        return true;
    }
    if (timeoutMs == 0U) {
        return false;
    }
    const ULONGLONG deadline = GetTickCount64() + static_cast<ULONGLONG>(timeoutMs);
    for (;;) {
        if (g_activeDetours.load(std::memory_order_acquire) <= 0) {
            return true;
        }
        if (GetTickCount64() >= deadline) {
            return g_activeDetours.load(std::memory_order_acquire) <= 0;
        }
        Sleep(1);
    }
}

namespace {

bool WriteExecMemRaw(std::uintptr_t addr, const void* src, std::size_t n) {
    DWORD oldProt = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), n, PAGE_EXECUTE_READWRITE, &oldProt)) {
        return false;
    }
    std::memcpy(reinterpret_cast<void*>(addr), src, n);
    DWORD dummy = 0;
    VirtualProtect(reinterpret_cast<void*>(addr), n, oldProt, &dummy);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(addr), n);
    return true;
}

class ScopedSuspendOtherThreads {
public:
    static constexpr std::size_t kMaxThreads = 512U;

    ScopedSuspendOtherThreads() = default;
    ~ScopedSuspendOtherThreads() { ResumeAll(); }

    ScopedSuspendOtherThreads(const ScopedSuspendOtherThreads&) = delete;
    ScopedSuspendOtherThreads& operator=(const ScopedSuspendOtherThreads&) = delete;

    bool SuspendAll() {
        ResumeAll();

        const DWORD selfPid = GetCurrentProcessId();
        const DWORD selfTid = GetCurrentThreadId();

        DWORD tids[kMaxThreads] = {};
        std::size_t tidCount = 0U;

        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) {
            return false;
        }

        THREADENTRY32 te{};
        te.dwSize = sizeof(te);
        if (Thread32First(snap, &te)) {
            constexpr DWORD kMinTeSize =
                static_cast<DWORD>(offsetof(THREADENTRY32, th32OwnerProcessID) + sizeof(te.th32OwnerProcessID));
            do {
                if (te.dwSize >= kMinTeSize &&
                    te.th32OwnerProcessID == selfPid &&
                    te.th32ThreadID != selfTid) {
                    if (tidCount < kMaxThreads) {
                        tids[tidCount++] = te.th32ThreadID;
                    }
                }
                te.dwSize = sizeof(te);
            } while (Thread32Next(snap, &te));
        }
        CloseHandle(snap);

        for (std::size_t i = 0U; i < tidCount; ++i) {
            HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | SYNCHRONIZE, FALSE, tids[i]);
            if (!hThread) {
                continue;
            }
            if (SuspendThread(hThread) == static_cast<DWORD>(-1)) {
                CloseHandle(hThread);
                continue;
            }
            handles_[count_++] = hThread;
        }
        return true;
    }

    bool HasRipInRange(std::uintptr_t rangeStart, std::size_t rangeLen) const {
        const std::uintptr_t rangeEnd = rangeStart + rangeLen;
        for (std::size_t i = 0U; i < count_; ++i) {
            alignas(16) CONTEXT ctx{};
            ctx.ContextFlags = CONTEXT_CONTROL;
            if (!GetThreadContext(handles_[i], &ctx)) {
                if (WaitForSingleObject(handles_[i], 0) != WAIT_OBJECT_0) {
                    return true;
                }
                continue;
            }
            const std::uintptr_t rip = static_cast<std::uintptr_t>(ctx.Rip);
            if (rip >= rangeStart && rip < rangeEnd) {
                return true;
            }
        }
        return false;
    }

    void ResumeAll() {
        for (std::size_t i = 0U; i < count_; ++i) {
            if (handles_[i]) {
                ResumeThread(handles_[i]);
                CloseHandle(handles_[i]);
                handles_[i] = nullptr;
            }
        }
        count_ = 0U;
    }

private:
    HANDLE      handles_[kMaxThreads] = {};
    std::size_t count_ = 0U;
};

enum class WriteExecResult {
    Ok,
    ContentChanged,
    Failed,
};

WriteExecResult WriteExecMemChecked(std::uintptr_t addr, const void* expected,
                                    const void* src, std::size_t n) {
    if (!addr || !src || n == 0U) {
        return WriteExecResult::Failed;
    }

    constexpr int kMaxAttempts = 16;
    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        ScopedSuspendOtherThreads suspender;
        if (!suspender.SuspendAll()) {
            if (expected && std::memcmp(reinterpret_cast<const void*>(addr), expected, n) != 0) {
                return WriteExecResult::ContentChanged;
            }
            return WriteExecMemRaw(addr, src, n) ? WriteExecResult::Ok : WriteExecResult::Failed;
        }
        if (!suspender.HasRipInRange(addr, n)) {
            if (expected && std::memcmp(reinterpret_cast<const void*>(addr), expected, n) != 0) {
                return WriteExecResult::ContentChanged;
            }
            return WriteExecMemRaw(addr, src, n) ? WriteExecResult::Ok : WriteExecResult::Failed;
        }
        suspender.ResumeAll();
        SwitchToThread();
    }

    Logf("[HOOK] WriteExecMem aborted after %d RIP-conflict retries @ 0x%llX (len=%zu)",
         kMaxAttempts, static_cast<unsigned long long>(addr), n);
    return WriteExecResult::Failed;
}

void EmitAbsJmp(std::uint8_t* dst, std::uintptr_t target) {
    dst[0] = 0xFFU;
    dst[1] = 0x25U;
    dst[2] = 0x00U;
    dst[3] = 0x00U;
    dst[4] = 0x00U;
    dst[5] = 0x00U;
    std::memcpy(dst + 6, &target, sizeof(target));
}

bool TryMakeRel32(std::uintptr_t insnSite, std::uintptr_t target, std::int32_t& outRel32) {
    const std::intptr_t rel = static_cast<std::intptr_t>(target) - static_cast<std::intptr_t>(insnSite + 5U);
    if (rel < static_cast<std::intptr_t>(INT32_MIN) || rel > static_cast<std::intptr_t>(INT32_MAX)) {
        return false;
    }
    outRel32 = static_cast<std::int32_t>(rel);
    return true;
}

void LogPrologueMismatch(const char* name, std::uintptr_t site, const std::uint8_t* code, std::size_t n) {
    char hex[128] = {};
    std::size_t pos = 0U;
    const std::size_t lim = (n < 16U) ? n : 16U;
    for (std::size_t i = 0U; i < lim && pos + 4 < sizeof(hex); ++i) {
        const int w = std::snprintf(hex + pos, sizeof(hex) - pos, "%s%02X", (i > 0U) ? " " : "", code[i]);
        if (w > 0) pos += static_cast<std::size_t>(w);
    }
    Logf("[HOOK] Prologue mismatch on %s @ 0x%llX (got: %s)",
         name, static_cast<unsigned long long>(site), hex);
}

std::uintptr_t GetModuleSpanEnd(std::uintptr_t modBase) {
    if (modBase == 0U) return 0U;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(modBase), &mbi, sizeof(mbi)) != 0U &&
        mbi.State == MEM_COMMIT && mbi.RegionSize >= 0x1000U) {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(modBase);
        if (dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew >= 0 && dos->e_lfanew < 0x1000) {
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
                modBase + static_cast<std::uintptr_t>(dos->e_lfanew));
            if (nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.SizeOfImage >= 0x1000U) {
                return modBase + static_cast<std::uintptr_t>(nt->OptionalHeader.SizeOfImage);
            }
        }
    }
    return modBase + 0x05600000ULL;
}

} // namespace

bool HookArena::Init(std::uintptr_t modBase, std::size_t size) {
    if (size == 0U) return false;
    if (base_) return true;

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    const std::uintptr_t gran  = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000ULL;
    const std::uintptr_t sysLo = reinterpret_cast<std::uintptr_t>(si.lpMinimumApplicationAddress);
    const std::uintptr_t sysHi = reinterpret_cast<std::uintptr_t>(si.lpMaximumApplicationAddress);

    if (modBase == 0U) {
        void* p = VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!p) return false;
        base_ = static_cast<std::uint8_t*>(p);
        cap_  = size;
        used_ = 0U;
        return true;
    }

    const std::uintptr_t modEnd = GetModuleSpanEnd(modBase);
    constexpr std::uintptr_t kSafeRelSpan = 0x7E000000ULL;

    std::uintptr_t minAddr = (modEnd > kSafeRelSpan) ? (modEnd - kSafeRelSpan) : gran;
    minAddr = (std::max)(minAddr, (std::max)(gran, sysLo));

    std::uintptr_t maxAddr = (modBase <= (UINTPTR_MAX - kSafeRelSpan)) ? (modBase + kSafeRelSpan) : sysHi;
    maxAddr = (std::min)(maxAddr, sysHi);

    if (maxAddr <= minAddr + size) {
        Logf("[HOOK] HookArena::Init failed: invalid +/-2GB window [0x%llX, 0x%llX) for exe=[0x%llX, 0x%llX)",
             static_cast<unsigned long long>(minAddr),
             static_cast<unsigned long long>(maxAddr),
             static_cast<unsigned long long>(modBase),
             static_cast<unsigned long long>(modEnd));
        return false;
    }

    std::uintptr_t chosen = 0U;

    // Pass 1: Upward VirtualQuery scan starting immediately at modEnd
    std::uintptr_t cur = (std::max)(modEnd, minAddr);
    for (int iter = 0; iter < 500000 && cur + size <= maxAddr; ++iter) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(reinterpret_cast<LPCVOID>(cur), &mbi, sizeof(mbi)) == 0U) {
            break;
        }
        const auto regBase = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress);
        const auto regEnd  = regBase + mbi.RegionSize;
        if (mbi.State == MEM_FREE) {
            const std::uintptr_t lo = (std::max)(minAddr, regBase);
            const std::uintptr_t hi = (std::min)(maxAddr, regEnd);
            std::uintptr_t cand = (lo + gran - 1ULL) & ~(gran - 1ULL);
            for (int tries = 0; tries < 4096 && cand + size <= hi; ++tries) {
                void* p = VirtualAlloc(reinterpret_cast<void*>(cand), size,
                                       MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (p) {
                    chosen = reinterpret_cast<std::uintptr_t>(p);
                    break;
                }
                cand += gran;
            }
            if (chosen != 0U) break;
        }
        if (regEnd <= cur || regEnd >= maxAddr) break;
        cur = regEnd;
    }

    // Pass 2: Downward VirtualQuery scan starting from modBase
    if (chosen == 0U) {
        cur = (std::min)(modBase, maxAddr);
        for (int iter = 0; iter < 500000 && cur > minAddr; ++iter) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(reinterpret_cast<LPCVOID>(cur - 1U), &mbi, sizeof(mbi)) == 0U) {
                break;
            }
            const auto regBase = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress);
            const auto regEnd  = regBase + mbi.RegionSize;
            if (mbi.State == MEM_FREE) {
                const std::uintptr_t lo = (std::max)(minAddr, regBase);
                const std::uintptr_t hi = (std::min)(cur, regEnd);
                if (hi >= lo + size) {
                    std::uintptr_t cand = (hi - size) & ~(gran - 1ULL);
                    for (int tries = 0; tries < 4096 && cand >= lo; ++tries) {
                        if (cand + size <= hi) {
                            void* p = VirtualAlloc(reinterpret_cast<void*>(cand), size,
                                                   MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                            if (p) {
                                chosen = reinterpret_cast<std::uintptr_t>(p);
                                break;
                            }
                        }
                        if (cand < gran) break;
                        cand -= gran;
                    }
                    if (chosen != 0U) break;
                }
            }
            if (regBase <= minAddr || regBase >= cur) break;
            cur = regBase;
        }
    }

    // Pass 3: Bounded OS-chosen fallback validated strictly inside [minAddr, maxAddr)
    if (chosen == 0U) {
        void* rejected[32] = {};
        int rejectedCount = 0;
        for (int probe = 0; probe < 32; ++probe) {
            void* p = VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (!p) break;
            const auto addr = reinterpret_cast<std::uintptr_t>(p);
            if (addr >= minAddr && addr + size <= maxAddr) {
                chosen = addr;
                break;
            }
            rejected[rejectedCount++] = p;
        }
        for (int i = 0; i < rejectedCount; ++i) {
            VirtualFree(rejected[i], 0U, MEM_RELEASE);
        }
    }

    if (chosen != 0U) {
        base_ = reinterpret_cast<std::uint8_t*>(chosen);
        cap_  = size;
        used_ = 0U;
        const auto deltaMb = static_cast<long long>(
            (static_cast<std::int64_t>(chosen) - static_cast<std::int64_t>(modBase)) / (1024LL * 1024LL));
        Logf("[HOOK] HookArena allocated @ 0x%llX (size=0x%zX, delta=%+lld MB from exeBase=0x%llX, exeEnd=0x%llX)",
             static_cast<unsigned long long>(chosen), size, deltaMb,
             static_cast<unsigned long long>(modBase),
             static_cast<unsigned long long>(modEnd));
        return true;
    }

    Logf("[HOOK] HookArena::Init failed: no free +/-2GB region in [0x%llX, 0x%llX) for exe=[0x%llX, 0x%llX)",
         static_cast<unsigned long long>(minAddr),
         static_cast<unsigned long long>(maxAddr),
         static_cast<unsigned long long>(modBase),
         static_cast<unsigned long long>(modEnd));
    return false;
}

std::uint8_t* HookArena::Alloc(std::size_t n) {
    const std::size_t aligned = (used_ + 15U) & ~std::size_t(15U);
    if (!base_ || aligned + n > cap_) return nullptr;
    std::uint8_t* p = base_ + aligned;
    used_ = aligned + n;
    return p;
}

void HookArena::Shutdown() {
    if (base_) {
        VirtualFree(base_, 0, MEM_RELEASE);
        base_ = nullptr;
        cap_ = used_ = 0U;
    }
}

bool InstallChainSafeHook(HookArena& arena, InlineHook& h, const char* name,
                          std::uintptr_t site, const std::uint8_t* expected,
                          std::size_t verifyLen, std::size_t copyLen,
                          void* detour, void** outOrig) {
    auto resetHook = [&]() {
        h.name = name;
        h.site = site;
        h.patchLen = 0U;
        h.trampoline = nullptr;
        h.relay = nullptr;
        h.installed = false;
        if (outOrig) *outOrig = nullptr;
    };
    resetHook();

    if (!name || !site || !expected || !detour || verifyLen == 0U ||
        copyLen < 5U || copyLen > sizeof(h.orig)) {
        Logf("[HOOK] Invalid parameters for %s", name ? name : "<null>");
        return false;
    }

    const auto* code = reinterpret_cast<const std::uint8_t*>(site);
    constexpr int kMaxRaceRetries = 4;

    for (int attempt = 0; attempt < kMaxRaceRetries; ++attempt) {
        resetHook();

        if (std::memcmp(code, expected, verifyLen) == 0) {
            std::memcpy(h.orig, code, copyLen);
            std::uint8_t* tramp = arena.Alloc(copyLen + 14U);
            std::uint8_t* relay = arena.Alloc(14U);
            if (!tramp || !relay) {
                Logf("[HOOK] Arena alloc failed for %s", name);
                return false;
            }
            std::memcpy(tramp, h.orig, copyLen);
            EmitAbsJmp(tramp + copyLen, site + copyLen);
            EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
            FlushInstructionCache(GetCurrentProcess(), tramp, copyLen + 14U);
            FlushInstructionCache(GetCurrentProcess(), relay, 14U);

            std::uint8_t patch[sizeof(h.orig)] = {};
            std::memset(patch, 0x90, copyLen);

            std::int32_t rel32 = 0;
            bool usedRel5 = false;
            if (TryMakeRel32(site, reinterpret_cast<std::uintptr_t>(relay), rel32)) {
                patch[0] = 0xE9U;
                std::memcpy(patch + 1, &rel32, sizeof(rel32));
                usedRel5 = true;
            } else if (copyLen >= 14U) {
                EmitAbsJmp(patch, reinterpret_cast<std::uintptr_t>(relay));
            } else {
                Logf("[HOOK] Relay out of +/-2GB range for %s (copyLen=%zu < 14)", name, copyLen);
                return false;
            }

            std::memcpy(h.written, patch, copyLen);
            h.patchLen = copyLen;
            h.trampoline = tramp;
            h.relay = relay;
            if (outOrig) *outOrig = tramp;

            const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, copyLen);
            if (wr == WriteExecResult::ContentChanged) {
                continue;
            }
            if (wr != WriteExecResult::Ok) {
                resetHook();
                Logf("[HOOK] WriteExecMem failed for %s", name);
                return false;
            }
            h.installed = true;
            Logf("[HOOK] Installed %-26s @ 0x%llX (clean, %zuB, %s)",
                 name, static_cast<unsigned long long>(site), copyLen, usedRel5 ? "E9" : "FF25");
            return true;
        }

        if (code[0] == 0xE9U) {
            std::memcpy(h.orig, code, 5U);
            std::int32_t prevRel = 0;
            std::memcpy(&prevRel, h.orig + 1, sizeof(prevRel));
            const std::uintptr_t prevTarget = static_cast<std::uintptr_t>(
                static_cast<std::intptr_t>(site + 5U) + static_cast<std::intptr_t>(prevRel));

            std::uint8_t* tramp = arena.Alloc(14U);
            std::uint8_t* relay = arena.Alloc(14U);
            std::int32_t newRel = 0;
            if (!tramp || !relay || !TryMakeRel32(site, reinterpret_cast<std::uintptr_t>(relay), newRel)) {
                Logf("[HOOK] E9 chain alloc/range failed for %s @ 0x%llX", name, static_cast<unsigned long long>(site));
                return false;
            }
            EmitAbsJmp(tramp, prevTarget);
            EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
            FlushInstructionCache(GetCurrentProcess(), tramp, 14U);
            FlushInstructionCache(GetCurrentProcess(), relay, 14U);

            std::uint8_t patch[5] = {};
            patch[0] = 0xE9U;
            std::memcpy(patch + 1, &newRel, sizeof(newRel));

            std::memcpy(h.written, patch, 5U);
            h.patchLen = 5U;
            h.trampoline = tramp;
            h.relay = relay;
            if (outOrig) *outOrig = tramp;

            const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, 5U);
            if (wr == WriteExecResult::ContentChanged) {
                continue;
            }
            if (wr != WriteExecResult::Ok) {
                resetHook();
                Logf("[HOOK] WriteExecMem failed chaining E9 %s", name);
                return false;
            }
            h.installed = true;
            Logf("[HOOK] Chained  %-26s @ 0x%llX (E9 -> 0x%llX)",
                 name, static_cast<unsigned long long>(site), static_cast<unsigned long long>(prevTarget));
            return true;
        }

        if (code[0] == 0xFFU && code[1] == 0x25U &&
            code[2] == 0x00U && code[3] == 0x00U && code[4] == 0x00U && code[5] == 0x00U) {
            std::memcpy(h.orig, code, 14U);
            std::uintptr_t prevTarget = 0U;
            std::memcpy(&prevTarget, h.orig + 6, sizeof(prevTarget));

            std::uint8_t* tramp = arena.Alloc(14U);
            std::uint8_t* relay = arena.Alloc(14U);
            if (!tramp || !relay) {
                Logf("[HOOK] FF25 chain alloc failed for %s", name);
                return false;
            }
            EmitAbsJmp(tramp, prevTarget);
            EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
            FlushInstructionCache(GetCurrentProcess(), tramp, 14U);
            FlushInstructionCache(GetCurrentProcess(), relay, 14U);

            std::uint8_t patch[14] = {};
            EmitAbsJmp(patch, reinterpret_cast<std::uintptr_t>(relay));

            std::memcpy(h.written, patch, 14U);
            h.patchLen = 14U;
            h.trampoline = tramp;
            h.relay = relay;
            if (outOrig) *outOrig = tramp;

            const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, 14U);
            if (wr == WriteExecResult::ContentChanged) {
                continue;
            }
            if (wr != WriteExecResult::Ok) {
                resetHook();
                Logf("[HOOK] WriteExecMem failed chaining FF25 %s", name);
                return false;
            }
            h.installed = true;
            Logf("[HOOK] Chained  %-26s @ 0x%llX (FF25 -> 0x%llX)",
                 name, static_cast<unsigned long long>(site), static_cast<unsigned long long>(prevTarget));
            return true;
        }

        LogPrologueMismatch(name, site, code, verifyLen);
        return false;
    }

    Logf("[HOOK] Exceeded race retries hooking %s @ 0x%llX", name, static_cast<unsigned long long>(site));
    return false;
}

bool InstallCallSiteHook(HookArena& arena, InlineHook& h, const char* name,
                         std::uintptr_t callSite, const std::uint8_t* expected5b,
                         void* detour, void** outOrigTarget) {
    auto resetHook = [&]() {
        h.name = name;
        h.site = callSite;
        h.patchLen = 0U;
        h.trampoline = nullptr;
        h.relay = nullptr;
        h.installed = false;
        if (outOrigTarget) *outOrigTarget = nullptr;
    };
    resetHook();

    if (!name || !callSite || !expected5b || !detour || expected5b[0] != 0xE8U) {
        return false;
    }

    const auto* code = reinterpret_cast<const std::uint8_t*>(callSite);
    constexpr int kMaxRaceRetries = 4;

    for (int attempt = 0; attempt < kMaxRaceRetries; ++attempt) {
        resetHook();
        if (code[0] != 0xE8U) {
            LogPrologueMismatch(name, callSite, code, 5U);
            return false;
        }
        const bool isClean = (std::memcmp(code, expected5b, 5U) == 0);

        std::memcpy(h.orig, code, 5U);
        std::int32_t origRel = 0;
        std::memcpy(&origRel, h.orig + 1, sizeof(origRel));
        const std::uintptr_t origTarget = static_cast<std::uintptr_t>(
            static_cast<std::intptr_t>(callSite + 5U) + static_cast<std::intptr_t>(origRel));

        std::uint8_t* relay = arena.Alloc(14U);
        std::int32_t newRel = 0;
        if (!relay || !TryMakeRel32(callSite, reinterpret_cast<std::uintptr_t>(relay), newRel)) {
            Logf("[HOOK] Callsite relay alloc/range failed for %s @ 0x%llX",
                 name, static_cast<unsigned long long>(callSite));
            return false;
        }
        EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
        FlushInstructionCache(GetCurrentProcess(), relay, 14U);

        std::uint8_t patch[5] = {};
        patch[0] = 0xE8U;
        std::memcpy(patch + 1, &newRel, sizeof(newRel));

        std::memcpy(h.written, patch, 5U);
        h.patchLen = 5U;
        h.trampoline = reinterpret_cast<void*>(origTarget);
        h.relay = relay;
        if (outOrigTarget) *outOrigTarget = reinterpret_cast<void*>(origTarget);

        const WriteExecResult wr = WriteExecMemChecked(callSite, h.orig, patch, 5U);
        if (wr == WriteExecResult::ContentChanged) {
            continue;
        }
        if (wr != WriteExecResult::Ok) {
            resetHook();
            Logf("[HOOK] WriteExecMem failed on callsite %s", name);
            return false;
        }
        h.installed = true;
        Logf("[HOOK] %s %-26s @ 0x%llX (orig -> 0x%llX)",
             isClean ? "Installed" : "Chained  ",
             name, static_cast<unsigned long long>(callSite),
             static_cast<unsigned long long>(origTarget));
        return true;
    }
    return false;
}

bool RemoveHook(InlineHook& h) {
    if (!h.installed || !h.site || h.patchLen == 0U) {
        return true;
    }

    const auto* code = reinterpret_cast<const std::uint8_t*>(h.site);
    if (std::memcmp(code, h.written, h.patchLen) == 0) {
        if (WriteExecMemChecked(h.site, h.written, h.orig, h.patchLen) == WriteExecResult::Ok) {
            h.installed = false;
            Logf("[HOOK] Restored %s @ 0x%llX",
                 h.name ? h.name : "?", static_cast<unsigned long long>(h.site));
            return true;
        }
        return false;
    }

    if (h.relay && h.trampoline && h.orig[0] != 0xE8U) {
        std::uint8_t passthrough[14] = {};
        EmitAbsJmp(passthrough, reinterpret_cast<std::uintptr_t>(h.trampoline));
        if (WriteExecMemChecked(reinterpret_cast<std::uintptr_t>(h.relay), nullptr, passthrough, 14U) ==
            WriteExecResult::Ok) {
            h.installed = false;
            Logf("[HOOK] Bypassed %s via relay (chained by later mod)",
                 h.name ? h.name : "?");
            return false;
        }
    }
    return false;
}

} // namespace arena_ui
