#include "arena_session.h"
#include "engine_1523.h"
#include "equip_engine.h"
#include "log.h"
#include "overlay_panel.h"

#include "../include/arena_ui_api.h"

#include <windows.h>

#include <atomic>
#include <cstring>

namespace {

HMODULE           g_selfMod = nullptr;
HANDLE            g_workerThread = nullptr;
std::atomic<bool> g_stopWorker{false};

bool IsGameDecryptedAndManagersReady(std::uintptr_t exeBase) {
    if (!arena_ui::Readable(exeBase + arena_ui::kRvaHkAreaUpdate, sizeof(arena_ui::kProlAreaUpdate))) {
        return false;
    }
    // Wait until Steam DRM decrypts .text (or another plugin already hooked with E9/FF25).
    const auto* p = reinterpret_cast<const std::uint8_t*>(exeBase + arena_ui::kRvaHkAreaUpdate);
    const bool areaReady = (std::memcmp(p, arena_ui::kProlAreaUpdate, sizeof(arena_ui::kProlAreaUpdate)) == 0) ||
                           (p[0] == 0xE9U) ||
                           (p[0] == 0xFFU && p[1] == 0x25U);
    if (!areaReady) return false;

    const std::uintptr_t guiMgr  = arena_ui::RdPtr(exeBase + arena_ui::kRvaPMhGUI);
    const std::uintptr_t areaMgr = arena_ui::RdPtr(exeBase + arena_ui::kRvaPMhArea);
    return guiMgr != 0U && areaMgr != 0U;
}

DWORD WINAPI WorkerThread(LPVOID) {
    arena_ui::OpenLog(g_selfMod);
    const std::uintptr_t exeBase = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    arena_ui::Logf("=== arena_ui.dll v1 (MHW:I 15.23, standalone C11 ABI + optional overlay) ===");
    arena_ui::PreAllocateSessionHookArena(exeBase);

    // Wait for game decryption + core singletons (also lets alphabetical earlier mods finish clean patching).
    for (int i = 0; i < 2400 && !g_stopWorker.load(std::memory_order_acquire); ++i) {
        if (IsGameDecryptedAndManagersReady(exeBase)) {
            break;
        }
        Sleep(50);
    }

    if (g_stopWorker.load(std::memory_order_acquire)) {
        return 0;
    }

    // Small grace window if auto_quest_start.dll is present so it finishes installing any non-chaining patches.
    if (GetModuleHandleW(L"auto_quest_start.dll") != nullptr) {
        Sleep(250);
    }

    if (!arena_ui::InitializeSessionRuntime(exeBase)) {
        arena_ui::Logf("[INIT] InitializeSessionRuntime failed.");
        return 1;
    }

    // Lazily attach optional mhw_overlay.dll tab if/when present (never required).
    while (!g_stopWorker.load(std::memory_order_acquire)) {
        if (arena_ui::TryRegisterOverlayTab()) {
            break;
        }
        Sleep(250);
    }
    return 0;
}

} // namespace

extern "C" __declspec(dllexport) const ArenaUiApi* ARENA_UI_CALL ArenaUi_GetApi(void) {
    return arena_ui::GetApiTable();
}

BOOL APIENTRY DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_selfMod = hinst;
        DisableThreadLibraryCalls(hinst);
        g_workerThread = CreateThread(nullptr, 0U, &WorkerThread, nullptr, 0U, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_stopWorker.store(true, std::memory_order_release);
        if (!reserved) {
            arena_ui::UnregisterOverlayTab();
            if (g_workerThread) {
                WaitForSingleObject(g_workerThread, 500U);
                CloseHandle(g_workerThread);
                g_workerThread = nullptr;
            }
            arena_ui::ShutdownSessionRuntime();
            arena_ui::CloseLog();
        }
    }
    return TRUE;
}
