#pragma once

#include "../include/arena_ui_api.h"

#include <cstdint>

namespace arena_ui {

struct CachedRuntimeStatus {
    std::uint32_t baseBlockMask = ARENA_UI_BLOCK_NOT_INITIALIZED;
    std::uint32_t areaId        = 0U;
    bool          inQuest       = false;
    bool          isField       = false;
    bool          scratchActive = false;
};

bool PreAllocateSessionHookArena(std::uintptr_t exeBase);
bool InitializeSessionRuntime(std::uintptr_t exeBase);
void ShutdownSessionRuntime();

CachedRuntimeStatus GetCachedRuntimeStatus();
const ArenaUiApi* GetApiTable();
std::uintptr_t    GetExeBase();

} // namespace arena_ui
