#include "overlay_panel.h"
#include "arena_session.h"
#include "engine_1523.h"
#include "equip_engine.h"
#include "log.h"
#include "preset_store.h"

#include "../include/arena_ui_api.h"
#include "../include/mhw_overlay_api.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace arena_ui {

namespace {

std::mutex              g_ovlMu;
const MhwOverlayApi*    g_ovl = nullptr;
MhwOverlayTabHandle     g_tab = MHW_OVERLAY_INVALID_HANDLE;
std::atomic<bool>       g_ovlRegistered{false};

// Tab UI state (accessed on RenderingThread inside onDrawTab, except result updated on main thread)
std::mutex                          g_uiStateMu;
std::vector<ArenaUiLoadoutInfo>     g_loadouts;
std::vector<uint8_t>                g_selectedFlags; // 0 or 1 per entry in g_loadouts
std::vector<ArenaUiItemLoadoutInfo> g_itemLoadouts;
std::vector<int32_t>                g_itemStorageSlots;

std::vector<SavedEquipPreset>       g_equipPresets;
std::vector<uint8_t>                g_equipPresetSelected;
std::vector<SavedItemsPreset>       g_itemPresets;
bool                                g_presetsLoadedOnce = false;

std::vector<std::string>            g_itemComboLabels;
std::vector<const char*>            g_itemComboPtrs;
bool                                g_loadoutsLoadedOnce = false;
int32_t                             g_applyModeIdx = kArenaUiApplyAuto; // 0=Commit, 1=Scratch, 2=None, 3=Auto
int32_t                             g_itemBindModeIdx = 1; // 0=None, 1=Auto Name, 2=Auto Name->Slot, 3=Auto Slot, 4+=Presets & Item Loadouts

bool                                g_optApplyLayered = true;
bool                                g_optPreserveMantleCd = true;
bool                                g_optApplyPouchScratch = true;
bool                                g_optPersistScratchStage = false;
bool                                g_optIncludeCurrentGear = false;
bool                                g_optCustomItemsPullBox = false;
bool                                g_optReopenOverlay = false;

int32_t                             g_synthWpTypeIdx = 0; // 0 = Any Weapon, 1..14 = wpType 0..13
int32_t                             g_synthSetCountIdx = 2; // 0=1, 1=3, 2=5, 3=10
bool                                g_synthMrOnly = true;
bool                                g_synthWithItems = true;
uint32_t                            g_synthNonce = 1U;

char                                g_newEquipName[96] = {};
char                                g_newItemsName[96] = {};
std::string                         g_presetStatusMsg;
bool                                g_presetStatusOk = true;

bool                            g_hasLastResult = false;
ArenaUiResult                   g_lastResult{};
uint64_t                        g_activeSessionId = 0ULL;

struct OverlayReopenCtx {
    MhwOverlayTabHandle prevTab = MHW_OVERLAY_INVALID_HANDLE;
    bool                reopen = false;
};

struct BoundItemChoice {
    uint32_t                      savedItemSlot = 0U;
    const ArenaUiItemLoadoutInfo* savedInfo = nullptr;
    const SavedItemsPreset*       customPreset = nullptr;
};

std::string TrimAscii(const char* raw) {
    if (!raw) return {};
    const std::string s(raw);
    const char* ws = " \t\r\n";
    const size_t a = s.find_first_not_of(ws);
    if (a == std::string::npos) return {};
    const size_t b = s.find_last_not_of(ws);
    return s.substr(a, b - a + 1U);
}

std::string MakeTimestampName(const char* prefix) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[64] = {};
    std::snprintf(buf, sizeof(buf), "%s_%04u%02u%02u_%02u%02u%02u",
                  prefix ? prefix : "Preset",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return std::string(buf);
}

const char* ResultCodeName(uint32_t code) {
    switch (code) {
    case kArenaUiResultPending:   return "Pending";
    case kArenaUiResultConfirmed: return "Confirmed";
    case kArenaUiResultCancelled: return "Cancelled";
    case kArenaUiResultAborted:   return "Aborted";
    case kArenaUiResultRejected:  return "Rejected";
    default:                      return "Unknown";
    }
}

void FormatBlockReasons(uint32_t mask, char* buf, size_t cap) {
    if (mask == ARENA_UI_BLOCK_NONE) {
        std::snprintf(buf, cap, "Ready");
        return;
    }
    buf[0] = '\0';
    auto append = [&](const char* s) {
        const size_t len = std::strlen(buf);
        if (len + 1U >= cap) return;
        std::snprintf(buf + len, cap - len, "%s%s", (len > 0U) ? ", " : "", s);
    };
    if (mask & ARENA_UI_BLOCK_NOT_INITIALIZED)  append("NotInit");
    if (mask & ARENA_UI_BLOCK_SESSION_BUSY)     append("Busy");
    if (mask & ARENA_UI_BLOCK_NO_SAVE)          append("NoSave");
    if (mask & ARENA_UI_BLOCK_NO_PLAYER)        append("NoPlayer");
    if (mask & ARENA_UI_BLOCK_NO_ARENA_UI)      append("NoArenaUI");
    if (mask & ARENA_UI_BLOCK_LOADING_OR_FADE)  append("Loading/Fade");
    if (mask & ARENA_UI_BLOCK_IN_EVENT_DEMO)    append("Cutscene");
    if (mask & ARENA_UI_BLOCK_QUEST_DISALLOWED) append("QuestDisallowed");
}

void RebuildItemComboLocked() {
    g_itemComboLabels.clear();
    g_itemComboPtrs.clear();
    g_itemComboLabels.emplace_back("Keep Current Pouch (None)");
    g_itemComboLabels.emplace_back("Auto-Match by Name (Preset -> Saved)");
    g_itemComboLabels.emplace_back("Auto-Match Name -> Slot (#N)");
    g_itemComboLabels.emplace_back("Auto-Match Slot (#N -> Item #N)");

    for (const SavedItemsPreset& ip : g_itemPresets) {
        char buf[192] = {};
        std::snprintf(buf, sizeof(buf), "[Preset] %s (%ui/%ua)",
                      ip.name.c_str(), ip.items.itemCount, ip.items.ammoCount);
        g_itemComboLabels.emplace_back(buf);
    }

    for (size_t i = 0U; i < g_itemLoadouts.size(); ++i) {
        const ArenaUiItemLoadoutInfo& it = g_itemLoadouts[i];
        const int32_t storageSlot = (i < g_itemStorageSlots.size()) ? g_itemStorageSlots[i] : 0;
        char buf[160] = {};
        if (storageSlot > 0 && static_cast<uint32_t>(storageSlot) != it.itemLoadoutSlot) {
            std::snprintf(buf, sizeof(buf), "#%02u [raw #%02d] %s (%ui/%ua)",
                          it.itemLoadoutSlot, storageSlot, it.name, it.itemCount, it.ammoCount);
        } else {
            std::snprintf(buf, sizeof(buf), "#%02u %s (%ui/%ua)",
                          it.itemLoadoutSlot, it.name, it.itemCount, it.ammoCount);
        }
        g_itemComboLabels.emplace_back(buf);
    }

    g_itemComboPtrs.reserve(g_itemComboLabels.size());
    for (const std::string& s : g_itemComboLabels) {
        g_itemComboPtrs.push_back(s.c_str());
    }
    if (g_itemBindModeIdx < 0 ||
        static_cast<size_t>(g_itemBindModeIdx) >= g_itemComboPtrs.size()) {
        g_itemBindModeIdx = 0;
    }
}

BoundItemChoice ResolveBoundItemLocked(const char* rawEqName, uint32_t eqLoadoutSlot) {
    BoundItemChoice out{};
    if (g_itemBindModeIdx <= 0) {
        return out;
    }
    if (g_itemBindModeIdx == 1 || g_itemBindModeIdx == 2) {
        const std::string eqName = TrimAscii(rawEqName);
        if (!eqName.empty()) {
            for (const SavedItemsPreset& ip : g_itemPresets) {
                if (TrimAscii(ip.name.c_str()) == eqName) {
                    out.customPreset = &ip;
                    return out;
                }
            }
            for (const ArenaUiItemLoadoutInfo& it : g_itemLoadouts) {
                if (TrimAscii(it.name) == eqName) {
                    out.savedInfo = &it;
                    out.savedItemSlot = it.itemLoadoutSlot;
                    return out;
                }
            }
        }
        if (g_itemBindModeIdx == 1) {
            return out;
        }
    }
    if (g_itemBindModeIdx == 2 || g_itemBindModeIdx == 3) {
        if (eqLoadoutSlot > 0U) {
            for (const ArenaUiItemLoadoutInfo& it : g_itemLoadouts) {
                if (it.itemLoadoutSlot == eqLoadoutSlot) {
                    out.savedInfo = &it;
                    out.savedItemSlot = it.itemLoadoutSlot;
                    return out;
                }
            }
        }
        return out;
    }

    const size_t relIdx = static_cast<size_t>(g_itemBindModeIdx - 4);
    if (relIdx < g_itemPresets.size()) {
        out.customPreset = &g_itemPresets[relIdx];
        return out;
    }
    const size_t savedIdx = relIdx - g_itemPresets.size();
    if (savedIdx < g_itemLoadouts.size()) {
        out.savedInfo = &g_itemLoadouts[savedIdx];
        out.savedItemSlot = g_itemLoadouts[savedIdx].itemLoadoutSlot;
        return out;
    }
    return out;
}

uint32_t CountTotalSelectedLocked() {
    uint32_t total = g_optIncludeCurrentGear ? 1U : 0U;
    for (uint8_t f : g_equipPresetSelected) {
        if (f != 0U) ++total;
    }
    for (uint8_t f : g_selectedFlags) {
        if (f != 0U) ++total;
    }
    return total;
}

void RefreshPresetsLocked(const char* autoSelectEquipName) {
    std::vector<std::string> prevSelectedIds;
    for (size_t i = 0U; i < g_equipPresets.size() && i < g_equipPresetSelected.size(); ++i) {
        if (g_equipPresetSelected[i] != 0U) {
            prevSelectedIds.push_back(g_equipPresets[i].id);
        }
    }

    const std::string wantAutoSelect = TrimAscii(autoSelectEquipName);
    g_equipPresets = ListEquipPresets();
    g_equipPresetSelected.assign(g_equipPresets.size(), 0U);
    for (size_t i = 0U; i < g_equipPresets.size(); ++i) {
        const bool wasSelected =
            std::find(prevSelectedIds.begin(), prevSelectedIds.end(), g_equipPresets[i].id) != prevSelectedIds.end();
        const bool isNew = (!wantAutoSelect.empty() && TrimAscii(g_equipPresets[i].name.c_str()) == wantAutoSelect);
        if (wasSelected || isNew) {
            if (CountTotalSelectedLocked() < ARENA_UI_MAX_SETS) {
                g_equipPresetSelected[i] = 1U;
            }
        }
    }

    g_itemPresets = ListItemsPresets();
    g_presetsLoadedOnce = true;
    RebuildItemComboLocked();
}

void RefreshLoadoutListLocked(const ArenaUiApi* api) {
    ArenaUiLoadoutInfo tmp[ARENA_UI_MAX_LOADOUTS] = {};
    const uint32_t n = api->QuerySavedLoadouts(tmp, ARENA_UI_MAX_LOADOUTS);
    g_loadouts.assign(tmp, tmp + n);
    g_selectedFlags.assign(n, 0U);
    const uint32_t autoCount = (std::min)(n, 5U);
    for (uint32_t i = 0U; i < autoCount; ++i) {
        if (CountTotalSelectedLocked() >= ARENA_UI_MAX_SETS) break;
        g_selectedFlags[i] = 1U;
    }

    ArenaUiItemLoadoutInfo itemTmp[ARENA_UI_MAX_ITEM_LOADOUTS] = {};
    const uint32_t ni = api->QuerySavedItemLoadouts(itemTmp, ARENA_UI_MAX_ITEM_LOADOUTS);
    g_itemLoadouts.assign(itemTmp, itemTmp + ni);
    g_itemStorageSlots.resize(ni, 0);
    const std::uintptr_t exeBase = GetExeBase();
    for (uint32_t i = 0U; i < ni; ++i) {
        g_itemStorageSlots[i] = QueryItemLoadoutStorageSlot(exeBase, g_itemLoadouts[i].itemLoadoutSlot);
    }
    RebuildItemComboLocked();

    g_loadoutsLoadedOnce = (n > 0U);
}

void DrawBoundItemSummaryLocked(const MhwOverlayUiApi* ui, const BoundItemChoice& bc) {
    ui->SameLine(0.0f, 8.0f);
    if (bc.customPreset) {
        char bindText[160] = {};
        std::snprintf(bindText, sizeof(bindText), "-> [Preset] %s", bc.customPreset->name.c_str());
        ui->TextColored(MHW_OVL_COL32(135, 215, 255, 255), bindText);
    } else if (bc.savedInfo) {
        char bindText[160] = {};
        std::snprintf(bindText, sizeof(bindText), "-> Item #%02u %s",
                      bc.savedInfo->itemLoadoutSlot, bc.savedInfo->name);
        ui->TextColored(MHW_OVL_COL32(130, 220, 175, 255), bindText);
    } else {
        ui->TextDisabled("-> Current Pouch");
    }
}

void ARENA_UI_CALL OnOverlaySessionComplete(uint64_t sessionId, const ArenaUiResult* result, void* userData) {
    auto* ctx = reinterpret_cast<OverlayReopenCtx*>(userData);
    {
        std::lock_guard<std::mutex> lk(g_uiStateMu);
        if (result) {
            g_lastResult = *result;
            g_hasLastResult = true;
        }
        if (g_activeSessionId == sessionId) {
            g_activeSessionId = 0ULL;
        }
    }
    if (ctx) {
        if (ctx->reopen) {
            std::lock_guard<std::mutex> lk(g_ovlMu);
            if (g_ovl && g_ovl->layers) {
                if (ctx->prevTab != MHW_OVERLAY_INVALID_HANDLE) {
                    g_ovl->layers->SetActiveTab(ctx->prevTab);
                }
                g_ovl->layers->SetPanelOpen(true);
            }
        }
        delete ctx;
    }
}

void MHW_OVERLAY_CALL OnDrawArenaUiTab(const MhwOverlayTabCtx* ctx, void*) {
    if (!ctx || !ctx->api || !ctx->api->ui) return;
    const MhwOverlayUiApi* ui = ctx->api->ui;
    const ArenaUiApi* api = GetApiTable();
    if (!api) return;

    std::lock_guard<std::mutex> lk(g_uiStateMu);

    if (!g_presetsLoadedOnce) {
        RefreshPresetsLocked(nullptr);
    }
    if (!g_loadoutsLoadedOnce) {
        RefreshLoadoutListLocked(api);
    } else if (g_itemComboPtrs.empty()) {
        RebuildItemComboLocked();
    }

    uint32_t openFlags = ARENA_UI_OPEN_ALLOW_IN_QUEST | ARENA_UI_OPEN_ALLOW_CANCEL;
    if (g_optApplyLayered)        openFlags |= ARENA_UI_OPEN_APPLY_LAYERED;
    if (g_optPreserveMantleCd)    openFlags |= ARENA_UI_OPEN_PRESERVE_MANTLE_CD;
    if (g_itemBindModeIdx == 0 || !g_optApplyPouchScratch) {
        openFlags |= ARENA_UI_OPEN_KEEP_POUCH_SCRATCH;
    }
    if (g_optPersistScratchStage) openFlags |= ARENA_UI_OPEN_PERSIST_SCRATCH_STAGE;

    const CachedRuntimeStatus st = GetCachedRuntimeStatus();
    uint32_t blockReason = 0U;
    const bool canOpen = api->CanOpenNow(openFlags, &blockReason);
    const bool canCapture = (blockReason & (ARENA_UI_BLOCK_NOT_INITIALIZED | ARENA_UI_BLOCK_NO_SAVE)) == 0U;
    const bool scratchActive = st.scratchActive;

    char reasonBuf[128] = {};
    FormatBlockReasons(blockReason, reasonBuf, sizeof(reasonBuf));

    ui->SeparatorText("Arena Equipment UI & Preset Manager");
    ui->Text("State:");
    ui->SameLine(0.0f, 8.0f);
    if (canOpen) {
        ui->StatusPill("READY", MHW_OVL_COL32(34, 120, 62, 230), MHW_OVL_COL32(72, 199, 116, 255), MHW_OVL_COL32(255, 255, 255, 255));
    } else {
        ui->StatusPill(reasonBuf, MHW_OVL_COL32(140, 62, 42, 230), MHW_OVL_COL32(235, 110, 75, 255), MHW_OVL_COL32(255, 255, 255, 255));
    }

    const char* areaKind = st.inQuest ? "In-Quest" : (st.isField ? "Field/Training" : "Hub/Village");
    char areaLine[128] = {};
    std::snprintf(areaLine, sizeof(areaLine), "Area: 0x%X (%s) | Scratch Active: %s",
                  st.areaId, areaKind, scratchActive ? "YES" : "NO");
    ui->TextDisabled(areaLine);

    if (g_hasLastResult) {
        char resLine[256] = {};
        std::snprintf(resLine, sizeof(resLine), "Last: %s | Mode=%u | Sel=%d (#%u %s) | SwapOK=%u",
                      ResultCodeName(g_lastResult.resultCode), g_lastResult.appliedMode,
                      g_lastResult.selectedIndex, g_lastResult.selectedLoadoutSlot,
                      g_lastResult.selectedName[0] ? g_lastResult.selectedName : "-",
                      static_cast<unsigned>(g_lastResult.commitSucceeded));
        ui->TextColored(MHW_OVL_COL32(160, 220, 255, 255), resLine);
    }
    if (!g_presetStatusMsg.empty()) {
        const MhwOvlCol32 col = g_presetStatusOk
            ? MHW_OVL_COL32(130, 235, 165, 255)
            : MHW_OVL_COL32(255, 130, 110, 255);
        ui->TextColored(col, g_presetStatusMsg.c_str());
    }

    ui->Spacing();

    static const char* kApplyModes[4] = {
        "Commit to Save (Real Writeback)",
        "Scratch (Temp Arena Slot)",
        "Callback Only (No Gear Swap)",
        "Auto (Saved=Commit, Custom=Scratch)"
    };
    ui->SetNextItemWidth(300.0f);
    ui->Combo("Apply Mode", &g_applyModeIdx, kApplyModes, 4);
    ui->SetNextItemWidth(300.0f);
    ui->Combo("Item Pouch", &g_itemBindModeIdx, g_itemComboPtrs.data(),
              static_cast<int32_t>(g_itemComboPtrs.size()));
    ui->Checkbox("Apply Layered & Pigments", &g_optApplyLayered);
    ui->Checkbox("Preserve Mantle Cooldowns (In-Quest)", &g_optPreserveMantleCd);
    ui->Checkbox("Custom Item Preset: Pull From Box (Uncheck = Direct Pouch)", &g_optCustomItemsPullBox);
    if (g_applyModeIdx == kArenaUiApplyScratch || g_applyModeIdx == kArenaUiApplyAuto) {
        ui->Checkbox("Scratch: Apply Bound Item Pouch (Uncheck = Keep Current)", &g_optApplyPouchScratch);
        ui->Checkbox("Scratch: Persist Across Stage Transition", &g_optPersistScratchStage);
    }
    ui->Checkbox("Include Current Gear as Set #1", &g_optIncludeCurrentGear);
    ui->Checkbox("Reopen Overlay After Close", &g_optReopenOverlay);

    ui->Spacing();

    const uint32_t totalSelected = CountTotalSelectedLocked();
    const bool openDisabled = !canOpen || totalSelected == 0U || totalSelected > ARENA_UI_MAX_SETS;
    ui->BeginDisabled(openDisabled);
    char openBtnLabel[128] = {};
    std::snprintf(openBtnLabel, sizeof(openBtnLabel), "Open Arena Equipment Select (%u sets)###arena_ui_open_btn", totalSelected);
    if (ui->Button(openBtnLabel, MhwOvlVec2{0.0f, 0.0f})) {
        struct PendingSetBuild {
            ArenaUiSetDesc desc{};
            int            equipStoreIdx = -1;
            int            itemStoreIdx  = -1;
        };
        std::vector<ArenaUiCustomEquip> customEquipsStorage;
        std::vector<ArenaUiCustomItems> customItemsStorage;
        std::vector<PendingSetBuild>    pending;
        pending.reserve(totalSelected);

        auto attachBoundItems = [&](PendingSetBuild& pb, const char* eqName, uint32_t eqSlot, bool isScratchTarget) {
            if (isScratchTarget && !g_optApplyPouchScratch) {
                return;
            }
            const BoundItemChoice bc = ResolveBoundItemLocked(eqName, eqSlot);
            if (bc.customPreset) {
                ArenaUiCustomItems ci = bc.customPreset->items;
                ci.structSize = sizeof(ArenaUiCustomItems);
                if (g_optCustomItemsPullBox) {
                    ci.flags |= ARENA_UI_ITEMS_PULL_FROM_BOX;
                } else {
                    ci.flags &= ~static_cast<uint32_t>(ARENA_UI_ITEMS_PULL_FROM_BOX);
                }
                pb.itemStoreIdx = static_cast<int>(customItemsStorage.size());
                customItemsStorage.push_back(ci);
            } else if (bc.savedItemSlot > 0U) {
                pb.desc.itemLoadoutSlot = bc.savedItemSlot;
            }
        };

        if (g_optIncludeCurrentGear) {
            PendingSetBuild pb{};
            pb.desc.structSize = sizeof(ArenaUiSetDesc);
            pb.desc.kind = kArenaUiSetPlayerCurrent;
            pb.desc.userTag = 0x4355525200000000ULL;
            std::snprintf(pb.desc.displayName, sizeof(pb.desc.displayName), "Current Gear");
            attachBoundItems(pb, "Current Gear", 0U, (g_applyModeIdx == kArenaUiApplyScratch));
            pending.push_back(pb);
        }

        for (size_t i = 0U; i < g_equipPresets.size() && pending.size() < ARENA_UI_MAX_SETS; ++i) {
            if (i >= g_equipPresetSelected.size() || g_equipPresetSelected[i] == 0U) continue;
            const SavedEquipPreset& ep = g_equipPresets[i];
            PendingSetBuild pb{};
            pb.desc.structSize = sizeof(ArenaUiSetDesc);
            pb.desc.kind = kArenaUiSetCustomEquip;
            pb.desc.userTag = 0x4551500000000000ULL | static_cast<uint64_t>(i);
            std::snprintf(pb.desc.displayName, sizeof(pb.desc.displayName), "%s", ep.name.c_str());
            pb.equipStoreIdx = static_cast<int>(customEquipsStorage.size());
            customEquipsStorage.push_back(ep.equip);
            customEquipsStorage.back().structSize = sizeof(ArenaUiCustomEquip);
            const bool isScratchTarget = (g_applyModeIdx == kArenaUiApplyScratch || g_applyModeIdx == kArenaUiApplyAuto);
            attachBoundItems(pb, ep.name.c_str(), 0U, isScratchTarget);
            pending.push_back(pb);
        }

        for (size_t i = 0U; i < g_loadouts.size() && pending.size() < ARENA_UI_MAX_SETS; ++i) {
            if (i >= g_selectedFlags.size() || g_selectedFlags[i] == 0U) continue;
            PendingSetBuild pb{};
            pb.desc.structSize = sizeof(ArenaUiSetDesc);
            pb.desc.kind = kArenaUiSetPlayerLoadout;
            pb.desc.loadoutSlot = g_loadouts[i].loadoutSlot;
            pb.desc.userTag = g_loadouts[i].loadoutSlot;
            attachBoundItems(pb, g_loadouts[i].name, g_loadouts[i].loadoutSlot,
                             (g_applyModeIdx == kArenaUiApplyScratch));
            pending.push_back(pb);
        }

        std::vector<ArenaUiSetDesc> descs;
        descs.reserve(pending.size());
        for (const PendingSetBuild& pb : pending) {
            ArenaUiSetDesc d = pb.desc;
            if (pb.equipStoreIdx >= 0) {
                d.customEquipPtr = &customEquipsStorage[static_cast<size_t>(pb.equipStoreIdx)];
            }
            if (pb.itemStoreIdx >= 0) {
                d.customItemsPtr = &customItemsStorage[static_cast<size_t>(pb.itemStoreIdx)];
            }
            descs.push_back(d);
        }

        Logf("[OVL ] Open clicked: sets=%zu customEq=%zu customItems=%zu mode=%d itemBind=%d",
             descs.size(), customEquipsStorage.size(), customItemsStorage.size(),
             g_applyModeIdx, g_itemBindModeIdx);

        auto* reopenCtx = new OverlayReopenCtx{};
        reopenCtx->reopen = g_optReopenOverlay;
        if (ctx->api->layers) {
            reopenCtx->prevTab = ctx->api->layers->GetActiveTab();
            ctx->api->layers->SetPanelOpen(false);
        }

        ArenaUiSessionDesc sdesc{};
        sdesc.structSize = sizeof(ArenaUiSessionDesc);
        sdesc.applyMode = static_cast<uint32_t>(g_applyModeIdx);
        sdesc.openFlags = openFlags;
        sdesc.setCount = static_cast<uint32_t>(descs.size());
        sdesc.sets = descs.data();
        sdesc.onComplete = &OnOverlaySessionComplete;
        sdesc.userData = reopenCtx;
        std::snprintf(sdesc.title, sizeof(sdesc.title), "Arena UI & Presets");

        uint64_t sid = 0ULL;
        if (api->OpenSession(&sdesc, &sid)) {
            g_activeSessionId = sid;
        } else {
            if (reopenCtx->reopen && ctx->api->layers) {
                ctx->api->layers->SetPanelOpen(true);
            }
            delete reopenCtx;
        }
    }
    ui->EndDisabled();

    if (scratchActive) {
        ui->SameLine(0.0f, 10.0f);
        if (ui->Button("Restore Original Gear", MhwOvlVec2{0.0f, 0.0f})) {
            api->RestoreOriginalEquip();
        }
    }

    // ---- Legal Random Synthesizer (Public C11 API) ----
    ui->SeparatorText("Legal Random Synthesizer (Public C11 API)");
    static const char* kSynthWpModes[15] = {
        "Any Weapon", "GS", "SnS", "DB", "LS", "Hammer", "HH", "Lance",
        "GL", "SA", "CB", "IG", "Bow", "HBG", "LBG"
    };
    static const char* kSynthCounts[4] = {"1 Set", "3 Sets", "5 Sets", "10 Sets"};
    static const uint32_t kSynthCountVals[4] = {1U, 3U, 5U, 10U};

    ui->SetNextItemWidth(150.0f);
    ui->Combo("Weapon##synth_wp", &g_synthWpTypeIdx, kSynthWpModes, 15);
    ui->SameLine(0.0f, 10.0f);
    ui->SetNextItemWidth(110.0f);
    ui->Combo("Sets##synth_cnt", &g_synthSetCountIdx, kSynthCounts, 4);
    ui->Checkbox("Master Rank Only (Rarity 9+)##synth_mr", &g_synthMrOnly);
    ui->SameLine(0.0f, 12.0f);
    ui->Checkbox("Synthesize Random Items/Bar/Radial##synth_it", &g_synthWithItems);

    const uint32_t reqWpType = (g_synthWpTypeIdx <= 0) ? ARENA_UI_WP_TYPE_ANY : static_cast<uint32_t>(g_synthWpTypeIdx - 1);
    const uint32_t eqSynthFlags = ARENA_UI_SYNTH_EQ_FILL_DECOS | ARENA_UI_SYNTH_EQ_FILL_MANTLES |
                                  ARENA_UI_SYNTH_EQ_UPGRADED_MANTLES | ARENA_UI_SYNTH_EQ_FILL_BOWGUN_MODS |
                                  (g_synthMrOnly ? ARENA_UI_SYNTH_EQ_MASTER_RANK_ONLY : ARENA_UI_SYNTH_EQ_NONE);

    ui->BeginDisabled(!canOpen);
    if (ui->Button("Open Legal Random Sets###btn_open_rand_sets", MhwOvlVec2{0.0f, 0.0f})) {
        const uint32_t countIdx = static_cast<uint32_t>((std::max)(0, (std::min)(g_synthSetCountIdx, 3)));
        const uint32_t targetCount = kSynthCountVals[countIdx];
        std::vector<ArenaUiCustomEquip> randEquips;
        std::vector<ArenaUiCustomItems> randItems;
        std::vector<ArenaUiSetDesc> randSets;
        randEquips.reserve(targetCount);
        randItems.reserve(targetCount);

        uint32_t playerGender = 0U;
        api->QueryPlayerGender(&playerGender);

        const uint32_t baseSeed = static_cast<uint32_t>(GetTickCount64() & 0xFFFFFFFFULL) ^ (g_synthNonce++ * 0x9E3779B9U);
        for (uint32_t i = 0U; i < targetCount; ++i) {
            ArenaUiCustomEquip eq{};
            eq.structSize = sizeof(ArenaUiCustomEquip);
            if (!api->SynthesizeRandomEquip(baseSeed + i * 7919U + 1U, reqWpType, eqSynthFlags, &eq)) {
                continue;
            }
            uint32_t eqIssues = 0U;
            api->ValidateCustomEquip(&eq, &eq, ARENA_UI_VALIDATE_DEFAULT, &eqIssues);
            randEquips.push_back(eq);

            if (g_synthWithItems) {
                ArenaUiCustomItems ci{};
                ci.structSize = sizeof(ArenaUiCustomItems);
                if (api->SynthesizeRandomItems(baseSeed + i * 104729U + 3U, &randEquips.back(), ARENA_UI_SYNTH_IT_DEFAULT, &ci)) {
                    uint32_t itIssues = 0U;
                    api->ValidateCustomItems(&ci, &ci, ARENA_UI_VALIDATE_SANITIZE, &itIssues);
                    if (g_optCustomItemsPullBox) {
                        ci.flags |= ARENA_UI_ITEMS_PULL_FROM_BOX;
                    }
                    randItems.push_back(ci);
                } else {
                    ArenaUiCustomItems emptyCi{};
                    ArenaUi_InitCustomItems(&emptyCi, ARENA_UI_ITEMS_NONE);
                    randItems.push_back(emptyCi);
                }
            }
        }

        if (!randEquips.empty()) {
            randSets.resize(randEquips.size());
            for (size_t i = 0U; i < randEquips.size(); ++i) {
                ArenaUiSetDesc& d = randSets[i];
                d.structSize = sizeof(ArenaUiSetDesc);
                d.kind = kArenaUiSetCustomEquip;
                d.userTag = 0x52414E4400000000ULL | static_cast<uint64_t>(i);
                std::snprintf(d.displayName, sizeof(d.displayName), "Rand #%zu [%s]",
                              i + 1U, WeaponTypeName(randEquips[i].wpType));
                d.customEquipPtr = &randEquips[i];
                if (g_synthWithItems && i < randItems.size() && randItems[i].flags != ARENA_UI_ITEMS_NONE) {
                    d.customItemsPtr = &randItems[i];
                }
            }

            uint32_t randOpenFlags = openFlags | ARENA_UI_OPEN_APPLY_LAYERED;
            if (g_synthWithItems) {
                randOpenFlags &= ~static_cast<uint32_t>(ARENA_UI_OPEN_KEEP_POUCH_SCRATCH);
            }

            auto* reopenCtx = new OverlayReopenCtx{};
            reopenCtx->reopen = g_optReopenOverlay;
            if (ctx->api->layers) {
                reopenCtx->prevTab = ctx->api->layers->GetActiveTab();
                ctx->api->layers->SetPanelOpen(false);
            }

            ArenaUiSessionDesc sdesc{};
            sdesc.structSize = sizeof(ArenaUiSessionDesc);
            sdesc.applyMode = kArenaUiApplyScratch;
            sdesc.openFlags = randOpenFlags;
            sdesc.setCount = static_cast<uint32_t>(randSets.size());
            sdesc.sets = randSets.data();
            sdesc.onComplete = &OnOverlaySessionComplete;
            sdesc.userData = reopenCtx;
            std::snprintf(sdesc.title, sizeof(sdesc.title), "Legal Random Builds");

            Logf("[SYNTH] Opening %zu legal random sets (gender=%u wpFilter=0x%X items=%d)",
                 randSets.size(), playerGender, reqWpType, g_synthWithItems ? 1 : 0);

            uint64_t sid = 0ULL;
            if (api->OpenSession(&sdesc, &sid)) {
                g_activeSessionId = sid;
            } else {
                if (reopenCtx->reopen && ctx->api->layers) {
                    ctx->api->layers->SetPanelOpen(true);
                }
                delete reopenCtx;
            }
        } else {
            g_presetStatusOk = false;
            g_presetStatusMsg = "Failed to synthesize legal random sets (not in active save?)";
        }
    }
    ui->EndDisabled();

    ui->SameLine(0.0f, 8.0f);
    ui->BeginDisabled(!canCapture);
    if (ui->Button("Save 1 Random Preset Pair###btn_save_rand_pair", MhwOvlVec2{0.0f, 0.0f})) {
        const uint32_t seed = static_cast<uint32_t>(GetTickCount64() & 0xFFFFFFFFULL) ^ (g_synthNonce++ * 0x9E3779B9U);
        ArenaUiCustomEquip eq{};
        eq.structSize = sizeof(ArenaUiCustomEquip);
        if (api->SynthesizeRandomEquip(seed, reqWpType, eqSynthFlags, &eq)) {
            const std::string baseName = MakeTimestampName((std::string("Rand_") + WeaponTypeName(eq.wpType)).c_str());
            std::string savedEqName;
            bool ok = SaveEquipPreset(baseName, eq, &savedEqName);
            if (ok && g_synthWithItems) {
                ArenaUiCustomItems ci{};
                ci.structSize = sizeof(ArenaUiCustomItems);
                if (api->SynthesizeRandomItems(seed ^ 0xA5A55A5AU, &eq, ARENA_UI_SYNTH_IT_DEFAULT, &ci)) {
                    ok &= SaveItemsPreset(savedEqName, ci, nullptr);
                }
            }
            if (ok) {
                RefreshPresetsLocked(savedEqName.c_str());
                g_presetStatusOk = true;
                g_presetStatusMsg = "Synthesized & saved preset pair '" + savedEqName + "'";
                Logf("[SYNTH] %s", g_presetStatusMsg.c_str());
            } else {
                g_presetStatusOk = false;
                g_presetStatusMsg = "Failed to write synthesized preset files";
            }
        } else {
            g_presetStatusOk = false;
            g_presetStatusMsg = "SynthesizeRandomEquip failed (save not loaded?)";
        }
    }
    ui->EndDisabled();

    // ---- Custom Equipment Presets (File) ----
    ui->SeparatorText("Custom Equipment Presets (File)");
    ui->SetNextItemWidth(200.0f);
    ui->InputText("##eq_preset_name", g_newEquipName, sizeof(g_newEquipName),
                  "Equip name (blank = auto)", kMhwOvlInputTextNone);
    ui->SameLine(0.0f, 6.0f);
    ui->BeginDisabled(!canCapture);
    if (ui->Button("Save Current Equip###btn_save_cur_eq", MhwOvlVec2{0.0f, 0.0f})) {
        ArenaUiCustomEquip eq{};
        eq.structSize = sizeof(ArenaUiCustomEquip);
        if (api->CaptureCurrentEquip(&eq)) {
            std::string reqName = TrimAscii(g_newEquipName);
            if (reqName.empty()) {
                reqName = MakeTimestampName(WeaponTypeName(eq.wpType));
            }
            std::string savedName;
            if (SaveEquipPreset(reqName, eq, &savedName)) {
                RefreshPresetsLocked(savedName.c_str());
                g_newEquipName[0] = '\0';
                g_presetStatusOk = true;
                g_presetStatusMsg = "Saved equip preset '" + savedName + "'";
                Logf("[PRESET] %s", g_presetStatusMsg.c_str());
            } else {
                g_presetStatusOk = false;
                g_presetStatusMsg = "Failed to write equip preset file";
            }
        } else {
            g_presetStatusOk = false;
            g_presetStatusMsg = "CaptureCurrentEquip failed (no active gear)";
        }
    }
    ui->EndDisabled();
    ui->SameLine(0.0f, 6.0f);
    if (ui->SmallButton("Reload##reload_presets")) {
        RefreshPresetsLocked(nullptr);
        g_presetStatusOk = true;
        g_presetStatusMsg = "Reloaded presets from arena_ui_presets";
    }
    ui->SameLine(0.0f, 6.0f);
    if (ui->SmallButton("All##eqp_all")) {
        for (size_t i = 0U; i < g_equipPresetSelected.size(); ++i) {
            if (g_equipPresetSelected[i] == 0U && CountTotalSelectedLocked() >= ARENA_UI_MAX_SETS) break;
            g_equipPresetSelected[i] = 1U;
        }
    }
    ui->SameLine(0.0f, 6.0f);
    if (ui->SmallButton("Clear##eqp_clr")) {
        std::fill(g_equipPresetSelected.begin(), g_equipPresetSelected.end(), static_cast<uint8_t>(0));
    }

    if (g_equipPresets.empty()) {
        ui->TextDisabled("No saved equipment presets yet. Click 'Save Current Equip' above.");
    } else if (ui->BeginChild("arena_ui_equip_presets", MhwOvlVec2{0.0f, 130.0f}, kMhwOvlChildFlagBorders, kMhwOvlWinFlagNone)) {
        for (size_t i = 0U; i < g_equipPresets.size(); ++i) {
            const SavedEquipPreset& ep = g_equipPresets[i];
            bool checked = (i < g_equipPresetSelected.size() && g_equipPresetSelected[i] != 0U);
            char label[256] = {};
            std::snprintf(label, sizeof(label), "[Preset] [%s] %s##eqp_%zu",
                          WeaponTypeName(ep.equip.wpType), ep.name.c_str(), i);
            if (ui->Checkbox(label, &checked)) {
                if (checked && CountTotalSelectedLocked() >= ARENA_UI_MAX_SETS) {
                    checked = false;
                }
                if (i < g_equipPresetSelected.size()) {
                    g_equipPresetSelected[i] = checked ? 1U : 0U;
                }
            }
            const BoundItemChoice bc = ResolveBoundItemLocked(ep.name.c_str(), 0U);
            DrawBoundItemSummaryLocked(ui, bc);
            ui->SameLine(0.0f, 8.0f);
            char delBtn[48] = {};
            std::snprintf(delBtn, sizeof(delBtn), "Del##deleq_%zu", i);
            if (ui->SmallButton(delBtn)) {
                const std::string deletedName = ep.name;
                if (DeletePresetFile(ep.filePath)) {
                    RefreshPresetsLocked(nullptr);
                    g_presetStatusOk = true;
                    g_presetStatusMsg = "Deleted equip preset '" + deletedName + "'";
                } else {
                    g_presetStatusOk = false;
                    g_presetStatusMsg = "Failed to delete '" + deletedName + "'";
                }
                break;
            }
        }
        ui->EndChild();
    }

    // ---- Custom Item / Bar / Radial Presets (File) ----
    ui->SeparatorText("Custom Item / Bar / Radial Presets (File)");
    ui->SetNextItemWidth(200.0f);
    ui->InputText("##item_preset_name", g_newItemsName, sizeof(g_newItemsName),
                  "Item preset name (blank = auto)", kMhwOvlInputTextNone);
    ui->SameLine(0.0f, 6.0f);
    ui->BeginDisabled(!canCapture);
    if (ui->Button("Save Current Items###btn_save_cur_items", MhwOvlVec2{0.0f, 0.0f})) {
        ArenaUiCustomItems ci{};
        ci.structSize = sizeof(ArenaUiCustomItems);
        if (api->CaptureCurrentItems(&ci)) {
            std::string reqName = TrimAscii(g_newItemsName);
            if (reqName.empty()) {
                reqName = MakeTimestampName("Items");
            }
            std::string savedName;
            if (SaveItemsPreset(reqName, ci, &savedName)) {
                RefreshPresetsLocked(nullptr);
                g_newItemsName[0] = '\0';
                g_presetStatusOk = true;
                g_presetStatusMsg = "Saved item preset '" + savedName + "'";
                Logf("[PRESET] %s", g_presetStatusMsg.c_str());
            } else {
                g_presetStatusOk = false;
                g_presetStatusMsg = "Failed to write item preset file";
            }
        } else {
            g_presetStatusOk = false;
            g_presetStatusMsg = "CaptureCurrentItems failed (no active save)";
        }
    }
    ui->EndDisabled();

    if (g_itemPresets.empty()) {
        ui->TextDisabled("No saved item presets yet. Click 'Save Current Items' above.");
    } else if (ui->BeginChild("arena_ui_item_presets", MhwOvlVec2{0.0f, 110.0f}, kMhwOvlChildFlagBorders, kMhwOvlWinFlagNone)) {
        for (size_t i = 0U; i < g_itemPresets.size(); ++i) {
            const SavedItemsPreset& ip = g_itemPresets[i];
            char useBtn[48] = {};
            std::snprintf(useBtn, sizeof(useBtn), "Use##useit_%zu", i);
            if (ui->SmallButton(useBtn)) {
                g_itemBindModeIdx = static_cast<int32_t>(4U + i);
            }
            ui->SameLine(0.0f, 6.0f);
            char delBtn[48] = {};
            std::snprintf(delBtn, sizeof(delBtn), "Del##delit_%zu", i);
            if (ui->SmallButton(delBtn)) {
                const std::string deletedName = ip.name;
                if (DeletePresetFile(ip.filePath)) {
                    if (g_itemBindModeIdx == static_cast<int32_t>(4U + i)) {
                        g_itemBindModeIdx = 1;
                    } else if (g_itemBindModeIdx > static_cast<int32_t>(4U + i)) {
                        --g_itemBindModeIdx;
                    }
                    RefreshPresetsLocked(nullptr);
                    g_presetStatusOk = true;
                    g_presetStatusMsg = "Deleted item preset '" + deletedName + "'";
                } else {
                    g_presetStatusOk = false;
                    g_presetStatusMsg = "Failed to delete '" + deletedName + "'";
                }
                break;
            }
            ui->SameLine(0.0f, 8.0f);
            char summary[256] = {};
            std::snprintf(summary, sizeof(summary), "[Preset] %s (%ui/%ua, Rad0: %s)",
                          ip.name.c_str(), ip.items.itemCount, ip.items.ammoCount,
                          ip.items.radialNames[0][0] ? ip.items.radialNames[0] : "-");
            const bool isSelected = (g_itemBindModeIdx == static_cast<int32_t>(4U + i));
            if (isSelected) {
                ui->TextColored(MHW_OVL_COL32(135, 215, 255, 255), summary);
            } else {
                ui->Text(summary);
            }
        }
        ui->EndChild();
    }

    // ---- In-Game Saved Loadouts (1..224) ----
    ui->SeparatorText("In-Game Saved Loadouts (Select <=64 total)");

    if (ui->SmallButton("Refresh")) {
        RefreshLoadoutListLocked(api);
    }
    ui->SameLine(0.0f, 6.0f);
    if (ui->SmallButton("First 5")) {
        std::fill(g_selectedFlags.begin(), g_selectedFlags.end(), static_cast<uint8_t>(0));
        for (size_t i = 0U; i < g_selectedFlags.size() && i < 5U; ++i) {
            if (CountTotalSelectedLocked() >= ARENA_UI_MAX_SETS) break;
            g_selectedFlags[i] = 1U;
        }
    }
    ui->SameLine(0.0f, 6.0f);
    if (ui->SmallButton("First 10")) {
        std::fill(g_selectedFlags.begin(), g_selectedFlags.end(), static_cast<uint8_t>(0));
        for (size_t i = 0U; i < g_selectedFlags.size() && i < 10U; ++i) {
            if (CountTotalSelectedLocked() >= ARENA_UI_MAX_SETS) break;
            g_selectedFlags[i] = 1U;
        }
    }
    ui->SameLine(0.0f, 6.0f);
    if (ui->SmallButton("All (<=64)")) {
        for (size_t i = 0U; i < g_selectedFlags.size(); ++i) {
            if (g_selectedFlags[i] == 0U && CountTotalSelectedLocked() >= ARENA_UI_MAX_SETS) break;
            g_selectedFlags[i] = 1U;
        }
    }
    ui->SameLine(0.0f, 6.0f);
    if (ui->SmallButton("Clear")) {
        std::fill(g_selectedFlags.begin(), g_selectedFlags.end(), static_cast<uint8_t>(0));
    }

    if (g_loadouts.empty()) {
        ui->TextDisabled("No saved loadouts found (enter a save first, then click Refresh).");
        return;
    }

    if (ui->BeginChild("arena_ui_loadout_list", MhwOvlVec2{0.0f, 190.0f}, kMhwOvlChildFlagBorders, kMhwOvlWinFlagNone)) {
        for (size_t i = 0U; i < g_loadouts.size(); ++i) {
            const ArenaUiLoadoutInfo& info = g_loadouts[i];
            bool checked = (g_selectedFlags[i] != 0U);
            char label[320] = {};
            std::snprintf(label, sizeof(label), "#%03u [%s] %s##ld_%u",
                          info.loadoutSlot, WeaponTypeName(info.wpType), info.name, info.loadoutSlot);
            if (ui->Checkbox(label, &checked)) {
                if (checked && CountTotalSelectedLocked() >= ARENA_UI_MAX_SETS) {
                    checked = false;
                }
                g_selectedFlags[i] = checked ? 1U : 0U;
            }
            const BoundItemChoice bc = ResolveBoundItemLocked(info.name, info.loadoutSlot);
            DrawBoundItemSummaryLocked(ui, bc);
        }
        ui->EndChild();
    }
}

} // namespace

bool TryRegisterOverlayTab() {
    if (g_ovlRegistered.load(std::memory_order_acquire)) return true;
    const MhwOverlayApi* ovl = MhwOverlay_TryAcquire();
    if (!ovl || !ovl->IsReady || !ovl->IsReady() || !ovl->layers) return false;

    std::lock_guard<std::mutex> lk(g_ovlMu);
    if (g_ovlRegistered.load(std::memory_order_acquire)) return true;

    MhwOverlayTabDesc td{};
    td.structSize = sizeof(MhwOverlayTabDesc);
    td.id = "arena_ui";
    td.ownerMod = "arena_ui";
    td.label = "Arena UI";
    td.sortOrder = 85;
    td.onDrawTab = &OnDrawArenaUiTab;
    td.userData = nullptr;

    const MhwOverlayTabHandle tab = ovl->layers->RegisterTab(&td);
    if (tab != MHW_OVERLAY_INVALID_HANDLE) {
        g_ovl = ovl;
        g_tab = tab;
        g_ovlRegistered.store(true, std::memory_order_release);
        Logf("[OVL ] Registered optional mhw_overlay tab 'Arena UI'");
        return true;
    }
    return false;
}

void UnregisterOverlayTab() {
    std::lock_guard<std::mutex> lk(g_ovlMu);
    if (g_ovl && g_ovl->layers && g_tab != MHW_OVERLAY_INVALID_HANDLE) {
        g_ovl->layers->UnregisterTab(g_tab);
    }
    g_tab = MHW_OVERLAY_INVALID_HANDLE;
    g_ovl = nullptr;
    g_ovlRegistered.store(false, std::memory_order_release);
}

} // namespace arena_ui
