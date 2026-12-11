#include "arena_session.h"
#include "catalog_engine.h"
#include "engine_1523.h"
#include "equip_engine.h"
#include "hook_engine.h"
#include "log.h"

#include <intrin.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace arena_ui {

namespace {

enum class SessionState {
    Idle = 0,
    Open,
    Closing,
    FinalizingClose,
};

struct PendingOpenRequest {
    bool                            pending = false;
    std::uint64_t                   sessionId = 0ULL;
    std::uint32_t                   applyMode = kArenaUiApplyCommitLoadout;
    std::uint32_t                   openFlags = ARENA_UI_OPEN_DEFAULT_FLAGS;
    std::string                     title;
    std::vector<ArenaUiSetDesc>     sets;
    std::vector<CAcEquip>           rawAcEquips;
    std::vector<bool>               hasRawAcEquip;
    std::vector<ArenaUiCustomEquip> customEquips;
    std::vector<bool>               hasCustomEquip;
    std::vector<ArenaUiCustomItems> customItems;
    std::vector<bool>               hasCustomItems;
    ArenaUiCompleteFn               onComplete = nullptr;
    void*                           userData = nullptr;
};

struct ActiveSessionData {
    std::uint64_t                 sessionId = 0ULL;
    std::uint32_t                 applyMode = kArenaUiApplyCommitLoadout;
    std::uint32_t                 openFlags = ARENA_UI_OPEN_DEFAULT_FLAGS;
    std::string                   title;
    std::vector<ResolvedSet>      sets;
    ArenaUiCompleteFn             onComplete = nullptr;
    void*                         userData = nullptr;
};

std::uintptr_t    g_base = 0U;
HookArena         g_arena;
std::atomic<bool>  g_hooksReady{false};
std::atomic<bool>  g_shuttingDown{false};
std::atomic<bool>          g_pendingOpenFlag{false};
std::atomic<std::uint32_t> g_cachedBaseBlockMask{ARENA_UI_BLOCK_NOT_INITIALIZED};
std::atomic<std::uint32_t> g_cachedAreaId{0U};
std::atomic<bool>          g_cachedInQuest{false};
std::atomic<bool>          g_cachedIsField{false};
std::atomic<bool>          g_cachedScratchActive{false};
std::uint64_t              g_lastStatusRefreshTick = 0ULL;

// 35 Hook descriptors
InlineHook g_hkAreaUpdate;
InlineHook g_hkArenaOnOpen;
InlineHook g_hkOnOpenHasActiveQ;
InlineHook g_hkBackupItemBarOpen;
InlineHook g_hkStartCommonTimer;
InlineHook g_hkIsTimerExpired;
InlineHook g_hkApplyAcEquipSave;
InlineHook g_hkArenaOnCancel;
InlineHook g_hkArenaOnConfirm;
InlineHook g_hkArenaOnClose;
InlineHook g_hkArenaGetEquip;
InlineHook g_hkArenaOnUpdate;
InlineHook g_hkArenaMemberList;
InlineHook g_hkArenaSetHeader;
InlineHook g_hkAllocPreviewSlot;
InlineHook g_hkSpawnPreview;
InlineHook g_hkGetExistingPlayer;
InlineHook g_hkFreePreviewSlot;
InlineHook g_hkIsPreviewReady;
InlineHook g_hkRestoreArenaEquip;
InlineHook g_hkEnemyTargetFilter;
InlineHook g_hkGetMemberIndex;
InlineHook g_hkRestorePreQuestItems;
InlineHook g_hkBackupPreQuestItems;
InlineHook g_hkEquipBoxSetCategory;
InlineHook g_hkEquipBoxGetEqSlot;
InlineHook g_hkEquipBoxOnPick;
InlineHook g_hkEquipMySetApply;
InlineHook g_hkEquipMySetRegister;
InlineHook g_hkSaveEquipWeapon;
InlineHook g_hkSaveEquipArmorCharm;
InlineHook g_hkSaveEquipFullSet;
InlineHook g_hkEquipBoxRefreshBadges;
InlineHook g_hkEquipBoxBadgeIsEq;
InlineHook g_hkEquipMySetRegPrompt;

// Original function pointers
using FnVoidPtr_t        = void(__fastcall*)(void*);
using FnHasActiveQ_t     = std::uint8_t(__fastcall*)(void*);
using FnStartTimer_t     = void(__fastcall*)(void*, float);
using FnIsTimerExpired_t = std::uint8_t(__fastcall*)(void*);
using FnApplyAcEquip_t   = void(__fastcall*)(void*, CAcEquip*, std::uint8_t);
using FnGetEquip_t       = CAcEquip*(__fastcall*)(void*, std::uint32_t, std::uint32_t);
using FnAllocSlot_t      = std::uint64_t(__fastcall*)(void*, std::int64_t, std::uint64_t, std::int32_t);
using FnSpawnPreview_t   = void(__fastcall*)(void*, std::int64_t, void*, void*);
using FnGetExistPl_t     = std::uintptr_t(__fastcall*)(void*, std::int64_t);
using FnFreeSlot_t       = void(__fastcall*)(void*, std::int64_t);
using FnIsReady_t           = std::uint8_t(__fastcall*)(void*, std::int64_t);
using FnRestoreArena_t      = void(__fastcall*)(void*, std::uint8_t);
using FnEnemyTargetFilter_t = std::uint8_t(__fastcall*)(void*, void*);
using FnGetMemberIndex_t    = std::int32_t(__fastcall*)(void*, std::int64_t, std::uint32_t);
using FnEquipBoxSetCat_t    = void(__fastcall*)(void*, std::uint32_t);
using FnGetEquippedSlot_t   = std::uint32_t(__fastcall*)(void*, std::uint32_t);
using FnEquipBoxOnPick_t    = void(__fastcall*)(void*, std::int32_t, std::uint64_t);
using FnEquipMySetFlag_t    = void(__fastcall*)(void*, std::uint8_t);
using FnSaveEquipWeapon_t   = void(__fastcall*)(void*, std::uint32_t);
using FnSaveEquipArmor_t    = void(__fastcall*)(void*, std::int32_t, std::uint32_t);
using FnSaveEquipFullSet_t  = void(__fastcall*)(void*, std::uint32_t);
using FnEquipBoxBadges_t    = void(__fastcall*)(void*, void*, std::uint8_t);
using FnIsSlotEquipped_t    = std::uint8_t(__fastcall*)(void*, std::int32_t);
using FnEquipMySetPrompt_t  = void(__fastcall*)(void*, std::uint64_t, std::int32_t);

FnVoidPtr_t        g_origAreaUpdate        = nullptr;
FnVoidPtr_t        g_origArenaOnOpen       = nullptr;
FnHasActiveQ_t     g_origOnOpenHasActiveQ  = nullptr;
FnVoidPtr_t        g_origBackupItemBarOpen = nullptr;
FnStartTimer_t     g_origStartCommonTimer  = nullptr;
FnIsTimerExpired_t g_origIsTimerExpired    = nullptr;
FnApplyAcEquip_t   g_origApplyAcEquip      = nullptr;
FnVoidPtr_t        g_origArenaOnCancel     = nullptr;
FnVoidPtr_t        g_origArenaOnConfirm    = nullptr;
FnVoidPtr_t        g_origArenaOnClose      = nullptr;
FnGetEquip_t       g_origArenaGetEquip     = nullptr;
FnVoidPtr_t        g_origArenaOnUpdate     = nullptr;
FnVoidPtr_t        g_origArenaMemberList   = nullptr;
FnVoidPtr_t        g_origArenaSetHeader    = nullptr;
FnAllocSlot_t      g_origAllocPreviewSlot  = nullptr;
FnSpawnPreview_t   g_origSpawnPreview      = nullptr;
FnGetExistPl_t     g_origGetExistingPlayer = nullptr;
FnFreeSlot_t       g_origFreePreviewSlot   = nullptr;
FnIsReady_t           g_origIsPreviewReady         = nullptr;
FnRestoreArena_t      g_origRestoreArenaEquip      = nullptr;
FnEnemyTargetFilter_t g_origEnemyTargetFilter      = nullptr;
FnGetMemberIndex_t    g_origGetMemberIndex         = nullptr;
FnVoidPtr_t           g_origRestorePreQuestItems   = nullptr;
FnVoidPtr_t           g_origBackupPreQuestItems    = nullptr;
FnEquipBoxSetCat_t    g_origEquipBoxSetCategory    = nullptr;
FnGetEquippedSlot_t   g_origEquipBoxGetEqSlot      = nullptr;
FnEquipBoxOnPick_t    g_origEquipBoxOnPick         = nullptr;
FnEquipMySetFlag_t    g_origEquipMySetApply        = nullptr;
FnEquipMySetFlag_t    g_origEquipMySetRegister     = nullptr;
FnSaveEquipWeapon_t   g_origSaveEquipWeapon        = nullptr;
FnSaveEquipArmor_t    g_origSaveEquipArmorCharm    = nullptr;
FnSaveEquipFullSet_t  g_origSaveEquipFullSet       = nullptr;
FnEquipBoxBadges_t    g_origEquipBoxRefreshBadges  = nullptr;
FnIsSlotEquipped_t    g_origEquipBoxBadgeIsEq      = nullptr;
FnEquipMySetPrompt_t  g_origEquipMySetRegPrompt    = nullptr;

// Thread-safe queue / result store
std::mutex                                         g_reqMu;
std::uint64_t                                      g_nextSessionId = 1ULL;
PendingOpenRequest                                 g_pendingOpen;
std::atomic<bool>                                  g_pendingRestoreOrig{false};
std::unordered_map<std::uint64_t, ArenaUiResult>   g_results;

// Main-thread active session state
SessionState       g_state = SessionState::Idle;
std::atomic<bool>  g_sessionActive{false};
bool               g_applyingFinalSwap = false;
ActiveSessionData  g_active;
std::uintptr_t     g_virtualRAcEquip = 0U;
std::uintptr_t     g_saved3001RAcEquip = 0U;
int                g_saved3001QuestIdx = -1;
std::uint32_t      g_savedPrepQuestId = 0U;
std::uintptr_t     g_savedPrepUi = 0U;
std::uintptr_t     g_arenaObjPtr = 0U;
std::uint32_t      g_openAreaId = 0U;
std::uint64_t      g_openStartTick = 0ULL;
std::uint64_t      g_closeReqTick = 0ULL;
bool               g_onOpenSeen = false;
std::uint32_t      g_pendingOutcome = kArenaUiResultPending;
std::int32_t       g_confirmedSetIdx = -1;
std::atomic<bool>  g_forceCloseRequested{false};
std::atomic<std::uint64_t> g_forceCloseTargetId{0ULL};

// 1,521-byte pre-open scratch snapshot
bool               g_hasPreOpenScratchSnap = false;
std::uint8_t       g_savedArenaEquipFlag = 0U;
std::uint8_t       g_savedScratchWorks[kArenaScratchWorkCount * kEquipWorkStride] = {};

// Scratch equip persistence across stage transition (if user requested)
PreArenaSnapshot   g_scratchBackup;
bool               g_hasScratchOverrides = false;
bool               g_persistScratchAcrossStage = false;
bool               g_inManualRestore = false;
std::uint32_t      g_lastTrackedAreaId = 0U;
std::uint32_t      g_pendingQuestResetItemSlot = 0U;
bool               g_pendingQuestResetHasCustomItems = false;
ArenaUiCustomItems g_pendingQuestResetCustomItems{};

// Follow-up skill refresh ticks (post async reload)
std::vector<std::uint64_t> g_skillRefreshTicks;

// Pagination & UI sync state
std::uint32_t      g_arenaPage = 0U;
std::uintptr_t     g_syncedArenaObj = 0U;
std::uint32_t      g_syncedPage = 0xFFFFFFFFu;
std::uint32_t      g_syncedTotal = 0U;
std::uint32_t      g_lastHoveredSlot = 0xFFFFFFFFu;
bool               g_prevPagePrevHeld = false;
bool               g_prevPageNextHeld = false;
bool               g_hasPreviewTransform = false;
alignas(16) std::uint8_t g_previewTransform[40] = {};

// Thread-local scope guards
thread_local bool  t_inStandaloneOnOpen = false;
thread_local bool  t_inArenaSlotScope = false;
thread_local bool  t_inNativeScratchExit = false;
thread_local bool  t_inEquipBoxMode1Badges = false;

bool IsArenaCodeAddr(void* retAddr) {
    const std::uintptr_t p = reinterpret_cast<std::uintptr_t>(retAddr);
    return p >= (g_base + kRvaArenaCodeStart) && p < (g_base + kRvaArenaCodeEnd);
}

bool IsStageInitCodeAddr(void* retAddr) {
    const std::uintptr_t p = reinterpret_cast<std::uintptr_t>(retAddr);
    return p >= (g_base + 0x253560U) && p < (g_base + 0x255000U);
}

bool IsQuestResetRestoreAddr(void* retAddr) {
    const std::uintptr_t p = reinterpret_cast<std::uintptr_t>(retAddr);
    return p >= (g_base + kRvaQuestResetRestoreStart) && p < (g_base + kRvaQuestResetRestoreEnd);
}

bool ShouldRemapPreviewSlot(std::int64_t slotId, void* retAddr) {
    if (!g_sessionActive.load(std::memory_order_acquire)) return false;
    if (slotId < 1 || slotId > 5) return false;
    return t_inArenaSlotScope || IsArenaCodeAddr(retAddr);
}

bool IsStandalonePreviewMemberId(std::int64_t memberId) {
    return memberId >= (kPreviewSlotOffset + 1) && memberId <= (kPreviewSlotOffset + 5);
}

std::uintptr_t FindGuiUnitByDtiCrc(std::uintptr_t guiMgr, std::uint32_t targetCrc) {
    if (!guiMgr || !Readable(guiMgr + 0x268U, 0x18)) return 0U;
    const std::uint32_t len = Rd32(guiMgr + 0x268U);
    const std::uintptr_t arr = RdPtr(guiMgr + 0x278U);
    if (!arr || len == 0U || len > 4096U) return 0U;
    for (std::uint32_t i = 0U; i < len; ++i) {
        const std::uintptr_t unit = RdPtr(arr + static_cast<std::uintptr_t>(i) * 8U);
        if (!unit || !Readable(unit, 8)) continue;
        const std::uintptr_t vft = RdPtr(unit);
        if (!vft || !Readable(vft + 0x20U, 8)) continue;
        const auto getDti = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t)>(RdPtr(vft + 0x20U));
        if (!getDti) continue;
        const std::uintptr_t dti = getDti(unit);
        if (dti && Readable(dti + 0x34U, 4) && Rd32(dti + 0x34U) == targetCrc) {
            return unit;
        }
    }
    return 0U;
}

std::uintptr_t FindArenaCounter(std::uintptr_t guiMgr) {
    if (!guiMgr) return 0U;
    const auto fn = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t)>(
        g_base + kRvaFnFindArenaCounter);
    return fn(guiMgr);
}

bool IsGameWindowForeground() {
    const std::uintptr_t winMgr = RdPtr(g_base + kRvaPWindow);
    if (!winMgr || !Readable(winMgr + 0x148U, 8)) return true;
    const HWND gameHwnd = reinterpret_cast<HWND>(RdPtr(winMgr + 0x148U));
    if (!gameHwnd) return true;
    return GetForegroundWindow() == gameHwnd;
}

std::uint32_t CheckOpenEligibility(std::uint32_t openFlags) {
    if (!g_hooksReady.load(std::memory_order_acquire)) {
        return ARENA_UI_BLOCK_NOT_INITIALIZED;
    }
    if (g_sessionActive.load(std::memory_order_acquire) || g_state != SessionState::Idle) {
        return ARENA_UI_BLOCK_SESSION_BUSY;
    }
    {
        std::lock_guard<std::mutex> lk(g_reqMu);
        if (g_pendingOpen.pending) {
            return ARENA_UI_BLOCK_SESSION_BUSY;
        }
    }

    const std::uintptr_t areaMgr = RdPtr(g_base + kRvaPMhArea);
    const std::uintptr_t questMgr = RdPtr(g_base + kRvaPQuest);
    const std::uintptr_t guiMgr = RdPtr(g_base + kRvaPMhGUI);
    const std::uintptr_t playerMgr = RdPtr(g_base + kRvaPPlayer);
    const std::uintptr_t demoMgr = RdPtr(g_base + kRvaPEventDemo);
    const std::uintptr_t fadeMgr = RdPtr(g_base + kRvaPFade);

    if (!areaMgr || !questMgr || !guiMgr || !playerMgr || !demoMgr || !fadeMgr) {
        return ARENA_UI_BLOCK_NO_ARENA_UI;
    }

    const std::uintptr_t save = GetActiveSave(g_base);
    if (!save) {
        return ARENA_UI_BLOCK_NO_SAVE;
    }
    const std::uintptr_t mainPl = GetMainPlayer(g_base);
    if (!mainPl) {
        return ARENA_UI_BLOCK_NO_PLAYER;
    }

    if (Rd8(demoMgr + 0x4D3U) != 0U) {
        return ARENA_UI_BLOCK_IN_EVENT_DEMO;
    }

    if (Rd8(fadeMgr + 0x50U) != 0U ||
        Rd8(guiMgr + 0x146C0U) != 0U ||
        Rd8(guiMgr + 0x146C4U) != 0U ||
        Rd8(guiMgr + 0x146DBU) != 0U) {
        return ARENA_UI_BLOCK_LOADING_OR_FADE;
    }

    const bool isField = IsInQuestField(g_base);
    if (isField && (openFlags & ARENA_UI_OPEN_ALLOW_IN_QUEST) == 0U) {
        return ARENA_UI_BLOCK_QUEST_DISALLOWED;
    }

    const std::uintptr_t arenaUi = FindArenaCounter(guiMgr);
    const std::uintptr_t prepUi = FindGuiUnitByDtiCrc(guiMgr, Rd32(g_base + kRvaDtiCrcPrepare));
    const bool arenaUnitOk = arenaUi && ((Rd8(arenaUi + 0xCU) & 0x0EU) != 0U);
    if (!arenaUnitOk || !prepUi) {
        return ARENA_UI_BLOCK_NO_ARENA_UI;
    }
    if ((Rd32(arenaUi + 0x2298U) & 0x80000011u) != 0U) {
        return ARENA_UI_BLOCK_SESSION_BUSY;
    }
    return ARENA_UI_BLOCK_NONE;
}

void UpdateHeaderAndSetTitle(std::uintptr_t arenaObj) {
    if (!arenaObj) return;
    const std::uint32_t total = static_cast<std::uint32_t>(g_active.sets.size());
    const std::uint32_t totalPages = (total + 4U) / 5U;

    const auto fmtText = reinterpret_cast<void(__fastcall*)(std::uintptr_t, const char*)>(
        g_base + kRvaFnGuiFormatText);

    const std::uintptr_t titleObj = RdPtr(arenaObj + 0x2950U);
    if (titleObj) {
        const char* baseTitle = g_active.title.empty() ? "Select Equipment" : g_active.title.c_str();
        char buf[192] = {};
        if (totalPages > 1U) {
            std::snprintf(buf, sizeof(buf), "%s  [%u/%u] (<-/-> | LT/RT)",
                          baseTitle, g_arenaPage + 1U, totalPages);
        } else {
            std::snprintf(buf, sizeof(buf), "%s", baseTitle);
        }
        fmtText(titleObj, buf);
    }

    const std::uintptr_t subObj = RdPtr(arenaObj + 0x2958U);
    if (subObj) {
        const std::uint32_t slot = Rd32(arenaObj + 0x2A20U);
        const std::uint32_t globalIdx = g_arenaPage * 5U + slot;
        char subBuf[256] = {};
        if (globalIdx < total) {
            const ResolvedSet& s = g_active.sets[globalIdx];
            const char* wp = WeaponTypeName(s.equip.mWpType);
            if (s.itemLoadoutSlot > 0U) {
                const char* itemNm = s.itemLoadoutName.empty() ? "-" : s.itemLoadoutName.c_str();
                if (s.loadoutSlot > 0U) {
                    std::snprintf(subBuf, sizeof(subBuf), "#%u [%s] %s  |  Item #%u %s",
                                  s.loadoutSlot, wp, s.displayName.c_str(), s.itemLoadoutSlot, itemNm);
                } else {
                    std::snprintf(subBuf, sizeof(subBuf), "[%s] %s  |  Item #%u %s",
                                  wp, s.displayName.c_str(), s.itemLoadoutSlot, itemNm);
                }
            } else {
                const char* itemLabel = s.hasCustomItems ? "Custom" : "Current Pouch";
                if (s.loadoutSlot > 0U) {
                    std::snprintf(subBuf, sizeof(subBuf), "#%u [%s] %s  |  Item: %s",
                                  s.loadoutSlot, wp, s.displayName.c_str(), itemLabel);
                } else {
                    std::snprintf(subBuf, sizeof(subBuf), "[%s] %s  |  Item: %s",
                                  wp, s.displayName.c_str(), itemLabel);
                }
            }
        }
        fmtText(subObj, subBuf);
    }
}

void RefreshPreviewPlayersForPage(std::uintptr_t rAcEquip, std::uint32_t pageBase, std::uint32_t visibleCount) {
    if (!g_hasPreviewTransform) return;
    const std::uintptr_t playerMgr = RdPtr(g_base + kRvaPPlayer);
    const std::uintptr_t save = GetActiveSave(g_base);
    if (!playerMgr || !save) return;

    const auto getExisting = reinterpret_cast<std::uintptr_t(__fastcall*)(void*, std::int64_t)>(
        g_base + kRvaHkGetExistingPlayer);
    const auto unitKill = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(g_base + kRvaFnUnitKill);
    const auto freeSlot = reinterpret_cast<void(__fastcall*)(void*, std::int64_t)>(
        g_base + kRvaHkFreePreviewSlot);
    const auto allocSlot = reinterpret_cast<std::uint64_t(__fastcall*)(void*, std::int64_t, std::uint64_t, std::int32_t)>(
        g_base + kRvaHkAllocPreviewSlot);
    const auto spawnPreview = reinterpret_cast<void(__fastcall*)(void*, std::int64_t, void*, void*)>(
        g_base + kRvaHkSpawnPreview);
    const auto ciCtor = reinterpret_cast<void(__fastcall*)(void*)>(g_base + kRvaFnCreateInfoCtor);
    const auto fillCi = reinterpret_cast<void(__fastcall*)(void*, std::uintptr_t)>(g_base + kRvaFnFillCreateInfo);

    const bool oldScope = t_inArenaSlotScope;
    t_inArenaSlotScope = true;

    for (std::int64_t sid = 1; sid <= 5; ++sid) {
        const std::uintptr_t pl = getExisting(reinterpret_cast<void*>(playerMgr), sid);
        if (pl) unitKill(pl);
        freeSlot(reinterpret_cast<void*>(playerMgr), sid);
    }

    for (std::uint32_t slot = 0U; slot < visibleCount && slot < 5U; ++slot) {
        CAcEquip* eq = GetRAcEquipAt(rAcEquip, pageBase + slot);
        if (!eq) continue;
        g_origApplyAcEquip(reinterpret_cast<void*>(save), eq, 1U);
        alignas(16) std::uint8_t createInfo[0x280] = {};
        ciCtor(createInfo);
        fillCi(createInfo, save);
        for (int a = 0; a < 6; ++a) {
            *reinterpret_cast<std::uint32_t*>(createInfo + kCreateInfoOffLayered + a * 4) = 0xFFFFFFFFu;
        }
        const std::int64_t sid = static_cast<std::int64_t>(slot) + 1;
        allocSlot(reinterpret_cast<void*>(playerMgr), sid, 0x80ULL, static_cast<std::int32_t>(slot) + 0x12C);
        spawnPreview(reinterpret_cast<void*>(playerMgr), sid, createInfo, g_previewTransform);
    }

    t_inArenaSlotScope = oldScope;
}

void SyncArenaUiForCurrentPage(std::uintptr_t arenaObj, bool pageChanged) {
    const std::uintptr_t questMgr = RdPtr(g_base + kRvaPQuest);
    const std::uintptr_t rAcEquip = GetQuestRAcEquip(g_base, questMgr, kVirtualAnchorQuestId);
    const std::uint32_t total = GetRAcEquipCount(rAcEquip);
    if (total == 0U) return;

    const std::uint32_t totalPages = (total + 4U) / 5U;
    if (g_arenaPage >= totalPages) g_arenaPage = 0U;
    const std::uint32_t pageBase = g_arenaPage * 5U;
    const std::uint32_t visibleCount = std::min<std::uint32_t>(5U, total - pageBase);

    const std::uintptr_t grid = RdPtr(arenaObj + 0x29C0U);
    if (!grid || !Readable(grid + 0x1E8U, 8)) return;
    const std::uintptr_t btnArr = RdPtr(grid + 0x1E8U);
    if (!btnArr || !Readable(btnArr, 5U * 8U)) return;

    const auto setPlay    = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(g_base + kRvaFnGuiSetPlay);
    const auto btnEnable  = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t, std::uint8_t)>(
        g_base + kRvaFnGuiBtnEnable);
    const auto rootGetObj = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t, const char*)>(
        g_base + kRvaFnGuiRootGetObj);
    const auto setWpIcon  = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t)>(
        g_base + kRvaFnGuiSetWeaponIcon);
    const char* matIconUv = reinterpret_cast<const char*>(g_base + kRvaStrMatIconUv);

    for (std::uint32_t slot = 0U; slot < 5U; ++slot) {
        const std::uintptr_t btn = RdPtr(btnArr + static_cast<std::uintptr_t>(slot) * 8U);
        if (!btn) continue;
        if (slot < visibleCount) {
            btnEnable(btn, 1U, 0U);
            setPlay(btn, 1U);
            if (const CAcEquip* eq = GetRAcEquipAt(rAcEquip, pageBase + slot)) {
                const std::uintptr_t b1b8 = RdPtr(btn + 0x1B8U);
                const std::uintptr_t iconObj = b1b8 ? RdPtr(b1b8 + 0x28U) : 0U;
                const std::uintptr_t root = iconObj ? RdPtr(iconObj + 0xF0U) : 0U;
                const std::uintptr_t uv = root ? rootGetObj(root, matIconUv) : 0U;
                if (uv) setWpIcon(uv, eq->mWpType);
            }
        } else {
            btnEnable(btn, 0U, 0U);
            setPlay(btn, 0U);
        }
    }

    std::uint32_t curSlot = Rd32(arenaObj + 0x2A20U);
    const bool needClamp = (curSlot >= visibleCount);
    if (needClamp) curSlot = visibleCount - 1U;

    if (pageChanged || needClamp) {
        if (pageChanged) {
            RefreshPreviewPlayersForPage(rAcEquip, pageBase, visibleCount);
        }
        *reinterpret_cast<std::uint32_t*>(grid + 0x230U) = curSlot;
        const auto gridSelect = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t)>(
            g_base + kRvaFnGuiGridSelect);
        gridSelect(grid, curSlot);
        const auto selectSlot = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint64_t, std::uint32_t)>(
            g_base + kRvaFnArenaSelectSlot);
        selectSlot(arenaObj, 0ULL, curSlot);
    }

    UpdateHeaderAndSetTitle(arenaObj);
    g_syncedArenaObj = arenaObj;
    g_syncedPage = g_arenaPage;
    g_syncedTotal = total;
    g_lastHoveredSlot = Rd32(arenaObj + 0x2A20U);
}

void PollPageSwitchInput(std::uintptr_t arenaObj) {
    if (Rd8(arenaObj + 0x28F8U) != 0U) return;
    const bool hasFocus = (Rd8(arenaObj + 0x22C1U) != 0U || Rd8(arenaObj + 0x22C2U) != 0U) &&
                          ((Rd32(arenaObj + 0x229CU) & (1u << 10)) == 0U);
    const std::uintptr_t grid = RdPtr(arenaObj + 0x29C0U);

    // Block page switches while Skill Info sub-panel (Y -> LT/RT), Status SideBar, or modal prompts own input.
    bool sidebarOrModal = false;
    const std::uintptr_t guiMgr = RdPtr(g_base + kRvaPMhGUI);
    if (guiMgr) {
        const auto isSkillInfoOpen = reinterpret_cast<std::uint8_t(__fastcall*)(std::uintptr_t)>(
            g_base + kRvaFnGuiIsSkillInfoOpen);
        const auto isSideBarInput = reinterpret_cast<std::uint8_t(__fastcall*)(std::uintptr_t)>(
            g_base + kRvaFnGuiIsSideBarInput);
        if (isSkillInfoOpen(guiMgr) != 0U || isSideBarInput(guiMgr) != 0U) {
            sidebarOrModal = true;
        }
        if (!sidebarOrModal) {
            const std::uintptr_t sidebar = RdPtr(guiMgr + 0x14210U);
            if (sidebar && (Rd8(sidebar + 0xCU) & 0x0EU) != 0U && Rd32(sidebar + 0x28F0U) != 0U) {
                sidebarOrModal = true;
            }
        }
        if (!sidebarOrModal &&
            (Rd8(guiMgr + 0x146C0U) != 0U || Rd8(guiMgr + 0x146C1U) != 0U || Rd8(guiMgr + 0x146C4U) != 0U)) {
            sidebarOrModal = true;
        }
    }

    if (!hasFocus || !grid || Rd8(grid + 0x173U) != 0U || sidebarOrModal) {
        // Latched true so holding/releasing LT/RT or Left/Right across the close transition cannot fire a phantom edge.
        g_prevPagePrevHeld = true;
        g_prevPageNextHeld = true;
        return;
    }

    const std::uint32_t total = static_cast<std::uint32_t>(g_active.sets.size());
    if (total <= 5U) return;

    bool prevHeld = false;
    bool nextHeld = false;
    if (IsGameWindowForeground()) {
        prevHeld = (GetAsyncKeyState(VK_LEFT) & 0x8000) != 0;
        nextHeld = (GetAsyncKeyState(VK_RIGHT) & 0x8000) != 0;
    }
    const std::uintptr_t pad = RdPtr(g_base + kRvaPPad);
    if (pad && Readable(pad + 0x198U, 4)) {
        const std::uint32_t btns = Rd32(pad + 0x198U);
        if ((btns & (0x0400u | 0x8000u)) != 0U) prevHeld = true;
        if ((btns & (0x0800u | 0x2000u)) != 0U) nextHeld = true;
    }

    const bool prevEdge = prevHeld && !g_prevPagePrevHeld;
    const bool nextEdge = nextHeld && !g_prevPageNextHeld;
    g_prevPagePrevHeld = prevHeld;
    g_prevPageNextHeld = nextHeld;
    if (!prevEdge && !nextEdge) return;

    const std::uint32_t totalPages = (total + 4U) / 5U;
    if (prevEdge) {
        g_arenaPage = (g_arenaPage == 0U) ? (totalPages - 1U) : (g_arenaPage - 1U);
    } else {
        g_arenaPage = (g_arenaPage + 1U) % totalPages;
    }
    SyncArenaUiForCurrentPage(arenaObj, true);
}

void RestoreAnchorAndPreOpenSnapshot() {
    const std::uintptr_t questMgr = RdPtr(g_base + kRvaPQuest);
    if (questMgr && g_saved3001QuestIdx >= 0) {
        const std::uintptr_t slotAddr = questMgr + 0xAEA0U + 0x4018U +
            static_cast<std::uintptr_t>(g_saved3001QuestIdx) * 8U;
        if (Readable(slotAddr, 8) && RdPtr(slotAddr) == g_virtualRAcEquip) {
            *reinterpret_cast<std::uintptr_t*>(slotAddr) = g_saved3001RAcEquip;
        }
    }
    g_saved3001QuestIdx = -1;
    g_saved3001RAcEquip = 0U;

    if (g_savedPrepUi && Readable(g_savedPrepUi + 0x2B94U, 4)) {
        *reinterpret_cast<std::uint32_t*>(g_savedPrepUi + 0x2B94U) = g_savedPrepQuestId;
    }
    g_savedPrepUi = 0U;

    if (g_hasPreOpenScratchSnap) {
        if (const std::uintptr_t save = GetActiveSave(g_base)) {
            if (Readable(save + kSaveOffIsArenaEquip, 1) &&
                Readable(save + kSaveOffArenaWeapon, kArenaScratchWorkCount * kEquipWorkStride)) {
                auto* saveCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);
                EnterCriticalSection(saveCs);
                *reinterpret_cast<std::uint8_t*>(save + kSaveOffIsArenaEquip) = g_savedArenaEquipFlag;
                std::memcpy(reinterpret_cast<void*>(save + kSaveOffArenaWeapon),
                            g_savedScratchWorks, sizeof(g_savedScratchWorks));
                LeaveCriticalSection(saveCs);
            }
        }
        g_hasPreOpenScratchSnap = false;
    }
}

void StoreAndDispatchResult(const ArenaUiResult& res, ArenaUiCompleteFn cb, void* userData) {
    {
        std::lock_guard<std::mutex> lk(g_reqMu);
        g_results[res.sessionId] = res;
        if (g_results.size() > 32U) {
            g_results.erase(g_results.begin());
        }
    }
    if (cb) {
        cb(res.sessionId, &res, userData);
    }
}

void RefreshCachedStatusMainThread();

void FinalizeSessionMainThread() {
    RestoreAnchorAndPreOpenSnapshot();

    const ActiveSessionData session = std::move(g_active);
    g_active = ActiveSessionData{};
    const std::uint32_t outcome = g_pendingOutcome;
    const std::int32_t selIdx = g_confirmedSetIdx;

    g_sessionActive.store(false, std::memory_order_release);
    g_state = SessionState::Idle;
    g_arenaObjPtr = 0U;
    g_arenaPage = 0U;
    g_syncedArenaObj = 0U;
    g_syncedPage = 0xFFFFFFFFu;
    g_syncedTotal = 0U;
    g_lastHoveredSlot = 0xFFFFFFFFu;
    g_pendingOutcome = kArenaUiResultPending;
    g_confirmedSetIdx = -1;
    g_forceCloseRequested.store(false, std::memory_order_release);

    ArenaUiResult res{};
    res.structSize = sizeof(ArenaUiResult);
    res.sessionId = session.sessionId;
    res.appliedMode = session.applyMode;
    res.resultCode = (outcome == kArenaUiResultPending) ? kArenaUiResultAborted : outcome;
    res.selectedIndex = -1;

    std::uint32_t chosenItemSlot = 0U;
    std::int32_t  chosenItemStorage = -1;

    if (res.resultCode == kArenaUiResultConfirmed &&
        selIdx >= 0 && static_cast<std::size_t>(selIdx) < session.sets.size()) {
        const ResolvedSet& chosen = session.sets[static_cast<std::size_t>(selIdx)];
        res.selectedIndex = selIdx;
        res.selectedLoadoutSlot = chosen.loadoutSlot;
        res.selectedUserTag = chosen.userTag;
        chosenItemSlot = chosen.itemLoadoutSlot;
        chosenItemStorage = chosen.itemLoadoutStorageIdx;
        std::snprintf(res.selectedName, sizeof(res.selectedName), "%s", chosen.displayName.c_str());

        const std::uintptr_t save = GetActiveSave(g_base);
        const std::uintptr_t mainPl = GetMainPlayer(g_base);
        const bool applyLayered = (session.openFlags & ARENA_UI_OPEN_APPLY_LAYERED) != 0U;
        const bool preserveCd   = (session.openFlags & ARENA_UI_OPEN_PRESERVE_MANTLE_CD) != 0U;
        const bool keepPouch    = ((session.openFlags & ARENA_UI_OPEN_KEEP_POUCH_SCRATCH) != 0U) ||
                                  (chosen.kind != kArenaUiSetRawAcEquip && chosen.itemLoadoutSlot == 0U && !chosen.hasCustomItems);

        std::uint32_t effectiveMode = session.applyMode;
        if (effectiveMode == kArenaUiApplyAuto) {
            effectiveMode = (chosen.kind == kArenaUiSetPlayerLoadout || chosen.kind == kArenaUiSetPlayerCurrent)
                ? kArenaUiApplyCommitLoadout
                : kArenaUiApplyScratch;
        }
        res.appliedMode = effectiveMode;

        g_applyingFinalSwap = true;
        bool ok = false;
        if (effectiveMode == kArenaUiApplyCommitLoadout) {
            if (chosen.kind == kArenaUiSetPlayerLoadout && chosen.loadoutSlot >= 1U) {
                if (save && Readable(save + kSaveOffIsArenaEquip, 1) && Rd8(save + kSaveOffIsArenaEquip) != 0U) {
                    g_inManualRestore = true;
                    RestoreScratchSaveStateOnly(g_base, save, g_scratchBackup, g_hasScratchOverrides);
                    g_inManualRestore = false;
                    g_hasScratchOverrides = false;
                    g_persistScratchAcrossStage = false;
                    g_scratchBackup = PreArenaSnapshot{};
                }
                ok = CommitEquipmentLoadout(g_base, save, mainPl, chosen.loadoutSlot,
                                            chosen.itemLoadoutSlot, applyLayered, preserveCd);
                if (ok && chosen.hasCustomItems && chosen.customItems.flags != ARENA_UI_ITEMS_NONE) {
                    ApplyCustomItemsToSave(g_base, save, chosen.customItems, false);
                }
            } else if (chosen.kind == kArenaUiSetPlayerCurrent) {
                if (save && Readable(save + kSaveOffIsArenaEquip, 1) && Rd8(save + kSaveOffIsArenaEquip) != 0U) {
                    g_inManualRestore = true;
                    RestoreScratchEquip(g_base, save, mainPl, g_scratchBackup, g_hasScratchOverrides);
                    g_inManualRestore = false;
                    g_hasScratchOverrides = false;
                    g_persistScratchAcrossStage = false;
                    g_scratchBackup = PreArenaSnapshot{};
                }
                if (chosen.itemLoadoutSlot > 0U) {
                    ok = CommitItemLoadout(g_base, save, chosen.itemLoadoutSlot);
                } else {
                    ok = true;
                }
                if (chosen.hasCustomItems && chosen.customItems.flags != ARENA_UI_ITEMS_NONE) {
                    ok &= ApplyCustomItemsToSave(g_base, save, chosen.customItems, false);
                }
            } else {
                Logf("[SESSION] CommitLoadout mode requires kArenaUiSetPlayerLoadout or kArenaUiSetPlayerCurrent (got kind=%u; use kArenaUiApplyScratch or kArenaUiApplyAuto for custom gear)", chosen.kind);
            }

            if (ok) {
                const std::uintptr_t questMgr = RdPtr(g_base + kRvaPQuest);
                if (questMgr && Readable(questMgr + kQuestOffHasItemBackup, 1) &&
                    Rd8(questMgr + kQuestOffHasItemBackup) != 0U) {
                    if (chosen.itemLoadoutSlot > 0U && chosen.itemLoadoutStorageIdx >= 0) {
                        g_pendingQuestResetItemSlot = chosen.itemLoadoutSlot;
                        Logf("[COMMIT] Armed quest-reset item persistence for Item Loadout #%u",
                             g_pendingQuestResetItemSlot);
                    } else if (chosen.hasCustomItems && (chosen.customItems.flags & ARENA_UI_ITEMS_HAS_POUCH) != 0U) {
                        g_pendingQuestResetItemSlot = 0U;
                    }
                    if (chosen.hasCustomItems && chosen.customItems.flags != ARENA_UI_ITEMS_NONE) {
                        g_pendingQuestResetHasCustomItems = true;
                        g_pendingQuestResetCustomItems = chosen.customItems;
                        Logf("[COMMIT] Armed quest-reset custom items persistence flags=0x%X",
                             g_pendingQuestResetCustomItems.flags);
                    } else if (chosen.itemLoadoutSlot > 0U) {
                        g_pendingQuestResetHasCustomItems = false;
                    }
                }
            }
        } else if (effectiveMode == kArenaUiApplyScratch) {
            ok = ApplyScratchEquip(g_base, save, mainPl, chosen, applyLayered, keepPouch, preserveCd, g_scratchBackup);
            if (ok) {
                g_hasScratchOverrides = true;
                g_persistScratchAcrossStage = (session.openFlags & ARENA_UI_OPEN_PERSIST_SCRATCH_STAGE) != 0U;
            }
        } else {
            ok = true; // kArenaUiApplyNone
        }
        g_applyingFinalSwap = false;

        res.commitSucceeded = ok ? 1U : 0U;
        if (ok && effectiveMode != kArenaUiApplyNone) {
            const std::uint64_t now = GetTickCount64();
            g_skillRefreshTicks.push_back(now + 200ULL);
            g_skillRefreshTicks.push_back(now + 600ULL);
        }
    }

    Logf("[SESSION] Finalized id=%llu code=%u sel=%d slot=%u itemSlot=%u itemStorage=%d ok=%u name='%s'",
         static_cast<unsigned long long>(res.sessionId), res.resultCode,
         res.selectedIndex, res.selectedLoadoutSlot,
         chosenItemSlot, chosenItemStorage,
         static_cast<unsigned>(res.commitSucceeded), res.selectedName);
    RefreshCachedStatusMainThread();
    StoreAndDispatchResult(res, session.onComplete, session.userData);
}

void RefreshCachedStatusMainThread() {
    if (!g_hooksReady.load(std::memory_order_acquire) || g_shuttingDown.load(std::memory_order_acquire)) {
        g_cachedBaseBlockMask.store(ARENA_UI_BLOCK_NOT_INITIALIZED, std::memory_order_release);
        return;
    }
    const std::uintptr_t areaMgr = RdPtr(g_base + kRvaPMhArea);
    const std::uint32_t areaId = areaMgr ? Rd32(areaMgr + 0xD328U) : 0U;
    const bool isField = IsInQuestField(g_base);
    const bool inQuest = IsInActiveQuest(g_base);
    const std::uintptr_t save = GetActiveSave(g_base);
    const bool scratch = save && Readable(save + kSaveOffIsArenaEquip, 1) && (FastRd8(save + kSaveOffIsArenaEquip) != 0U);

    std::uint32_t mask = CheckOpenEligibility(ARENA_UI_OPEN_ALLOW_IN_QUEST);
    mask &= ~ARENA_UI_BLOCK_SESSION_BUSY;
    g_cachedAreaId.store(areaId, std::memory_order_release);
    g_cachedIsField.store(isField, std::memory_order_release);
    g_cachedInQuest.store(inQuest, std::memory_order_release);
    g_cachedScratchActive.store(scratch, std::memory_order_release);
    g_cachedBaseBlockMask.store(mask, std::memory_order_release);
}

void RequestCloseArenaUi(std::uintptr_t arenaUi) {
    const std::uintptr_t guiMgr = RdPtr(g_base + kRvaPMhGUI);
    if (guiMgr) {
        const auto closeMsg = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(
            g_base + kRvaFnGuiCloseMsgWindow);
        closeMsg(guiMgr, 0U);
    }
    if (arenaUi) {
        const auto reqClose = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(
            g_base + kRvaFnGuiRequestClose);
        reqClose(arenaUi, 1U);
    }
    g_closeReqTick = GetTickCount64();
    g_state = SessionState::Closing;
}

void TryStartQueuedSession() {
    PendingOpenRequest req;
    {
        std::lock_guard<std::mutex> lk(g_reqMu);
        if (!g_pendingOpen.pending) return;
        req = std::move(g_pendingOpen);
        g_pendingOpen = PendingOpenRequest{};
        g_pendingOpenFlag.store(false, std::memory_order_release);
    }

    auto rejectNow = [&](std::uint32_t reason) {
        Logf("[SESSION] Rejected open id=%llu reason=0x%X",
             static_cast<unsigned long long>(req.sessionId), reason);
        ArenaUiResult res{};
        res.structSize = sizeof(ArenaUiResult);
        res.sessionId = req.sessionId;
        res.appliedMode = req.applyMode;
        res.resultCode = kArenaUiResultRejected;
        res.selectedIndex = -1;
        StoreAndDispatchResult(res, req.onComplete, req.userData);
    };

    const std::uint32_t block = CheckOpenEligibility(req.openFlags);
    if (block != ARENA_UI_BLOCK_NONE) {
        rejectNow(block);
        return;
    }

    const std::uintptr_t save = GetActiveSave(g_base);
    const std::uintptr_t questMgr = RdPtr(g_base + kRvaPQuest);
    const std::uintptr_t guiMgr = RdPtr(g_base + kRvaPMhGUI);
    const std::uintptr_t areaMgr = RdPtr(g_base + kRvaPMhArea);
    if (!save || !questMgr || !guiMgr || !areaMgr) {
        rejectNow(ARENA_UI_BLOCK_NO_ARENA_UI);
        return;
    }

    const std::uint64_t tStart = GetTickCount64();
    std::vector<ResolvedSet> resolved;
    resolved.reserve(req.sets.size());
    for (std::size_t i = 0U; i < req.sets.size(); ++i) {
        ArenaUiSetDesc d = req.sets[i];
        if (i < req.hasRawAcEquip.size() && req.hasRawAcEquip[i]) {
            d.rawAcEquipPtr = &req.rawAcEquips[i];
        }
        if (i < req.hasCustomEquip.size() && req.hasCustomEquip[i]) {
            d.customEquipPtr = &req.customEquips[i];
        }
        if (i < req.hasCustomItems.size() && req.hasCustomItems[i]) {
            d.customItemsPtr = &req.customItems[i];
        }
        ResolvedSet rs;
        if (BuildResolvedSet(g_base, save, d, static_cast<std::uint32_t>(resolved.size()), rs)) {
            resolved.push_back(std::move(rs));
        }
    }
    const std::uint64_t tAfterResolve = GetTickCount64();
    if (resolved.empty()) {
        rejectNow(ARENA_UI_BLOCK_NO_SAVE);
        return;
    }

    int qIdx = FindQuestEntryIndex(g_base, questMgr, kVirtualAnchorQuestId);
    if (qIdx < 0) {
        const auto regQuest = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t)>(
            g_base + kRvaFnRegisterQuest);
        regQuest(questMgr, kVirtualAnchorQuestId);
        qIdx = FindQuestEntryIndex(g_base, questMgr, kVirtualAnchorQuestId);
    }
    if (qIdx < 0) {
        rejectNow(ARENA_UI_BLOCK_NO_ARENA_UI);
        return;
    }
    if (!g_virtualRAcEquip) {
        g_virtualRAcEquip = CreateOwnedRAcEquip(g_base);
    }
    if (!g_virtualRAcEquip || !PopulateRAcEquip(g_base, g_virtualRAcEquip, resolved)) {
        rejectNow(ARENA_UI_BLOCK_NO_ARENA_UI);
        return;
    }
    const std::uint64_t tAfterPop = GetTickCount64();

    const std::uintptr_t prepUi = FindGuiUnitByDtiCrc(guiMgr, Rd32(g_base + kRvaDtiCrcPrepare));
    if (!prepUi || !Readable(prepUi + 0x2B94U, 4)) {
        rejectNow(ARENA_UI_BLOCK_NO_ARENA_UI);
        return;
    }

    // Snapshot anchor quest rAcEquip*, prepUi questId, and 1,521-byte Arena scratch block.
    g_saved3001QuestIdx = qIdx;
    const std::uintptr_t slotAddr = questMgr + 0xAEA0U + 0x4018U + static_cast<std::uintptr_t>(qIdx) * 8U;
    g_saved3001RAcEquip = RdPtr(slotAddr);
    *reinterpret_cast<std::uintptr_t*>(slotAddr) = g_virtualRAcEquip;

    g_savedPrepUi = prepUi;
    g_savedPrepQuestId = Rd32(prepUi + 0x2B94U);
    *reinterpret_cast<std::uint32_t*>(prepUi + 0x2B94U) = kVirtualAnchorQuestId;

    g_savedArenaEquipFlag = Rd8(save + kSaveOffIsArenaEquip);
    std::memcpy(g_savedScratchWorks, reinterpret_cast<const void*>(save + kSaveOffArenaWeapon),
                sizeof(g_savedScratchWorks));
    g_hasPreOpenScratchSnap = true;

    g_active = ActiveSessionData{};
    g_active.sessionId = req.sessionId;
    g_active.applyMode = req.applyMode;
    g_active.openFlags = req.openFlags;
    g_active.title = std::move(req.title);
    g_active.sets = std::move(resolved);
    g_active.onComplete = req.onComplete;
    g_active.userData = req.userData;

    g_openAreaId = Rd32(areaMgr + 0xD328U);
    g_openStartTick = GetTickCount64();
    g_onOpenSeen = false;
    g_arenaObjPtr = 0U;
    g_arenaPage = 0U;
    g_syncedArenaObj = 0U;
    g_syncedPage = 0xFFFFFFFFu;
    g_syncedTotal = 0U;
    g_lastHoveredSlot = 0xFFFFFFFFu;
    g_prevPagePrevHeld = false;
    g_prevPageNextHeld = false;
    g_pendingOutcome = kArenaUiResultPending;
    g_confirmedSetIdx = -1;
    g_applyingFinalSwap = false;
    g_forceCloseRequested.store(false, std::memory_order_release);

    g_sessionActive.store(true, std::memory_order_release);
    g_state = SessionState::Open;

    std::uintptr_t prepArg = prepUi;
    std::uintptr_t zeroArg = 0U;
    const auto openArena = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uintptr_t*, std::uintptr_t*, std::uintptr_t)>(
        g_base + kRvaFnArenaOpenFromPrepare);
    openArena(guiMgr, &prepArg, &zeroArg, 0U);

    Logf("[SESSION] Opened Arena UI id=%llu sets=%zu mode=%u area=0x%X (resolve=%llums pop=%llums)",
         static_cast<unsigned long long>(g_active.sessionId),
         g_active.sets.size(), g_active.applyMode, g_openAreaId,
         static_cast<unsigned long long>(tAfterResolve - tStart),
         static_cast<unsigned long long>(tAfterPop - tAfterResolve));
    const std::size_t logMax = std::min<std::size_t>(g_active.sets.size(), 8U);
    for (std::size_t i = 0U; i < logMax; ++i) {
        const ResolvedSet& rs = g_active.sets[i];
        Logf("[SESSION]   set[%zu]: eq=#%u '%s' -> item=#%u (storage=%d '%s')",
             i, rs.loadoutSlot, rs.displayName.c_str(),
             rs.itemLoadoutSlot, rs.itemLoadoutStorageIdx,
             rs.itemLoadoutName.empty() ? "-" : rs.itemLoadoutName.c_str());
    }
    if (g_active.sets.size() > logMax) {
        Logf("[SESSION]   ... (%zu more sets omitted)", g_active.sets.size() - logMax);
    }
}

// ============================================================================
//  Detours
// ============================================================================

void __fastcall Detour_AreaUpdate(void* aArea) {
    DetourActiveGuard guard;
    g_origAreaUpdate(aArea);

    if (g_shuttingDown.load(std::memory_order_acquire)) return;

    const std::uintptr_t areaMgrCur = RdPtr(g_base + kRvaPMhArea);
    const std::uint32_t curAreaId = areaMgrCur ? Rd32(areaMgrCur + 0xD328U) : 0U;
    if (g_lastTrackedAreaId != 0U && curAreaId != g_lastTrackedAreaId) {
        g_skillRefreshTicks.clear();
    }
    g_lastTrackedAreaId = curAreaId;

    if (g_pendingQuestResetItemSlot != 0U || g_pendingQuestResetHasCustomItems) {
        const std::uintptr_t q = RdPtr(g_base + kRvaPQuest);
        if (!q || !Readable(q + kQuestOffHasItemBackup, 1) || Rd8(q + kQuestOffHasItemBackup) == 0U) {
            g_pendingQuestResetItemSlot = 0U;
            g_pendingQuestResetHasCustomItems = false;
        }
    }

    if (!g_skillRefreshTicks.empty()) {
        const std::uint64_t now = GetTickCount64();
        bool fired = false;
        for (auto it = g_skillRefreshTicks.begin(); it != g_skillRefreshTicks.end();) {
            if (now >= *it) {
                fired = true;
                it = g_skillRefreshTicks.erase(it);
            } else {
                ++it;
            }
        }
        if (fired) {
            const std::uintptr_t guiMgrCur = RdPtr(g_base + kRvaPMhGUI);
            const std::uintptr_t fadeMgrCur = RdPtr(g_base + kRvaPFade);
            const bool fading = fadeMgrCur && (Rd8(fadeMgrCur + 0x50U) != 0U);
            const bool loading = guiMgrCur && (Rd8(guiMgrCur + 0x146DBU) != 0U);
            if (!fading && !loading) {
                const std::uintptr_t mainPl = GetMainPlayer(g_base);
                if (mainPl && (Rd8(mainPl + 0xCU) & 0x0EU) != 0U) {
                    RebuildPlayerSkillsAndStatus(g_base, mainPl);
                }
            }
        }
    }

    if (g_state == SessionState::Idle) {
        if (g_pendingRestoreOrig.exchange(false, std::memory_order_acq_rel)) {
            const std::uintptr_t save = GetActiveSave(g_base);
            const std::uintptr_t mainPl = GetMainPlayer(g_base);
            g_inManualRestore = true;
            const bool restored = RestoreScratchEquip(g_base, save, mainPl, g_scratchBackup, g_hasScratchOverrides);
            g_inManualRestore = false;
            if (restored) {
                g_hasScratchOverrides = false;
                g_persistScratchAcrossStage = false;
                g_scratchBackup.valid = false;
                const std::uint64_t now = GetTickCount64();
                g_skillRefreshTicks.push_back(now + 200ULL);
                g_skillRefreshTicks.push_back(now + 600ULL);
            }
            RefreshCachedStatusMainThread();
        }
        const std::uint64_t nowMs = GetTickCount64();
        if (nowMs - g_lastStatusRefreshTick >= 100ULL) {
            g_lastStatusRefreshTick = nowMs;
            RefreshCachedStatusMainThread();
        }
        TryStartQueuedSession();
        return;
    }

    const std::uintptr_t guiMgr = RdPtr(g_base + kRvaPMhGUI);
    const std::uintptr_t arenaUi = g_arenaObjPtr ? g_arenaObjPtr : FindArenaCounter(guiMgr);

    if (g_state == SessionState::Open) {
        const std::uintptr_t areaMgr = RdPtr(g_base + kRvaPMhArea);
        const std::uintptr_t demoMgr = RdPtr(g_base + kRvaPEventDemo);
        const std::uintptr_t fadeMgr = RdPtr(g_base + kRvaPFade);
        const bool areaChanged = !areaMgr || (Rd32(areaMgr + 0xD328U) != g_openAreaId);
        const bool inDemo = demoMgr && (Rd8(demoMgr + 0x4D3U) != 0U);
        const bool fading = fadeMgr && (Rd8(fadeMgr + 0x50U) != 0U);
        const bool loading = guiMgr && (Rd8(guiMgr + 0x146DBU) != 0U);

        if (g_forceCloseRequested.load(std::memory_order_acquire) ||
            areaChanged || inDemo || fading || loading) {
            if (g_pendingOutcome == kArenaUiResultPending) {
                g_pendingOutcome = g_forceCloseRequested.load(std::memory_order_acquire)
                    ? kArenaUiResultCancelled : kArenaUiResultAborted;
            }
            RequestCloseArenaUi(arenaUi);
            return;
        }

        if (GetTickCount64() - g_openStartTick > 500ULL) {
            const bool uiActive = arenaUi && ((Rd32(arenaUi + 0x2298U) & 0x80000011u) != 0U);
            if (!g_onOpenSeen && !uiActive) {
                g_pendingOutcome = kArenaUiResultAborted;
                FinalizeSessionMainThread();
            }
        }
        return;
    }

    if (g_state == SessionState::Closing || g_state == SessionState::FinalizingClose) {
        const bool stillActive = arenaUi && ((Rd32(arenaUi + 0x2298U) & 0x80000011u) != 0U);
        const bool camAlive = arenaUi && (RdPtr(arenaUi + 0x3378U) != 0U);
        const std::uint64_t elapsed = GetTickCount64() - g_closeReqTick;
        if (stillActive || camAlive) {
            if (elapsed < 1500ULL) return;
        }
        FinalizeSessionMainThread();
    }
}

void __fastcall Detour_ArenaOnOpen(void* arenaObj) {
    DetourActiveGuard guard;
    if (!g_sessionActive.load(std::memory_order_acquire)) {
        g_origArenaOnOpen(arenaObj);
        return;
    }
    g_onOpenSeen = true;
    g_arenaObjPtr = reinterpret_cast<std::uintptr_t>(arenaObj);
    Logf("[SESSION] ArenaOnOpen fired id=%llu (+%llums)",
         static_cast<unsigned long long>(g_active.sessionId),
         static_cast<unsigned long long>(GetTickCount64() - g_openStartTick));
    t_inStandaloneOnOpen = true;
    t_inArenaSlotScope = true;
    g_origArenaOnOpen(arenaObj);
    t_inArenaSlotScope = false;
    t_inStandaloneOnOpen = false;

    if (g_savedPrepUi && Readable(g_savedPrepUi + 0x2B94U, 4)) {
        *reinterpret_cast<std::uint32_t*>(g_savedPrepUi + 0x2B94U) = g_savedPrepQuestId;
    }
}

std::uint8_t __fastcall Detour_OnOpenHasActiveQuest(void* questMgr) {
    DetourActiveGuard guard;
    if (t_inStandaloneOnOpen) {
        return 0U;
    }
    return g_origOnOpenHasActiveQ(questMgr);
}

void __fastcall Detour_BackupItemBarOpen(void* save) {
    DetourActiveGuard guard;
    if (t_inStandaloneOnOpen) {
        return;
    }
    g_origBackupItemBarOpen(save);
}

void __fastcall Detour_StartCommonTimer(void* guiMgr, float sec) {
    DetourActiveGuard guard;
    if (t_inStandaloneOnOpen) {
        return;
    }
    g_origStartCommonTimer(guiMgr, sec);
}

std::uint8_t __fastcall Detour_IsTimerExpired(void* guiMgr) {
    DetourActiveGuard guard;
    if (g_sessionActive.load(std::memory_order_acquire)) {
        return 0U;
    }
    return g_origIsTimerExpired(guiMgr);
}

void __fastcall Detour_ApplyAcEquipToSave(void* save, CAcEquip* equip, std::uint8_t previewOnly) {
    DetourActiveGuard guard;
    const bool standaloneBrowsing = g_sessionActive.load(std::memory_order_acquire) && !g_applyingFinalSwap;
    if (standaloneBrowsing) {
        previewOnly = 1U;
    }
    g_origApplyAcEquip(save, equip, previewOnly);

    if (standaloneBrowsing && save && equip && Readable(reinterpret_cast<std::uintptr_t>(equip), sizeof(CAcEquip))) {
        const std::uint32_t idx = equip->mId;
        if (idx < g_active.sets.size()) {
            const CustomSetMeta& meta = g_active.sets[idx].meta;
            if (meta.HasWeaponExtras()) {
                WriteWeaponExtrasToWork(reinterpret_cast<std::uintptr_t>(save) + kSaveOffArenaWeapon, meta);
            }
        }
    }
}

void __fastcall Detour_ArenaMemberList(void* arenaObj) {
    DetourActiveGuard guard;
    if (!g_sessionActive.load(std::memory_order_acquire)) {
        g_origArenaMemberList(arenaObj);
        return;
    }
    const std::uintptr_t obj = reinterpret_cast<std::uintptr_t>(arenaObj);
    const std::uintptr_t grid = obj ? RdPtr(obj + 0x29C0U) : 0U;
    const std::uintptr_t btnArr = (grid && Readable(grid + 0x1E8U, 8)) ? RdPtr(grid + 0x1E8U) : 0U;
    if (btnArr && Readable(btnArr + 5U * 8U, 4U * 8U)) {
        const auto setPlay = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(
            g_base + kRvaFnGuiSetPlay);
        for (std::uint32_t i = 5U; i < 9U; ++i) {
            const std::uintptr_t btn = RdPtr(btnArr + static_cast<std::uintptr_t>(i) * 8U);
            if (btn) setPlay(btn, 0U);
        }
    }
}

void __fastcall Detour_ArenaSetHeader(void* arenaObj) {
    DetourActiveGuard guard;
    g_origArenaSetHeader(arenaObj);
    if (!g_sessionActive.load(std::memory_order_acquire) || !arenaObj) return;

    const std::uintptr_t obj = reinterpret_cast<std::uintptr_t>(arenaObj);
    const auto setPlay = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(
        g_base + kRvaFnGuiSetPlay);
    const auto setVisible = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(
        g_base + kRvaFnGuiObjSetVisible);

    for (std::uint32_t i = 0U; i < 10U; ++i) {
        if (const std::uintptr_t star = RdPtr(obj + 0x2900U + static_cast<std::uintptr_t>(i) * 8U)) {
            setPlay(star, 0U);
        }
    }
    for (std::uint32_t i = 0U; i < 5U; ++i) {
        if (const std::uintptr_t mon = RdPtr(obj + 0x2960U + static_cast<std::uintptr_t>(i) * 8U)) {
            setVisible(mon, 0U);
        }
    }
    if (const std::uintptr_t badge = RdPtr(obj + 0x2990U)) setVisible(badge, 0U);
    if (const std::uintptr_t rec0  = RdPtr(obj + 0x29A8U)) setPlay(rec0, 0U);
    if (const std::uintptr_t rec1  = RdPtr(obj + 0x29B0U)) setPlay(rec1, 0U);
    if (const std::uintptr_t mrIc  = RdPtr(obj + 0x29B8U)) setPlay(mrIc, 0U);
    if (const std::uintptr_t recLb = RdPtr(obj + 0x2998U)) setVisible(recLb, 0U);

    UpdateHeaderAndSetTitle(obj);
}

CAcEquip* __fastcall Detour_ArenaGetEquip(void* questDataList, std::uint32_t questId, std::uint32_t idx) {
    DetourActiveGuard guard;
    if (g_sessionActive.load(std::memory_order_acquire) &&
        questId == kVirtualAnchorQuestId && idx < 5U) {
        idx = g_arenaPage * 5U + idx;
    }
    return g_origArenaGetEquip(questDataList, questId, idx);
}

void __fastcall Detour_ArenaOnUpdate(void* arenaObj) {
    DetourActiveGuard guard;
    if (!g_sessionActive.load(std::memory_order_acquire)) {
        g_origArenaOnUpdate(arenaObj);
        return;
    }

    t_inArenaSlotScope = true;
    g_origArenaOnUpdate(arenaObj);
    t_inArenaSlotScope = false;

    const std::uintptr_t obj = reinterpret_cast<std::uintptr_t>(arenaObj);
    if (!obj || !Readable(obj + 0x2A24U, 4)) return;
    if (Rd32(obj + 0x28F4U) != kVirtualAnchorQuestId) return;

    const std::uint32_t total = static_cast<std::uint32_t>(g_active.sets.size());
    if (total == 0U) return;

    const std::uint32_t curSlot = Rd32(obj + 0x2A20U);
    if (g_syncedArenaObj != obj || g_syncedPage != g_arenaPage || g_syncedTotal != total) {
        SyncArenaUiForCurrentPage(obj, false);
    } else {
        const std::uint32_t pageBase = g_arenaPage * 5U;
        const std::uint32_t visibleCount = (total > pageBase) ? std::min<std::uint32_t>(5U, total - pageBase) : 1U;
        if (visibleCount < 5U && curSlot >= visibleCount) {
            SyncArenaUiForCurrentPage(obj, false);
        } else if (curSlot != g_lastHoveredSlot) {
            g_lastHoveredSlot = curSlot;
            UpdateHeaderAndSetTitle(obj);
        }
    }
    if (total > 5U) {
        PollPageSwitchInput(obj);
    }
}

void __fastcall Detour_ArenaOnCancel(void* arenaObj) {
    DetourActiveGuard guard;
    if (!g_sessionActive.load(std::memory_order_acquire)) {
        g_origArenaOnCancel(arenaObj);
        return;
    }
    const std::uintptr_t obj = reinterpret_cast<std::uintptr_t>(arenaObj);
    if (!obj) return;
    if ((g_active.openFlags & ARENA_UI_OPEN_ALLOW_CANCEL) == 0U) return;
    if (Rd8(obj + 0x28F8U) != 0U) return;

    g_pendingOutcome = kArenaUiResultCancelled;
    *reinterpret_cast<std::uint8_t*>(obj + 0x28F8U) = 1U;
    RequestCloseArenaUi(obj);
    Logf("[SESSION] Cancelled by user (id=%llu)", static_cast<unsigned long long>(g_active.sessionId));
}

void __fastcall Detour_ArenaOnConfirm(void* arenaObj) {
    DetourActiveGuard guard;
    if (!g_sessionActive.load(std::memory_order_acquire)) {
        g_origArenaOnConfirm(arenaObj);
        return;
    }
    const std::uintptr_t obj = reinterpret_cast<std::uintptr_t>(arenaObj);
    if (!obj || !Readable(obj + 0x2A24U, 4)) return;
    if (Rd32(obj + 0x28F0U) != 1U || Rd8(obj + 0x28F8U) != 0U) return;

    const std::uint32_t slot = Rd32(obj + 0x2A20U);
    const std::uint32_t globalIdx = g_arenaPage * 5U + slot;
    g_confirmedSetIdx = static_cast<std::int32_t>(globalIdx);
    g_pendingOutcome = kArenaUiResultConfirmed;
    *reinterpret_cast<std::uint32_t*>(obj + 0x2298U) &= ~8u;
    *reinterpret_cast<std::uint8_t*>(obj + 0x28F8U) = 1U;
    RequestCloseArenaUi(obj);
    Logf("[SESSION] Confirmed set %u (id=%llu)", globalIdx, static_cast<unsigned long long>(g_active.sessionId));
}

void __fastcall Detour_ArenaOnClose(void* arenaObj) {
    DetourActiveGuard guard;
    if (!g_sessionActive.load(std::memory_order_acquire)) {
        g_origArenaOnClose(arenaObj);
        return;
    }
    t_inArenaSlotScope = true;
    g_origArenaOnClose(arenaObj);
    t_inArenaSlotScope = false;

    RestoreAnchorAndPreOpenSnapshot();
    g_arenaPage = 0U;
    g_syncedArenaObj = 0U;
    g_syncedPage = 0xFFFFFFFFu;
    if (g_pendingOutcome == kArenaUiResultPending) {
        g_pendingOutcome = kArenaUiResultCancelled;
    }
    g_closeReqTick = GetTickCount64();
    g_state = SessionState::FinalizingClose;
}

std::uint64_t __fastcall Detour_AllocPreviewSlot(void* playerMgr, std::int64_t slotId,
                                                std::uint64_t a3, std::int32_t a4) {
    DetourActiveGuard guard;
    if (ShouldRemapPreviewSlot(slotId, _ReturnAddress())) {
        slotId += kPreviewSlotOffset;
    }
    return g_origAllocPreviewSlot(playerMgr, slotId, a3, a4);
}

void __fastcall Detour_SpawnPreview(void* playerMgr, std::int64_t slotId, void* createInfo, void* xform) {
    DetourActiveGuard guard;
    if (ShouldRemapPreviewSlot(slotId, _ReturnAddress())) {
        const std::int64_t origSlot = slotId;
        if (xform && Readable(reinterpret_cast<std::uintptr_t>(xform), sizeof(g_previewTransform))) {
            std::memcpy(g_previewTransform, xform, sizeof(g_previewTransform));
            g_hasPreviewTransform = true;
        }
        const std::uint32_t globalIdx = g_arenaPage * 5U + static_cast<std::uint32_t>(origSlot - 1);
        if (createInfo && globalIdx < g_active.sets.size()) {
            const CustomSetMeta& meta = g_active.sets[globalIdx].meta;
            if (meta.hasLayered || meta.hasPigments || meta.HasWeaponExtras()) {
                if (const std::uintptr_t save = GetActiveSave(g_base)) {
                    SyncCreateInfoLayeredAndPigments(g_base, reinterpret_cast<std::uintptr_t>(createInfo), save, meta);
                }
            }
        }
        slotId += kPreviewSlotOffset;
    }
    g_origSpawnPreview(playerMgr, slotId, createInfo, xform);
}

std::uintptr_t __fastcall Detour_GetExistingPlayer(void* playerMgr, std::int64_t slotId) {
    DetourActiveGuard guard;
    if (ShouldRemapPreviewSlot(slotId, _ReturnAddress())) {
        slotId += kPreviewSlotOffset;
    }
    return g_origGetExistingPlayer(playerMgr, slotId);
}

void __fastcall Detour_FreePreviewSlot(void* playerMgr, std::int64_t slotId) {
    DetourActiveGuard guard;
    if (ShouldRemapPreviewSlot(slotId, _ReturnAddress())) {
        slotId += kPreviewSlotOffset;
    }
    g_origFreePreviewSlot(playerMgr, slotId);
}

std::uint8_t __fastcall Detour_IsPreviewReady(void* playerMgr, std::int64_t slotId) {
    DetourActiveGuard guard;
    if (ShouldRemapPreviewSlot(slotId, _ReturnAddress())) {
        slotId += kPreviewSlotOffset;
    }
    return g_origIsPreviewReady(playerMgr, slotId);
}

void __fastcall Detour_RestoreArenaEquip(void* save, std::uint8_t flag) {
    DetourActiveGuard guard;
    // 1. Guard standalone preview close from wiping an already-active Scratch backup.
    if (g_sessionActive.load(std::memory_order_acquire) && flag == 1U && g_savedArenaEquipFlag != 0U) {
        return;
    }
    // 2. Persist Scratch across stage init / quest reset when explicitly requested.
    if (!g_sessionActive.load(std::memory_order_acquire) &&
        !g_inManualRestore &&
        g_persistScratchAcrossStage && flag == 0U &&
        (IsStageInitCodeAddr(_ReturnAddress()) || IsQuestResetRestoreAddr(_ReturnAddress()))) {
        Logf("[SCRATCH] Persisting scratch across stage/reset (caller=%p)", _ReturnAddress());
        return;
    }
    const std::uintptr_t saveAddr = reinterpret_cast<std::uintptr_t>(save);
    const bool wasScratch = saveAddr && Readable(saveAddr + kSaveOffIsArenaEquip, 1) &&
                            (Rd8(saveAddr + kSaveOffIsArenaEquip) != 0U);
    if (!g_sessionActive.load(std::memory_order_acquire) && !g_inManualRestore &&
        flag == 0U && wasScratch && g_scratchBackup.valid) {
        SyncLivePouchToArenaBackupIfUnreplaced(saveAddr, g_scratchBackup);
    }
    g_origRestoreArenaEquip(save, flag);

    // 3. On native stage-exit / quest-reset restore (flag == 0), restore layered/pigments/radial too.
    if (!g_sessionActive.load(std::memory_order_acquire) && !g_inManualRestore &&
        flag == 0U && wasScratch) {
        g_skillRefreshTicks.clear();
        if (g_hasScratchOverrides && g_scratchBackup.valid) {
            RestoreScratchSaveOverridesOnly(g_base, saveAddr, g_scratchBackup);
        }
        Logf("[SCRATCH] Native FUN_14134FEE0 restore completed (caller=%p, hadOverrides=%d)",
             _ReturnAddress(), g_hasScratchOverrides ? 1 : 0);
        g_hasScratchOverrides = false;
        g_persistScratchAcrossStage = false;
        g_scratchBackup = PreArenaSnapshot{};
        RefreshCachedStatusMainThread();
    }
}

std::uint8_t __fastcall Detour_EnemyTargetFilter(void* nearbyList, void* unit) {
    DetourActiveGuard guard;
    if (unit) {
        const std::uintptr_t u = reinterpret_cast<std::uintptr_t>(unit);
        if ((FastRd8(u + kUnitOffTagBit) & 1U) != 0U) {
            if (FastRd8(u + kPlayerOffIsPreview) != 0U ||
                IsStandalonePreviewMemberId(static_cast<std::int64_t>(FastRdPtr(u + kPlayerOffMemberId)))) {
                return 0U;
            }
        }
    }
    return g_origEnemyTargetFilter(nearbyList, unit);
}

std::int32_t __fastcall Detour_GetMemberIndex(void* playerMgr, std::int64_t memberId, std::uint32_t sessionType) {
    DetourActiveGuard guard;
    if (IsStandalonePreviewMemberId(memberId)) {
        const std::uintptr_t ret = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
        if (ret >= (g_base + kRvaPreviewPoseCtrlStart) && ret < (g_base + kRvaPreviewPoseCtrlEnd)) {
            return g_origGetMemberIndex(playerMgr, memberId, sessionType);
        }
        return -1;
    }
    return g_origGetMemberIndex(playerMgr, memberId, sessionType);
}

void __fastcall Detour_RestorePreQuestItems(void* questMgr) {
    DetourActiveGuard guard;
    const std::uintptr_t q = reinterpret_cast<std::uintptr_t>(questMgr);
    const bool hadBackup = q && Readable(q + kQuestOffHasItemBackup, 1) &&
                           (Rd8(q + kQuestOffHasItemBackup) != 0U);
    g_origRestorePreQuestItems(questMgr);

    if (hadBackup && (g_pendingQuestResetItemSlot > 0U || g_pendingQuestResetHasCustomItems)) {
        if (const std::uintptr_t save = GetActiveSave(g_base)) {
            if (g_pendingQuestResetItemSlot > 0U) {
                const bool ok = CommitItemLoadout(g_base, save, g_pendingQuestResetItemSlot);
                Logf("[COMMIT] Re-applied Item Loadout #%u after sQuest::restorePreQuestItems (ok=%d)",
                     g_pendingQuestResetItemSlot, ok ? 1 : 0);
            }
            if (g_pendingQuestResetHasCustomItems) {
                const bool ok = ApplyCustomItemsToSave(g_base, save, g_pendingQuestResetCustomItems, false);
                Logf("[COMMIT] Re-applied custom items after sQuest::restorePreQuestItems (ok=%d)",
                     ok ? 1 : 0);
            }
        }
    }
}

void __fastcall Detour_BackupPreQuestItems(void* questMgr) {
    DetourActiveGuard guard;
    g_pendingQuestResetItemSlot = 0U;
    g_pendingQuestResetHasCustomItems = false;
    g_origBackupPreQuestItems(questMgr);
}

void PlayGuiSound(std::uintptr_t guiUnit, std::uintptr_t sndStrRva) {
    const std::uintptr_t guiMgr = RdPtr(g_base + kRvaPMhGUI);
    if (!guiMgr || !guiUnit || !sndStrRva) return;
    const auto reqSnd = reinterpret_cast<void(__fastcall*)(
        std::uintptr_t, const char*, std::uintptr_t, std::uint32_t, std::uint32_t)>(
        g_base + kRvaFnGuiRequestSound);
    reqSnd(guiMgr, reinterpret_cast<const char*>(g_base + sndStrRva), guiUnit, 0xFFFFFFFFu, 0U);
}

bool ExitScratchSaveOnlyMainThread(std::uintptr_t save, const char* reason) {
    if (t_inNativeScratchExit || g_inManualRestore || g_applyingFinalSwap ||
        g_sessionActive.load(std::memory_order_acquire)) {
        return false;
    }
    if (!save || !Readable(save + kSaveOffIsArenaEquip, 1) ||
        Rd8(save + kSaveOffIsArenaEquip) == 0U) {
        return false;
    }
    t_inNativeScratchExit = true;
    g_inManualRestore = true;
    const bool restored = RestoreScratchSaveStateOnly(g_base, save, g_scratchBackup, g_hasScratchOverrides);
    g_inManualRestore = false;
    t_inNativeScratchExit = false;

    if (restored) {
        g_hasScratchOverrides = false;
        g_persistScratchAcrossStage = false;
        g_scratchBackup = PreArenaSnapshot{};
        const std::uint64_t now = GetTickCount64();
        g_skillRefreshTicks.push_back(now + 200ULL);
        g_skillRefreshTicks.push_back(now + 600ULL);
        RefreshCachedStatusMainThread();
        Logf("[SCRATCH] Auto-exited scratch save state before native equip (%s)", reason ? reason : "?");
    }
    return restored;
}

bool ExitScratchForNativeEquipMainThread(std::uintptr_t save, const char* reason) {
    if (!ExitScratchSaveOnlyMainThread(save, reason)) {
        return false;
    }
    t_inNativeScratchExit = true;
    ReloadMainPlayerAfterScratchExit(g_base, save, GetMainPlayer(g_base), true);
    t_inNativeScratchExit = false;
    return true;
}

std::uint32_t __fastcall Detour_EquipBoxGetEquippedSlot(void* save, std::uint32_t category) {
    DetourActiveGuard guard;
    const std::uint32_t slot = g_origEquipBoxGetEqSlot(save, category);
    // Arena scratch slots (0x9C4..0x9CD = 2500..2509) are outside the real 0..2499 equipment box
    // and never appear in uGUIEquipBox::mWeapons. Returning >= 0x9C4 causes FUN_141de1d20's inlined
    // getEquipFromIndex loop to walk past mWeaponCount and dereference [NULL + 8] at 0x141DE1ED4.
    if (slot != 0xFFFFFFFFu && slot >= kEquipBoxCount) {
        return 0xFFFFFFFFu;
    }
    return slot;
}

void __fastcall Detour_EquipBoxSetCategory(void* equipBox, std::uint32_t category) {
    DetourActiveGuard guard;
    g_origEquipBoxSetCategory(equipBox, category);

    // Populate the top "Currently Equipped" banner with the active Scratch piece (including unowned
    // Scratch Mantles in categories 7..8) instead of "Nothing Equipped", while keeping cursor at 0.
    const std::uintptr_t box = reinterpret_cast<std::uintptr_t>(equipBox);
    if (!box || category >= 9U || g_sessionActive.load(std::memory_order_acquire)) return;

    const std::uintptr_t save = GetActiveSave(g_base);
    if (!save || !Readable(save + kSaveOffIsArenaEquip, 1) || Rd8(save + kSaveOffIsArenaEquip) == 0U) {
        return;
    }
    if (!Readable(box + 0x2298U, 4) || !Readable(box + 0x28F0U, 0xA8U) ||
        (Rd32(box + 0x2298U) & 0x80000011u) == 0U || Rd32(box + 0x28F4U) != 0U) {
        return;
    }
    const std::uintptr_t scratchWork =
        save + kSaveOffArenaWeapon + static_cast<std::uintptr_t>(category) * kEquipWorkStride;
    if (!Readable(scratchWork, kEquipWorkStride)) return;
    const std::uint32_t eqType = Rd32(scratchWork + kEquipOffEquipType);
    const std::uint32_t eqId   = Rd32(scratchWork + kEquipOffId);
    const bool validPiece = (category < 7U)
        ? (eqType != 0xFFFFFFFFu)
        : (eqType == 3U && eqId != 0xFFFFFFFFu);
    if (validPiece) {
        const auto setCurHeader = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uintptr_t)>(
            g_base + kRvaFnEquipBoxSetCurHeader);
        setCurHeader(box, scratchWork);
    }
}

void __fastcall Detour_EquipBoxRefreshBadges(void* equipBox, void* equipWork, std::uint8_t fullRefresh) {
    DetourActiveGuard guard;
    const std::uintptr_t box = reinterpret_cast<std::uintptr_t>(equipBox);
    const bool prevScope = t_inEquipBoxMode1Badges;
    t_inEquipBoxMode1Badges = box && !g_sessionActive.load(std::memory_order_acquire) &&
                              Readable(box + 0x28F0U, 8) &&
                              (Rd32(box + 0x28F0U) == 1U) && (Rd32(box + 0x28F4U) == 0U);
    g_origEquipBoxRefreshBadges(equipBox, equipWork, fullRefresh);
    t_inEquipBoxMode1Badges = prevScope;
}

std::uint8_t __fastcall Detour_EquipBoxBadgeIsEquipped(void* save, std::int32_t boxIdx) {
    DetourActiveGuard guard;
    if (t_inEquipBoxMode1Badges && boxIdx >= 0 && static_cast<std::uint32_t>(boxIdx) < kEquipBoxCount) {
        const std::uintptr_t saveAddr = reinterpret_cast<std::uintptr_t>(save);
        if (saveAddr && Readable(saveAddr + kSaveOffIsArenaEquip, 1) &&
            Rd8(saveAddr + kSaveOffIsArenaEquip) != 0U) {
            return 0U;
        }
    }
    return g_origEquipBoxBadgeIsEq(save, boxIdx);
}

void __fastcall Detour_EquipBoxOnPick(void* equipBox, std::int32_t gridSlot, std::uint64_t param3) {
    DetourActiveGuard guard;
    const std::uintptr_t box = reinterpret_cast<std::uintptr_t>(equipBox);
    bool exitedScratch = false;

    if (box && gridSlot >= 0 && !g_sessionActive.load(std::memory_order_acquire) &&
        Readable(box + 0x28F0U, 0xA8U) && Rd32(box + 0x28F0U) == 1U) {
        const std::uintptr_t save = GetActiveSave(g_base);
        if (save && Readable(save + kSaveOffIsArenaEquip, 1) && Rd8(save + kSaveOffIsArenaEquip) != 0U) {
            const std::uintptr_t pageCtrl = RdPtr(box + 0x2968U);
            const std::uintptr_t gridCtrl = RdPtr(box + 0x2950U);
            std::uintptr_t eq = 0U;
            if (pageCtrl && gridCtrl &&
                Readable(pageCtrl + 0x240U, 4) && Readable(gridCtrl + 0x1D8U, 4)) {
                const std::int32_t pageIdx  = static_cast<std::int32_t>(Rd32(pageCtrl + 0x240U));
                const std::int32_t pageSize = static_cast<std::int32_t>(Rd32(gridCtrl + 0x1D8U));
                if (pageIdx >= 0 && pageSize > 0 && gridSlot < pageSize) {
                    const std::uint64_t flatIdx64 =
                        static_cast<std::uint64_t>(pageIdx) * static_cast<std::uint64_t>(pageSize) +
                        static_cast<std::uint64_t>(gridSlot);
                    if (flatIdx64 < kEquipBoxCount) {
                        const auto getEq = reinterpret_cast<std::uintptr_t(__fastcall*)(void*, std::uint32_t)>(
                            g_base + kRvaFnEquipBoxGetFromIdx);
                        eq = getEq(equipBox, static_cast<std::uint32_t>(flatIdx64));
                    }
                }
            }

            if (eq && Readable(eq, kEquipWorkStride)) {
                const std::uint32_t eqType   = Rd32(eq + kEquipOffEquipType);
                const std::uint32_t eqKind   = Rd32(eq + kEquipOffKind);
                const std::uint32_t category = Rd32(box + 0x2990U);
                const bool canEquip =
                    (eqType == 1U) ||
                    (eqType == 0U && eqKind < 5U) ||
                    (eqType == 2U) ||
                    (eqType == 3U && (category == 7U || category == 8U)) ||
                    (eqType == 4U);

                if (canEquip) {
                    bool isPickedFullArmorSet = false;
                    bool alreadyInPreScratchSlot = false;
                    if (eqType == 0U || eqType == 2U) {
                        const std::uint32_t slotIdx  = (eqType == 2U) ? 6U : (eqKind + 1U);
                        const std::uint32_t eqBoxIdx = Rd32(eq + kEquipOffIndex);
                        if (slotIdx <= 6U && Readable(save + kSaveOffCurEquipSlots, 7U * 4U) &&
                            Rd32(save + kSaveOffCurEquipSlots + slotIdx * 4U) == eqBoxIdx) {
                            alreadyInPreScratchSlot = true;
                        }
                        if (eqType == 0U) {
                            const auto getArmorDat =
                                reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t, std::uint32_t)>(
                                    g_base + kRvaFnGetArmorBySlotId);
                            const std::uintptr_t amDat = getArmorDat(eqKind, Rd32(eq + kEquipOffId));
                            if (amDat && Readable(amDat + 0x13U, 1) && Rd8(amDat + 0x13U) == 1U) {
                                isPickedFullArmorSet = true;
                            }
                        }
                    }

                    // If picking a Full Armor Set not worn pre-Scratch, vanilla always shows a Yes/No
                    // confirmation dialog first; defer Scratch exit to Detour_SaveEquipFullSet so
                    // clicking "No" preserves the active Scratch build untouched.
                    if (!(isPickedFullArmorSet && !alreadyInPreScratchSlot)) {
                        exitedScratch = ExitScratchForNativeEquipMainThread(save, "uGUIEquipBox::onPickEquipment");
                        if (exitedScratch) {
                            if (eqType == 0U || eqType == 2U) {
                                const std::uint32_t slotIdx = (eqType == 2U) ? 6U : (eqKind + 1U);
                                if (alreadyInPreScratchSlot && slotIdx <= 6U) {
                                    if (isPickedFullArmorSet) {
                                        const auto setCurHeader =
                                            reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uintptr_t)>(
                                                g_base + kRvaFnEquipBoxSetCurHeader);
                                        setCurHeader(box, eq);
                                        Detour_EquipBoxRefreshBadges(equipBox, reinterpret_cast<void*>(eq), 1U);
                                        PlayGuiSound(box, kRvaStrSndBoxEquip);
                                        return;
                                    }
                                    auto* saveCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);
                                    EnterCriticalSection(saveCs);
                                    *reinterpret_cast<std::int32_t*>(save + kSaveOffCurEquipSlots + slotIdx * 4U) = -1;
                                    LeaveCriticalSection(saveCs);
                                }
                            } else if (eqType == 3U && (category == 7U || category == 8U)) {
                                const std::int32_t mSlot  = static_cast<std::int32_t>(category - 7U);
                                const std::int32_t toolId = static_cast<std::int32_t>(Rd32(eq + kEquipOffId));
                                const auto saveGetMantle =
                                    reinterpret_cast<std::int32_t(__fastcall*)(std::uintptr_t, std::int32_t)>(
                                        g_base + kRvaFnSaveGetMantle);
                                const auto saveSetMantle =
                                    reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::int32_t, std::int32_t)>(
                                        g_base + kRvaFnSaveSetMantle);
                                if (saveGetMantle(save, mSlot) == toolId) {
                                    saveSetMantle(save, mSlot, -1);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    g_origEquipBoxOnPick(equipBox, gridSlot, param3);

    if (exitedScratch) {
        if (const std::uintptr_t mainPl = GetMainPlayer(g_base)) {
            RebuildPlayerSkillsAndStatus(g_base, mainPl);
        }
    }
}

void __fastcall Detour_EquipMySetApply(void* mySetUi, std::uint8_t applyLayered) {
    DetourActiveGuard guard;
    const std::uintptr_t save = GetActiveSave(g_base);
    bool exitedScratch = false;
    if (!g_sessionActive.load(std::memory_order_acquire) && save) {
        exitedScratch = ExitScratchSaveOnlyMainThread(save, "uGUIEquipMySet::applyLoadout");
    }
    g_origEquipMySetApply(mySetUi, applyLayered);
    if (exitedScratch) {
        t_inNativeScratchExit = true;
        ReloadMainPlayerAfterScratchExit(g_base, save, GetMainPlayer(g_base), true);
        t_inNativeScratchExit = false;
    }
}

bool HasActiveOrCachedScratchLoadoutSlots(std::uintptr_t mySetUi) {
    const std::uintptr_t save = GetActiveSave(g_base);
    if (save && Readable(save + kSaveOffIsArenaEquip, 1) && Rd8(save + kSaveOffIsArenaEquip) != 0U) {
        return true;
    }
    if (mySetUi && Readable(mySetUi + 0x28F4U, 7U * 4U)) {
        for (std::uint32_t i = 0U; i < 7U; ++i) {
            const std::uint32_t idx = Rd32(mySetUi + 0x28F4U + i * 4U);
            if (idx != 0xFFFFFFFFu && idx >= kEquipBoxCount) {
                return true;
            }
        }
    }
    return false;
}

void __fastcall Detour_EquipMySetRegPrompt(void* ctxPtr, std::uint64_t param2, std::int32_t action) {
    DetourActiveGuard guard;
    if (action == 0 && ctxPtr && Readable(reinterpret_cast<std::uintptr_t>(ctxPtr), 8)) {
        const std::uintptr_t mySetUi = RdPtr(reinterpret_cast<std::uintptr_t>(ctxPtr));
        if (HasActiveOrCachedScratchLoadoutSlots(mySetUi)) {
            Logf("[SCRATCH] Cancelled Equipment Loadout registration prompt while temporary Arena Scratch gear is active");
            PlayGuiSound(mySetUi, kRvaStrSndCancel);
            g_origEquipMySetRegPrompt(ctxPtr, param2, 1);
            return;
        }
    }
    g_origEquipMySetRegPrompt(ctxPtr, param2, action);
}

void __fastcall Detour_EquipMySetRegister(void* mySetUi, std::uint8_t includeLayered) {
    DetourActiveGuard guard;
    if (HasActiveOrCachedScratchLoadoutSlots(reinterpret_cast<std::uintptr_t>(mySetUi))) {
        Logf("[SCRATCH] Blocked registering temporary Arena Scratch indices (0x9C4..) into saved Equipment Loadout");
        return;
    }
    g_origEquipMySetRegister(mySetUi, includeLayered);
}

void __fastcall Detour_SaveEquipWeapon(void* save, std::uint32_t boxIdx) {
    DetourActiveGuard guard;
    const std::uintptr_t saveAddr = reinterpret_cast<std::uintptr_t>(save);
    bool exitedScratch = false;
    if (boxIdx < kEquipBoxCount) {
        exitedScratch = ExitScratchSaveOnlyMainThread(saveAddr, "cUserData::equipWeapon");
    }
    g_origSaveEquipWeapon(save, boxIdx);
    if (exitedScratch) {
        t_inNativeScratchExit = true;
        ReloadMainPlayerAfterScratchExit(g_base, saveAddr, GetMainPlayer(g_base), true);
        t_inNativeScratchExit = false;
    }
}

void __fastcall Detour_SaveEquipArmorCharm(void* save, std::int32_t kind, std::uint32_t boxIdx) {
    DetourActiveGuard guard;
    const std::uintptr_t saveAddr = reinterpret_cast<std::uintptr_t>(save);
    bool exitedScratch = false;
    if (boxIdx == 0xFFFFFFFFu || boxIdx < kEquipBoxCount) {
        exitedScratch = ExitScratchSaveOnlyMainThread(saveAddr, "cUserData::equipArmorOrCharm");
    }
    g_origSaveEquipArmorCharm(save, kind, boxIdx);
    if (exitedScratch) {
        t_inNativeScratchExit = true;
        ReloadMainPlayerAfterScratchExit(g_base, saveAddr, GetMainPlayer(g_base), true);
        t_inNativeScratchExit = false;
    }
}

void __fastcall Detour_SaveEquipFullSet(void* save, std::uint32_t fullSetId) {
    DetourActiveGuard guard;
    const std::uintptr_t saveAddr = reinterpret_cast<std::uintptr_t>(save);
    const bool exitedScratch = ExitScratchSaveOnlyMainThread(saveAddr, "cUserData::equipFullArmorSet");
    g_origSaveEquipFullSet(save, fullSetId);
    if (exitedScratch) {
        t_inNativeScratchExit = true;
        ReloadMainPlayerAfterScratchExit(g_base, saveAddr, GetMainPlayer(g_base), true);
        t_inNativeScratchExit = false;
    }
}

// ============================================================================
//  Public C11 ABI v1 Implementation
// ============================================================================

bool ARENA_UI_CALL Api_IsReady() {
    return g_hooksReady.load(std::memory_order_acquire) && !g_shuttingDown.load(std::memory_order_acquire);
}

bool ARENA_UI_CALL Api_CanOpenNow(std::uint32_t openFlags, std::uint32_t* outBlockReason) {
    if (!g_hooksReady.load(std::memory_order_acquire) || g_shuttingDown.load(std::memory_order_acquire)) {
        if (outBlockReason) *outBlockReason = ARENA_UI_BLOCK_NOT_INITIALIZED;
        return false;
    }
    std::uint32_t reason = g_cachedBaseBlockMask.load(std::memory_order_acquire);
    if (g_sessionActive.load(std::memory_order_acquire) ||
        g_pendingOpenFlag.load(std::memory_order_acquire)) {
        reason |= ARENA_UI_BLOCK_SESSION_BUSY;
    }
    if (g_cachedIsField.load(std::memory_order_acquire) &&
        (openFlags & ARENA_UI_OPEN_ALLOW_IN_QUEST) == 0U) {
        reason |= ARENA_UI_BLOCK_QUEST_DISALLOWED;
    }
    if (outBlockReason) *outBlockReason = reason;
    return reason == ARENA_UI_BLOCK_NONE;
}

bool ARENA_UI_CALL Api_OpenSession(const ArenaUiSessionDesc* desc, std::uint64_t* outSessionId) {
    if (!desc || desc->structSize < offsetof(ArenaUiSessionDesc, title)) {
        return false;
    }
    if (!g_hooksReady.load(std::memory_order_acquire) || g_shuttingDown.load(std::memory_order_acquire)) {
        return false;
    }
    if (!desc->sets || desc->setCount == 0U || desc->setCount > ARENA_UI_MAX_SETS) {
        return false;
    }
    if (desc->applyMode > kArenaUiApplyAuto) {
        return false;
    }
    const std::uint32_t elemStride = desc->sets[0].structSize;
    constexpr std::uint32_t kMinV1SetSize =
        static_cast<std::uint32_t>(offsetof(ArenaUiSetDesc, rawAcEquipPtr) + sizeof(const void*));
    if (elemStride < kMinV1SetSize) {
        return false;
    }
    const std::uint32_t copyStride = (std::min)(elemStride, static_cast<std::uint32_t>(sizeof(ArenaUiSetDesc)));
    const auto* rawSetBytes = reinterpret_cast<const std::uint8_t*>(desc->sets);
    std::vector<ArenaUiSetDesc> unpacked(desc->setCount);
    for (std::uint32_t i = 0U; i < desc->setCount; ++i) {
        ArenaUiSetDesc item{};
        std::memcpy(&item, rawSetBytes + static_cast<std::size_t>(i) * elemStride, copyStride);
        if (item.structSize != elemStride) {
            return false;
        }
        if (item.kind > kArenaUiSetCustomEquip) {
            return false;
        }
        if (item.kind == kArenaUiSetRawAcEquip && !item.rawAcEquipPtr) {
            return false;
        }
        if (item.kind == kArenaUiSetCustomEquip) {
            if (elemStride < offsetof(ArenaUiSetDesc, customEquipPtr) + sizeof(const ArenaUiCustomEquip*) ||
                !item.customEquipPtr || item.customEquipPtr->structSize < sizeof(ArenaUiCustomEquip)) {
                return false;
            }
        }
        if (item.customEquipPtr && item.customEquipPtr->structSize < sizeof(ArenaUiCustomEquip)) {
            return false;
        }
        if (item.customItemsPtr && item.customItemsPtr->structSize < sizeof(ArenaUiCustomItems)) {
            return false;
        }
        unpacked[i] = item;
    }

    std::lock_guard<std::mutex> lk(g_reqMu);
    if (g_pendingOpen.pending || g_sessionActive.load(std::memory_order_acquire)) {
        return false;
    }

    const std::uint64_t id = g_nextSessionId++;
    g_pendingOpen.pending = true;
    g_pendingOpen.sessionId = id;
    g_pendingOpen.applyMode = desc->applyMode;
    g_pendingOpen.openFlags = desc->openFlags;
    g_pendingOpen.onComplete = desc->onComplete;
    g_pendingOpen.userData = desc->userData;
    {
        char titleBuf[128] = {};
        std::memcpy(titleBuf, desc->title, sizeof(titleBuf) - 1U);
        g_pendingOpen.title = titleBuf;
    }
    g_pendingOpen.sets = std::move(unpacked);
    g_pendingOpen.rawAcEquips.resize(desc->setCount);
    g_pendingOpen.hasRawAcEquip.assign(desc->setCount, false);
    g_pendingOpen.customEquips.resize(desc->setCount);
    g_pendingOpen.hasCustomEquip.assign(desc->setCount, false);
    g_pendingOpen.customItems.resize(desc->setCount);
    g_pendingOpen.hasCustomItems.assign(desc->setCount, false);
    for (std::uint32_t i = 0U; i < desc->setCount; ++i) {
        const ArenaUiSetDesc& s = g_pendingOpen.sets[i];
        if (s.kind == kArenaUiSetRawAcEquip && s.rawAcEquipPtr) {
            std::memcpy(&g_pendingOpen.rawAcEquips[i], s.rawAcEquipPtr, sizeof(CAcEquip));
            g_pendingOpen.hasRawAcEquip[i] = true;
        }
        if (s.customEquipPtr) {
            std::memcpy(&g_pendingOpen.customEquips[i], s.customEquipPtr, sizeof(ArenaUiCustomEquip));
            g_pendingOpen.customEquips[i].structSize = sizeof(ArenaUiCustomEquip);
            g_pendingOpen.hasCustomEquip[i] = true;
        }
        if (s.customItemsPtr) {
            std::memcpy(&g_pendingOpen.customItems[i], s.customItemsPtr, sizeof(ArenaUiCustomItems));
            g_pendingOpen.customItems[i].structSize = sizeof(ArenaUiCustomItems);
            g_pendingOpen.hasCustomItems[i] = true;
        }
    }
    g_pendingOpenFlag.store(true, std::memory_order_release);

    if (outSessionId) *outSessionId = id;
    return true;
}

bool ARENA_UI_CALL Api_ForceCloseSession(std::uint64_t sessionId) {
    if (!g_sessionActive.load(std::memory_order_acquire)) return false;
    if (sessionId != 0ULL && g_active.sessionId != sessionId) return false;
    g_forceCloseTargetId.store(sessionId, std::memory_order_release);
    g_forceCloseRequested.store(true, std::memory_order_release);
    return true;
}

bool ARENA_UI_CALL Api_GetSessionResult(std::uint64_t sessionId, ArenaUiResult* outResult) {
    if (!outResult || sessionId == 0ULL) return false;
    std::lock_guard<std::mutex> lk(g_reqMu);
    const auto it = g_results.find(sessionId);
    if (it == g_results.end()) {
        if (g_sessionActive.load(std::memory_order_acquire) && g_active.sessionId == sessionId) {
            ArenaUiResult pend{};
            pend.structSize = sizeof(ArenaUiResult);
            pend.sessionId = sessionId;
            pend.appliedMode = g_active.applyMode;
            pend.resultCode = kArenaUiResultPending;
            pend.selectedIndex = -1;
            *outResult = pend;
            return true;
        }
        if (g_pendingOpen.pending && g_pendingOpen.sessionId == sessionId) {
            ArenaUiResult pend{};
            pend.structSize = sizeof(ArenaUiResult);
            pend.sessionId = sessionId;
            pend.appliedMode = g_pendingOpen.applyMode;
            pend.resultCode = kArenaUiResultPending;
            pend.selectedIndex = -1;
            *outResult = pend;
            return true;
        }
        return false;
    }
    *outResult = it->second;
    return true;
}

std::uint32_t ARENA_UI_CALL Api_QuerySavedLoadouts(ArenaUiLoadoutInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return EnumerateSavedLoadouts(g_base, outBuf, capacity);
}

bool ARENA_UI_CALL Api_IsScratchEquipActive() {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    const std::uintptr_t save = GetActiveSave(g_base);
    return save && Readable(save + kSaveOffIsArenaEquip, 1) && (Rd8(save + kSaveOffIsArenaEquip) != 0U);
}

bool ARENA_UI_CALL Api_RestoreOriginalEquip() {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    if (!Api_IsScratchEquipActive()) return false;
    g_pendingRestoreOrig.store(true, std::memory_order_release);
    return true;
}

std::uint32_t ARENA_UI_CALL Api_QuerySavedItemLoadouts(ArenaUiItemLoadoutInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return EnumerateSavedItemLoadouts(g_base, outBuf, capacity);
}

bool ARENA_UI_CALL Api_CaptureCurrentEquip(ArenaUiCustomEquip* outEquip) {
    if (!outEquip || outEquip->structSize < sizeof(ArenaUiCustomEquip)) return false;
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return CaptureCurrentEquipSnapshot(g_base, *outEquip);
}

bool ARENA_UI_CALL Api_CaptureCurrentItems(ArenaUiCustomItems* outItems) {
    if (!outItems || outItems->structSize < sizeof(ArenaUiCustomItems)) return false;
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return CaptureCurrentItemsSnapshot(g_base, *outItems);
}

bool ARENA_UI_CALL Api_QueryPlayerGender(std::uint32_t* outGender) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return QueryPlayerGender(g_base, outGender);
}

std::uint32_t ARENA_UI_CALL Api_QueryWeapons(std::uint32_t wpType, ArenaUiWeaponInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryWeaponsCatalog(g_base, wpType, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryArmors(std::uint32_t equipSlot, std::uint32_t filterFlags,
                                          ArenaUiArmorInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryArmorsCatalog(g_base, equipSlot, filterFlags, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryKinsects(ArenaUiKinsectInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryKinsectsCatalog(g_base, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryMantles(ArenaUiMantleInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryMantlesCatalog(g_base, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryDecorations(ArenaUiDecoInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryDecorationsCatalog(g_base, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryItems(std::uint32_t filterFlags, ArenaUiItemInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryItemsCatalog(g_base, filterFlags, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryCraftRecipes(ArenaUiRecipeInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryCraftRecipesCatalog(g_base, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryBowgunMods(ArenaUiBowgunModInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryBowgunModsCatalog(g_base, outBuf, capacity);
}

bool ARENA_UI_CALL Api_ValidateCustomEquip(const ArenaUiCustomEquip* inEquip, ArenaUiCustomEquip* outSanitized,
                                          std::uint32_t validateFlags, std::uint32_t* outIssueMask) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return ValidateAndSanitizeEquip(g_base, inEquip, outSanitized, validateFlags, outIssueMask);
}

bool ARENA_UI_CALL Api_ValidateCustomItems(const ArenaUiCustomItems* inItems, ArenaUiCustomItems* outSanitized,
                                          std::uint32_t validateFlags, std::uint32_t* outIssueMask) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return ValidateAndSanitizeItems(g_base, inItems, outSanitized, validateFlags, outIssueMask);
}

bool ARENA_UI_CALL Api_SynthesizeRandomEquip(std::uint32_t seed, std::uint32_t wpTypeOrAny,
                                            std::uint32_t synthFlags, ArenaUiCustomEquip* outEquip) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return SynthesizeRandomLegalEquip(g_base, seed, wpTypeOrAny, synthFlags, outEquip);
}

bool ARENA_UI_CALL Api_SynthesizeRandomItems(std::uint32_t seed, const ArenaUiCustomEquip* optionalForEquip,
                                            std::uint32_t synthFlags, ArenaUiCustomItems* outItems) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return SynthesizeRandomLegalItems(g_base, seed, optionalForEquip, synthFlags, outItems);
}

std::uint32_t ARENA_UI_CALL Api_QuerySkills(ArenaUiSkillInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QuerySkillsCatalog(g_base, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryLayeredArmors(std::uint32_t filterFlags, ArenaUiLayeredArmorInfo* outBuf,
                                                 std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryLayeredArmorsCatalog(g_base, filterFlags, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryPendants(ArenaUiPendantInfo* outBuf, std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryPendantsCatalog(g_base, outBuf, capacity);
}

std::uint32_t ARENA_UI_CALL Api_QueryWeaponLayered(std::uint32_t wpType, ArenaUiWeaponLayeredInfo* outBuf,
                                                 std::uint32_t capacity) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return 0U;
    return QueryWeaponLayeredCatalog(g_base, wpType, outBuf, capacity);
}

bool ARENA_UI_CALL Api_GetWeaponInfo(std::uint32_t wpType, std::uint32_t wpId, ArenaUiWeaponInfo* outInfo) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return GetWeaponInfoById(g_base, wpType, wpId, outInfo);
}

bool ARENA_UI_CALL Api_GetArmorInfo(std::uint32_t equipSlot, std::uint32_t armorId, ArenaUiArmorInfo* outInfo) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return GetArmorInfoById(g_base, equipSlot, armorId, outInfo);
}

bool ARENA_UI_CALL Api_GetItemInfo(std::uint32_t itemId, ArenaUiItemInfo* outInfo) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return GetItemInfoById(g_base, itemId, outInfo);
}

bool ARENA_UI_CALL Api_GetDecoInfo(std::int32_t id, bool isJewelId, ArenaUiDecoInfo* outInfo) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return GetDecoInfoById(g_base, id, isJewelId, outInfo);
}

bool ARENA_UI_CALL Api_GetSkillInfo(std::uint32_t skillId, ArenaUiSkillInfo* outInfo) {
    if (!g_hooksReady.load(std::memory_order_acquire)) return false;
    return GetSkillInfoById(g_base, skillId, outInfo);
}

const ArenaUiApi g_apiTable = {
    ARENA_UI_MAGIC,
    ARENA_UI_API_VERSION,
    sizeof(ArenaUiApi),
    ARENA_UI_RUNTIME_BUILD,
    &Api_IsReady,
    &Api_CanOpenNow,
    &Api_OpenSession,
    &Api_ForceCloseSession,
    &Api_GetSessionResult,
    &Api_QuerySavedLoadouts,
    &Api_IsScratchEquipActive,
    &Api_RestoreOriginalEquip,
    &Api_QuerySavedItemLoadouts,
    &Api_CaptureCurrentEquip,
    &Api_CaptureCurrentItems,
    &Api_QueryPlayerGender,
    &Api_QueryWeapons,
    &Api_QueryArmors,
    &Api_QueryKinsects,
    &Api_QueryMantles,
    &Api_QueryDecorations,
    &Api_QueryItems,
    &Api_QueryCraftRecipes,
    &Api_QueryBowgunMods,
    &Api_ValidateCustomEquip,
    &Api_ValidateCustomItems,
    &Api_SynthesizeRandomEquip,
    &Api_SynthesizeRandomItems,
    &Api_QuerySkills,
    &Api_QueryLayeredArmors,
    &Api_QueryPendants,
    &Api_QueryWeaponLayered,
    &Api_GetWeaponInfo,
    &Api_GetArmorInfo,
    &Api_GetItemInfo,
    &Api_GetDecoInfo,
    &Api_GetSkillInfo,
};

} // namespace

bool PreAllocateSessionHookArena(std::uintptr_t exeBase) {
    g_base = exeBase;
    return g_arena.Init(exeBase, 0x4000U);
}

bool InitializeSessionRuntime(std::uintptr_t exeBase) {
    g_base = exeBase;
    if (!g_arena.Init(exeBase, 0x4000U)) {
        Logf("[INIT] HookArena::Init failed");
        return false;
    }

    bool ok = true;
    ok &= InstallChainSafeHook(g_arena, g_hkAreaUpdate, "aArea::update",
                               exeBase + kRvaHkAreaUpdate, kProlAreaUpdate, sizeof(kProlAreaUpdate), 5U,
                               reinterpret_cast<void*>(&Detour_AreaUpdate),
                               reinterpret_cast<void**>(&g_origAreaUpdate));

    ok &= InstallChainSafeHook(g_arena, g_hkArenaOnOpen, "uGUIArenaCounter::onOpen",
                               exeBase + kRvaHkArenaOnOpen, kProlArenaOnOpen, sizeof(kProlArenaOnOpen), 7U,
                               reinterpret_cast<void*>(&Detour_ArenaOnOpen),
                               reinterpret_cast<void**>(&g_origArenaOnOpen));

    ok &= InstallCallSiteHook(g_arena, g_hkOnOpenHasActiveQ, "onOpen->hasActiveQuest",
                              exeBase + kRvaHkOnOpenHasActiveQ, kCallOnOpenHasActiveQ,
                              reinterpret_cast<void*>(&Detour_OnOpenHasActiveQuest),
                              reinterpret_cast<void**>(&g_origOnOpenHasActiveQ));

    ok &= InstallChainSafeHook(g_arena, g_hkBackupItemBarOpen, "backupItemBarOnOpen",
                               exeBase + kRvaHkBackupItemBarOpen, kProlBackupItemBarOpen, sizeof(kProlBackupItemBarOpen), 5U,
                               reinterpret_cast<void*>(&Detour_BackupItemBarOpen),
                               reinterpret_cast<void**>(&g_origBackupItemBarOpen));

    ok &= InstallChainSafeHook(g_arena, g_hkStartCommonTimer, "startCommonTimer",
                               exeBase + kRvaHkStartCommonTimer, kProlStartCommonTimer, sizeof(kProlStartCommonTimer), 11U,
                               reinterpret_cast<void*>(&Detour_StartCommonTimer),
                               reinterpret_cast<void**>(&g_origStartCommonTimer));

    ok &= InstallChainSafeHook(g_arena, g_hkIsTimerExpired, "isCommonTimerExpired",
                               exeBase + kRvaHkIsTimerExpired, kProlIsTimerExpired, sizeof(kProlIsTimerExpired), 7U,
                               reinterpret_cast<void*>(&Detour_IsTimerExpired),
                               reinterpret_cast<void**>(&g_origIsTimerExpired));

    ok &= InstallChainSafeHook(g_arena, g_hkApplyAcEquipSave, "applyAcEquipToSave",
                               exeBase + kRvaHkApplyAcEquipSave, kProlApplyAcEquipSave, sizeof(kProlApplyAcEquipSave), 5U,
                               reinterpret_cast<void*>(&Detour_ApplyAcEquipToSave),
                               reinterpret_cast<void**>(&g_origApplyAcEquip));

    ok &= InstallChainSafeHook(g_arena, g_hkArenaOnCancel, "uGUIArenaCounter::onCancel",
                               exeBase + kRvaHkArenaOnCancel, kProlArenaOnCancel, sizeof(kProlArenaOnCancel), 11U,
                               reinterpret_cast<void*>(&Detour_ArenaOnCancel),
                               reinterpret_cast<void**>(&g_origArenaOnCancel));

    ok &= InstallChainSafeHook(g_arena, g_hkArenaOnConfirm, "uGUIArenaCounter::onConfirm",
                               exeBase + kRvaHkArenaOnConfirm, kProlArenaOnConfirm, sizeof(kProlArenaOnConfirm), 6U,
                               reinterpret_cast<void*>(&Detour_ArenaOnConfirm),
                               reinterpret_cast<void**>(&g_origArenaOnConfirm));

    ok &= InstallChainSafeHook(g_arena, g_hkArenaOnClose, "uGUIArenaCounter::onClose",
                               exeBase + kRvaHkArenaOnClose, kProlArenaOnClose, sizeof(kProlArenaOnClose), 5U,
                               reinterpret_cast<void*>(&Detour_ArenaOnClose),
                               reinterpret_cast<void**>(&g_origArenaOnClose));

    ok &= InstallChainSafeHook(g_arena, g_hkArenaGetEquip, "uGUIArenaCounter::getEquip",
                               exeBase + kRvaHkArenaGetEquip, kProlArenaGetEquip, sizeof(kProlArenaGetEquip), 5U,
                               reinterpret_cast<void*>(&Detour_ArenaGetEquip),
                               reinterpret_cast<void**>(&g_origArenaGetEquip));

    ok &= InstallChainSafeHook(g_arena, g_hkArenaOnUpdate, "uGUIArenaCounter::onUpdate",
                               exeBase + kRvaHkArenaOnUpdate, kProlArenaOnUpdate, sizeof(kProlArenaOnUpdate), 6U,
                               reinterpret_cast<void*>(&Detour_ArenaOnUpdate),
                               reinterpret_cast<void**>(&g_origArenaOnUpdate));

    ok &= InstallChainSafeHook(g_arena, g_hkArenaMemberList, "uGUIArenaCounter::memberList",
                               exeBase + kRvaHkArenaMemberList, kProlArenaMemberList, sizeof(kProlArenaMemberList), 5U,
                               reinterpret_cast<void*>(&Detour_ArenaMemberList),
                               reinterpret_cast<void**>(&g_origArenaMemberList));

    ok &= InstallChainSafeHook(g_arena, g_hkArenaSetHeader, "uGUIArenaCounter::setHeader",
                               exeBase + kRvaHkArenaSetHeader, kProlArenaSetHeader, sizeof(kProlArenaSetHeader), 7U,
                               reinterpret_cast<void*>(&Detour_ArenaSetHeader),
                               reinterpret_cast<void**>(&g_origArenaSetHeader));

    ok &= InstallChainSafeHook(g_arena, g_hkAllocPreviewSlot, "sPlayer::AllocPreviewSlot",
                               exeBase + kRvaHkAllocPreviewSlot, kProlAllocPreviewSlot, sizeof(kProlAllocPreviewSlot), 5U,
                               reinterpret_cast<void*>(&Detour_AllocPreviewSlot),
                               reinterpret_cast<void**>(&g_origAllocPreviewSlot));

    ok &= InstallChainSafeHook(g_arena, g_hkSpawnPreview, "sPlayer::spawnPreview",
                               exeBase + kRvaHkSpawnPreview, kProlSpawnPreview, sizeof(kProlSpawnPreview), 5U,
                               reinterpret_cast<void*>(&Detour_SpawnPreview),
                               reinterpret_cast<void**>(&g_origSpawnPreview));

    ok &= InstallChainSafeHook(g_arena, g_hkGetExistingPlayer, "sPlayer::GetExistingPlayer",
                               exeBase + kRvaHkGetExistingPlayer, kProlGetExistingPlayer, sizeof(kProlGetExistingPlayer), 7U,
                               reinterpret_cast<void*>(&Detour_GetExistingPlayer),
                               reinterpret_cast<void**>(&g_origGetExistingPlayer));

    ok &= InstallChainSafeHook(g_arena, g_hkFreePreviewSlot, "sPlayer::FreePreviewSlot",
                               exeBase + kRvaHkFreePreviewSlot, kProlFreePreviewSlot, sizeof(kProlFreePreviewSlot), 5U,
                               reinterpret_cast<void*>(&Detour_FreePreviewSlot),
                               reinterpret_cast<void**>(&g_origFreePreviewSlot));

    ok &= InstallChainSafeHook(g_arena, g_hkIsPreviewReady, "sPlayer::IsPreviewReady",
                               exeBase + kRvaHkIsPreviewReady, kProlIsPreviewReady, sizeof(kProlIsPreviewReady), 5U,
                               reinterpret_cast<void*>(&Detour_IsPreviewReady),
                               reinterpret_cast<void**>(&g_origIsPreviewReady));

    ok &= InstallChainSafeHook(g_arena, g_hkRestoreArenaEquip, "cUserData::restoreArenaEquip",
                               exeBase + kRvaHkRestoreArenaEquip, kProlRestoreArenaEquip, sizeof(kProlRestoreArenaEquip), 9U,
                               reinterpret_cast<void*>(&Detour_RestoreArenaEquip),
                               reinterpret_cast<void**>(&g_origRestoreArenaEquip));

    ok &= InstallChainSafeHook(g_arena, g_hkEnemyTargetFilter, "uEnemy::targetFilter",
                               exeBase + kRvaHkEnemyTargetFilter, kProlEnemyTargetFilter, sizeof(kProlEnemyTargetFilter), 9U,
                               reinterpret_cast<void*>(&Detour_EnemyTargetFilter),
                               reinterpret_cast<void**>(&g_origEnemyTargetFilter));

    ok &= InstallChainSafeHook(g_arena, g_hkGetMemberIndex, "sPlayer::getMemberIndex",
                               exeBase + kRvaHkGetMemberIndex, kProlGetMemberIndex, sizeof(kProlGetMemberIndex), 10U,
                               reinterpret_cast<void*>(&Detour_GetMemberIndex),
                               reinterpret_cast<void**>(&g_origGetMemberIndex));

    ok &= InstallChainSafeHook(g_arena, g_hkRestorePreQuestItems, "sQuest::restorePreQuest",
                               exeBase + kRvaHkRestorePreQuestItems, kProlRestorePreQuestItems, sizeof(kProlRestorePreQuestItems), 7U,
                               reinterpret_cast<void*>(&Detour_RestorePreQuestItems),
                               reinterpret_cast<void**>(&g_origRestorePreQuestItems));

    ok &= InstallChainSafeHook(g_arena, g_hkBackupPreQuestItems, "sQuest::backupPreQuest",
                               exeBase + kRvaHkBackupPreQuestItems, kProlBackupPreQuestItems, sizeof(kProlBackupPreQuestItems), 5U,
                               reinterpret_cast<void*>(&Detour_BackupPreQuestItems),
                               reinterpret_cast<void**>(&g_origBackupPreQuestItems));

    ok &= InstallChainSafeHook(g_arena, g_hkEquipBoxSetCategory, "uGUIEquipBox::setCategory",
                               exeBase + kRvaHkEquipBoxSetCategory, kProlEquipBoxSetCategory, sizeof(kProlEquipBoxSetCategory), 5U,
                               reinterpret_cast<void*>(&Detour_EquipBoxSetCategory),
                               reinterpret_cast<void**>(&g_origEquipBoxSetCategory));

    ok &= InstallCallSiteHook(g_arena, g_hkEquipBoxGetEqSlot, "equipBox->getEquippedSlot",
                              exeBase + kRvaHkEquipBoxGetEqSlot, kCallEquipBoxGetEqSlot,
                              reinterpret_cast<void*>(&Detour_EquipBoxGetEquippedSlot),
                              reinterpret_cast<void**>(&g_origEquipBoxGetEqSlot));

    ok &= InstallChainSafeHook(g_arena, g_hkEquipBoxOnPick, "uGUIEquipBox::onPickEquip",
                               exeBase + kRvaHkEquipBoxOnPick, kProlEquipBoxOnPick, sizeof(kProlEquipBoxOnPick), 5U,
                               reinterpret_cast<void*>(&Detour_EquipBoxOnPick),
                               reinterpret_cast<void**>(&g_origEquipBoxOnPick));

    ok &= InstallChainSafeHook(g_arena, g_hkEquipMySetApply, "uGUIEquipMySet::applySet",
                               exeBase + kRvaHkEquipMySetApply, kProlEquipMySetApply, sizeof(kProlEquipMySetApply), 9U,
                               reinterpret_cast<void*>(&Detour_EquipMySetApply),
                               reinterpret_cast<void**>(&g_origEquipMySetApply));

    ok &= InstallChainSafeHook(g_arena, g_hkEquipMySetRegister, "uGUIEquipMySet::registerSet",
                               exeBase + kRvaHkEquipMySetRegister, kProlEquipMySetRegister, sizeof(kProlEquipMySetRegister), 9U,
                               reinterpret_cast<void*>(&Detour_EquipMySetRegister),
                               reinterpret_cast<void**>(&g_origEquipMySetRegister));

    ok &= InstallChainSafeHook(g_arena, g_hkSaveEquipWeapon, "cUserData::equipWeapon",
                               exeBase + kRvaHkSaveEquipWeapon, kProlSaveEquipWeapon, sizeof(kProlSaveEquipWeapon), 5U,
                               reinterpret_cast<void*>(&Detour_SaveEquipWeapon),
                               reinterpret_cast<void**>(&g_origSaveEquipWeapon));

    ok &= InstallChainSafeHook(g_arena, g_hkSaveEquipArmorCharm, "cUserData::equipArmorCharm",
                               exeBase + kRvaHkSaveEquipArmorCharm, kProlSaveEquipArmorCharm, sizeof(kProlSaveEquipArmorCharm), 5U,
                               reinterpret_cast<void*>(&Detour_SaveEquipArmorCharm),
                               reinterpret_cast<void**>(&g_origSaveEquipArmorCharm));

    ok &= InstallChainSafeHook(g_arena, g_hkSaveEquipFullSet, "cUserData::equipFullSet",
                               exeBase + kRvaHkSaveEquipFullSet, kProlSaveEquipFullSet, sizeof(kProlSaveEquipFullSet), 5U,
                               reinterpret_cast<void*>(&Detour_SaveEquipFullSet),
                               reinterpret_cast<void**>(&g_origSaveEquipFullSet));

    ok &= InstallChainSafeHook(g_arena, g_hkEquipBoxRefreshBadges, "uGUIEquipBox::refreshBadges",
                               exeBase + kRvaHkEquipBoxRefreshBadges, kProlEquipBoxRefreshBadges, sizeof(kProlEquipBoxRefreshBadges), 8U,
                               reinterpret_cast<void*>(&Detour_EquipBoxRefreshBadges),
                               reinterpret_cast<void**>(&g_origEquipBoxRefreshBadges));

    ok &= InstallCallSiteHook(g_arena, g_hkEquipBoxBadgeIsEq, "refreshBadges->isEquipped",
                              exeBase + kRvaHkEquipBoxBadgeIsEq, kCallEquipBoxBadgeIsEq,
                              reinterpret_cast<void*>(&Detour_EquipBoxBadgeIsEquipped),
                              reinterpret_cast<void**>(&g_origEquipBoxBadgeIsEq));

    ok &= InstallChainSafeHook(g_arena, g_hkEquipMySetRegPrompt, "uGUIEquipMySet::regPrompt",
                               exeBase + kRvaHkEquipMySetRegPrompt, kProlEquipMySetRegPrompt, sizeof(kProlEquipMySetRegPrompt), 5U,
                               reinterpret_cast<void*>(&Detour_EquipMySetRegPrompt),
                               reinterpret_cast<void**>(&g_origEquipMySetRegPrompt));

    g_hooksReady.store(ok, std::memory_order_release);
    RefreshCachedStatusMainThread();
    Logf("[INIT] 35 hooks status: %s", ok ? "ALL OK" : "PARTIAL FAILURE");
    return ok;
}

void ShutdownSessionRuntime() {
    g_shuttingDown.store(true, std::memory_order_release);
    g_hooksReady.store(false, std::memory_order_release);

    InlineHook* allHooks[] = {
        &g_hkAreaUpdate, &g_hkArenaOnOpen, &g_hkOnOpenHasActiveQ, &g_hkBackupItemBarOpen,
        &g_hkStartCommonTimer, &g_hkIsTimerExpired, &g_hkApplyAcEquipSave, &g_hkArenaOnCancel,
        &g_hkArenaOnConfirm, &g_hkArenaOnClose, &g_hkArenaGetEquip, &g_hkArenaOnUpdate,
        &g_hkArenaMemberList, &g_hkArenaSetHeader, &g_hkAllocPreviewSlot, &g_hkSpawnPreview,
        &g_hkGetExistingPlayer, &g_hkFreePreviewSlot, &g_hkIsPreviewReady, &g_hkRestoreArenaEquip,
        &g_hkEnemyTargetFilter, &g_hkGetMemberIndex, &g_hkRestorePreQuestItems, &g_hkBackupPreQuestItems,
        &g_hkEquipBoxSetCategory, &g_hkEquipBoxGetEqSlot, &g_hkEquipBoxOnPick,
        &g_hkEquipMySetApply, &g_hkEquipMySetRegister, &g_hkSaveEquipWeapon, &g_hkSaveEquipArmorCharm,
        &g_hkSaveEquipFullSet, &g_hkEquipBoxRefreshBadges, &g_hkEquipBoxBadgeIsEq, &g_hkEquipMySetRegPrompt,
    };
    bool allRestored = true;
    for (InlineHook* h : allHooks) {
        allRestored &= RemoveHook(*h);
    }
    const bool drained = WaitForDetoursToDrain(200U);
    if (allRestored && drained) {
        g_arena.Shutdown();
    }
}

CachedRuntimeStatus GetCachedRuntimeStatus() {
    CachedRuntimeStatus s{};
    s.baseBlockMask = g_cachedBaseBlockMask.load(std::memory_order_acquire);
    s.areaId        = g_cachedAreaId.load(std::memory_order_acquire);
    s.inQuest       = g_cachedInQuest.load(std::memory_order_acquire);
    s.isField       = g_cachedIsField.load(std::memory_order_acquire);
    s.scratchActive = g_cachedScratchActive.load(std::memory_order_acquire);
    if (g_sessionActive.load(std::memory_order_acquire) ||
        g_pendingOpenFlag.load(std::memory_order_acquire)) {
        s.baseBlockMask |= ARENA_UI_BLOCK_SESSION_BUSY;
    }
    return s;
}

const ArenaUiApi* GetApiTable() {
    return &g_apiTable;
}

std::uintptr_t GetExeBase() {
    return g_base;
}

} // namespace arena_ui
