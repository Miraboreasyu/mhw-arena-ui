#pragma once

// ============================================================================
//  Standalone x64 Chain-Safe Inline & Callsite Hook Engine
//  - Thread-suspending RIP-safe patching
//  - +/- 2GB HookArena (5-byte E9 -> 14-byte FF 25 relay, NOP-padded)
//  - Safe chaining onto existing E9 / FF 25 / E8 hooks
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace arena_ui {

extern std::atomic<std::int32_t> g_activeDetours;

struct DetourActiveGuard {
    DetourActiveGuard() noexcept {
        g_activeDetours.fetch_add(1, std::memory_order_acq_rel);
    }
    ~DetourActiveGuard() noexcept {
        g_activeDetours.fetch_sub(1, std::memory_order_release);
    }
    DetourActiveGuard(const DetourActiveGuard&) = delete;
    DetourActiveGuard& operator=(const DetourActiveGuard&) = delete;
};

bool WaitForDetoursToDrain(std::uint32_t timeoutMs = 200U);

class HookArena {
public:
    bool Init(std::uintptr_t modBase, std::size_t size = 0x4000U);
    std::uint8_t* Alloc(std::size_t n);
    void Shutdown();
    std::uintptr_t Base() const noexcept { return reinterpret_cast<std::uintptr_t>(base_); }

private:
    std::uint8_t* base_ = nullptr;
    std::size_t   cap_  = 0U;
    std::size_t   used_ = 0U;
};

struct InlineHook {
    const char*    name        = nullptr;
    std::uintptr_t site        = 0U;
    std::size_t    patchLen    = 0U;
    std::uint8_t   orig[24]    = {};
    std::uint8_t   written[24] = {};
    void*          trampoline  = nullptr;
    std::uint8_t*  relay       = nullptr;
    bool           installed   = false;
};

bool InstallChainSafeHook(HookArena& arena, InlineHook& h, const char* name,
                          std::uintptr_t site, const std::uint8_t* expected,
                          std::size_t verifyLen, std::size_t copyLen,
                          void* detour, void** outOrig);

bool InstallCallSiteHook(HookArena& arena, InlineHook& h, const char* name,
                         std::uintptr_t callSite, const std::uint8_t* expected5b,
                         void* detour, void** outOrigTarget);

bool RemoveHook(InlineHook& h);

} // namespace arena_ui
