#include "equip_engine.h"
#include "engine_1523.h"
#include "log.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace arena_ui {

namespace {

std::string TrimStr(std::string s) {
    const char* ws = " \t\r\n";
    const std::size_t a = s.find_first_not_of(ws);
    if (a == std::string::npos) return {};
    const std::size_t b = s.find_last_not_of(ws);
    return s.substr(a, b - a + 1U);
}

CAcEquip MakeEmptyAcEquip() {
    CAcEquip e{};
    for (int i = 0; i < 5; ++i) e.mBowgunMods[i] = 0xFFFFFFFFu;
    for (int i = 0; i < 5; ++i) e.mArmors[i] = -1;
    e.mCharm = -1;
    e.mMantles[0] = 0xFFFFFFFFu;
    e.mMantles[1] = 0xFFFFFFFFu;
    e.mKinsectId = 0xFFFFFFFFu;
    return e;
}

constexpr std::uint32_t kJewelCacheCap = 2048U;
std::mutex g_lookupCacheMu;
bool g_armorCacheBuilt = false;
std::unordered_map<std::uintptr_t, std::int32_t> g_armorPtrToRow;
bool g_weaponCacheBuilt[14] = {};
std::unordered_map<std::uintptr_t, std::uint32_t> g_weaponPtrToRow[14];
bool g_kinsectCacheBuilt = false;
std::unordered_map<std::uintptr_t, std::uint32_t> g_kinsectPtrToRow;
bool g_jewelCacheBuilt[kJewelCacheCap] = {};
std::uint32_t g_jewelToItemCache[kJewelCacheCap] = {};

bool EnsureArmorRowCacheLocked(std::uintptr_t exeBase) {
    if (g_armorCacheBuilt) return true;
    const std::uintptr_t amRes = RdPtr(exeBase + kRvaPArmorDataList);
    if (!amRes || !Readable(amRes + 0xB8U, 0x18U)) return false;
    const std::uint32_t count = FastRd32(amRes + 0xB8U);
    const std::uintptr_t arr = FastRdPtr(amRes + 0xC8U);
    if (!arr || count == 0U || count > 32768U ||
        !Readable(arr, static_cast<std::size_t>(count) * 8U)) {
        return false;
    }
    g_armorPtrToRow.reserve(count);
    for (std::uint32_t row = 0U; row < count; ++row) {
        const std::uintptr_t ptr = FastRdPtr(arr + static_cast<std::uintptr_t>(row) * 8U);
        if (ptr != 0U) {
            g_armorPtrToRow.emplace(ptr, static_cast<std::int32_t>(row));
        }
    }
    g_armorCacheBuilt = !g_armorPtrToRow.empty();
    return g_armorCacheBuilt;
}

std::uint32_t ConvertJewelToItemId(std::uintptr_t exeBase, std::int32_t jewelId) {
    if (jewelId < 0) return 0U;
    if (static_cast<std::uint32_t>(jewelId) < kJewelCacheCap) {
        std::lock_guard<std::mutex> lk(g_lookupCacheMu);
        if (g_jewelCacheBuilt[jewelId]) {
            return g_jewelToItemCache[jewelId];
        }
        const auto fn = reinterpret_cast<std::uint32_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnJewelToItemId);
        const std::uint32_t val = fn(jewelId);
        g_jewelToItemCache[jewelId] = val;
        g_jewelCacheBuilt[jewelId] = true;
        return val;
    }
    const auto fn = reinterpret_cast<std::uint32_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnJewelToItemId);
    return fn(jewelId);
}

std::int32_t ConvertItemToJewelId(std::uintptr_t exeBase, std::uint32_t itemId) {
    if (itemId == 0U || itemId == 0xFFFFFFFFu) return -1;
    const auto fn = reinterpret_cast<std::int32_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnItemIdToJewelId);
    return fn(static_cast<std::int32_t>(itemId));
}

void ApplyCustomEquipExtrasToMeta(const ArenaUiCustomEquip& ce, CustomSetMeta& meta) {
    const std::uint32_t f = ce.flags;
    if ((f & ARENA_UI_EQUIP_HAS_WEAPON_LAYERED) != 0U) {
        meta.hasWeaponLayered = true;
        meta.weaponLayeredBase = ce.weaponLayeredBase;
        meta.weaponLayeredParts = ce.weaponLayeredParts;
    }
    if ((f & ARENA_UI_EQUIP_HAS_PENDANT) != 0U) {
        meta.hasPendant = (ce.pendantId >= 0);
        meta.pendantId = ce.pendantId;
    }
    if ((f & ARENA_UI_EQUIP_HAS_CUSTOM_PARTS) != 0U) {
        meta.hasCustomParts = true;
        std::memcpy(meta.customParts, ce.customParts, sizeof(meta.customParts));
    }
    if ((f & ARENA_UI_EQUIP_HAS_SAFI_AWAKEN) != 0U) {
        meta.hasSafiAwaken = true;
        std::memcpy(meta.safiAwaken, ce.safiAwaken, sizeof(meta.safiAwaken));
    }
    if ((f & ARENA_UI_EQUIP_HAS_LAYERED) != 0U) {
        meta.hasLayered = true;
        for (int i = 0; i < 6; ++i) {
            meta.layered[i] = ce.layeredIds[i];
        }
    }
    if ((f & ARENA_UI_EQUIP_HAS_PIGMENTS) != 0U) {
        meta.hasPigments = true;
        meta.pigments.armorEnable    = ce.armorPigmentEnable;
        meta.pigments.armorRainbow   = ce.armorPigmentRainbow;
        meta.pigments.layeredEnable  = ce.layeredPigmentEnable;
        meta.pigments.layeredRainbow = ce.layeredPigmentRainbow;
        for (int i = 0; i < 6; ++i) {
            meta.pigments.armorRgba[i]   = ce.armorPigmentRgba[i];
            meta.pigments.layeredRgba[i] = ce.layeredPigmentRgba[i];
        }
    }
}

std::uint32_t ResolveWeaponRowIndex(std::uintptr_t exeBase, std::uint32_t wpType, std::uint32_t wpId) {
    if (wpType >= 14U || wpId >= 0x141U) return 0U;
    const std::uintptr_t resMgr = RdPtr(exeBase + kRvaPResidentData);
    if (!resMgr) return 0U;
    const std::uintptr_t wpData = resMgr + 0x58U;
    std::uintptr_t target = 0U;
    if (wpType >= 11U) {
        const auto byId = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t, std::int32_t, std::uint32_t)>(
            exeBase + kRvaFnGetRangedWpById);
        target = byId(wpData, static_cast<std::int32_t>(wpType), wpId);
    } else {
        const auto byId = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t, std::uint32_t, std::uint32_t)>(
            exeBase + kRvaFnGetMeleeWpById);
        target = byId(wpData, wpType, wpId);
    }
    if (!target) return 0U;

    std::lock_guard<std::mutex> lk(g_lookupCacheMu);
    if (!g_weaponCacheBuilt[wpType]) {
        const auto byRow = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t, std::uint32_t)>(
            exeBase + ((wpType >= 11U) ? kRvaFnGetRangedWpByRow : kRvaFnGetMeleeWpByRow));
        g_weaponPtrToRow[wpType].reserve(0x141U);
        for (std::uint32_t row = 0U; row < 0x141U; ++row) {
            const std::uintptr_t p = byRow(wpType, row);
            if (p != 0U) {
                g_weaponPtrToRow[wpType].emplace(p, row);
            }
        }
        g_weaponCacheBuilt[wpType] = true;
    }
    const auto it = g_weaponPtrToRow[wpType].find(target);
    return (it != g_weaponPtrToRow[wpType].end()) ? it->second : 0U;
}

std::int32_t ResolveArmorRowIndex(std::uintptr_t exeBase, std::uint32_t armorSlot, std::uint32_t armorId) {
    if (armorSlot >= 6U || armorId == 0xFFFFFFFFu) return -1;
    const auto bySlotId = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t, std::uint32_t)>(
        exeBase + kRvaFnGetArmorBySlotId);
    const std::uintptr_t target = bySlotId(armorSlot, armorId);
    if (!target) return -1;

    std::lock_guard<std::mutex> lk(g_lookupCacheMu);
    if (EnsureArmorRowCacheLocked(exeBase)) {
        const auto it = g_armorPtrToRow.find(target);
        if (it != g_armorPtrToRow.end()) return it->second;
    }
    const std::uintptr_t amRes = RdPtr(exeBase + kRvaPArmorDataList);
    if (!amRes || !Readable(amRes + 0xB8U, 8)) return -1;
    const std::uint32_t count = (std::min)(FastRd32(amRes + 0xB8U), 32768U);
    const auto byRow = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnGetArmorByRow);
    for (std::uint32_t row = 0U; row < count; ++row) {
        if (byRow(row) == target) return static_cast<std::int32_t>(row);
    }
    return -1;
}

std::uint32_t ResolveKinsectRowIndex(std::uintptr_t exeBase, std::uint32_t kinsectId) {
    if (kinsectId >= 0xC9U) return 0xFFFFFFFFu;
    const auto byId = reinterpret_cast<std::uintptr_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnGetKinsectById);
    const std::uintptr_t target = byId(static_cast<std::int32_t>(kinsectId));
    if (!target) return 0xFFFFFFFFu;

    std::lock_guard<std::mutex> lk(g_lookupCacheMu);
    if (!g_kinsectCacheBuilt) {
        const auto byRow = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnGetKinsectByRow);
        g_kinsectPtrToRow.reserve(0xC9U);
        for (std::uint32_t row = 0U; row < 0xC9U; ++row) {
            const std::uintptr_t p = byRow(row);
            if (p != 0U) {
                g_kinsectPtrToRow.emplace(p, row);
            }
        }
        g_kinsectCacheBuilt = true;
    }
    const auto it = g_kinsectPtrToRow.find(target);
    return (it != g_kinsectPtrToRow.end()) ? it->second : 0xFFFFFFFFu;
}

void CopyPouchWorksToAcEquip(std::uintptr_t itemBase, std::uint32_t itemSlots,
                             std::uintptr_t ammoBase, std::uint32_t ammoSlots,
                             CAcEquip& out, bool copyItems, bool copyAmmo) {
    if (copyItems) {
        std::memset(out.mItemIds, 0, sizeof(out.mItemIds));
        std::memset(out.mItemCounts, 0, sizeof(out.mItemCounts));
        if (itemSlots > 0U && Readable(itemBase, static_cast<std::size_t>(itemSlots) * 0x10U)) {
            std::uint32_t dst = 0U;
            for (std::uint32_t i = 0U; i < itemSlots && dst < 24U; ++i) {
                const std::uintptr_t w = itemBase + static_cast<std::uintptr_t>(i) * 0x10U;
                const std::uint32_t id = FastRd32(w + 0x08U);
                const std::uint32_t cnt = FastRd32(w + 0x0CU);
                if (id != 0U && cnt != 0U) {
                    out.mItemIds[dst] = id;
                    out.mItemCounts[dst] = cnt;
                    ++dst;
                }
            }
        }
    }
    if (copyAmmo) {
        std::memset(out.mAmmoIds, 0, sizeof(out.mAmmoIds));
        std::memset(out.mAmmoCounts, 0, sizeof(out.mAmmoCounts));
        if (ammoSlots > 0U && Readable(ammoBase, static_cast<std::size_t>(ammoSlots) * 0x10U)) {
            std::uint32_t dst = 0U;
            for (std::uint32_t i = 0U; i < ammoSlots && dst < 16U; ++i) {
                const std::uintptr_t w = ammoBase + static_cast<std::uintptr_t>(i) * 0x10U;
                const std::uint32_t id = FastRd32(w + 0x08U);
                const std::uint32_t cnt = FastRd32(w + 0x0CU);
                if (id != 0U && cnt != 0U) {
                    out.mAmmoIds[dst] = id;
                    out.mAmmoCounts[dst] = cnt;
                    ++dst;
                }
            }
        }
    }
}

std::int32_t ResolveItemLoadoutStorageIdx(std::uintptr_t save, std::uint32_t oneBasedDisplaySlot) {
    if (!save || oneBasedDisplaySlot == 0U || oneBasedDisplaySlot > kItemSetUiCount) return -1;
    const std::uint32_t dispIdx = oneBasedDisplaySlot - 1U;
    if (!Readable(save + kSaveOffItemSetIndices + dispIdx, 1)) return -1;
    const std::int8_t storageIdx = static_cast<std::int8_t>(Rd8(save + kSaveOffItemSetIndices + dispIdx));
    if (storageIdx < 0 || static_cast<std::uint32_t>(storageIdx) >= kItemSetUiCount) return -1;
    return static_cast<std::int32_t>(storageIdx);
}

std::string ReadItemLoadoutDisplayName(std::uintptr_t save, std::uint32_t storageIdx) {
    if (!save || storageIdx >= kItemSetUiCount) {
        return "Item Loadout " + std::to_string(storageIdx + 1U);
    }
    const std::uintptr_t entry = save + kSaveOffItemSets +
        static_cast<std::uintptr_t>(storageIdx) * kItemSetStride;
    char rawName[33] = {};
    if (Readable(entry + 0x08U, 32U)) {
        std::memcpy(rawName, reinterpret_cast<const void*>(entry + 0x08U), 32U);
    }
    const std::string trimmed = TrimStr(rawName);
    if (!trimmed.empty()) {
        return trimmed;
    }
    return "Item Loadout " + std::to_string(storageIdx + 1U);
}

void CopyPouchWorkRange(std::uintptr_t dstBase, std::uintptr_t srcBase, std::uint32_t count) {
    if (!dstBase || !srcBase || dstBase == srcBase || count == 0U) return;
    const std::size_t bytes = static_cast<std::size_t>(count) * 0x10U;
    if (!Readable(dstBase, bytes) || !Readable(srcBase, bytes)) return;
    for (std::uint32_t i = 0U; i < count; ++i) {
        const std::uintptr_t src = srcBase + static_cast<std::uintptr_t>(i) * 0x10U;
        const std::uintptr_t dst = dstBase + static_cast<std::uintptr_t>(i) * 0x10U;
        *reinterpret_cast<std::uint32_t*>(dst + 0x08U) = FastRd32(src + 0x08U);
        *reinterpret_cast<std::uint32_t*>(dst + 0x0CU) = FastRd32(src + 0x0CU);
    }
}

void ClearPouchWorkRange(std::uintptr_t base, std::uint32_t count) {
    if (!base || count == 0U) return;
    const std::size_t bytes = static_cast<std::size_t>(count) * 0x10U;
    if (!Readable(base, bytes)) return;
    for (std::uint32_t i = 0U; i < count; ++i) {
        const std::uintptr_t p = base + static_cast<std::uintptr_t>(i) * 0x10U;
        *reinterpret_cast<std::uint32_t*>(p + 0x08U) = 0U;
        *reinterpret_cast<std::uint32_t*>(p + 0x0CU) = 0U;
    }
}

void ClearLayeredBackupSlots(std::uintptr_t save) {
    if (!save || !Readable(save + kSaveOffLayeredBak, 24U)) return;
    for (int i = 0; i < 6; ++i) {
        *reinterpret_cast<std::int32_t*>(save + kSaveOffLayeredBak + static_cast<std::uintptr_t>(i) * 4U) = -1;
    }
}

bool IsItemLoadoutStoragePopulated(std::uintptr_t save, std::uint32_t storageIdx) {
    if (!save || storageIdx >= kItemSetCount) return false;
    if (Readable(save + kSaveOffItemSetPopBits + (storageIdx >> 5) * 4U, 4)) {
        const std::uint32_t bits = Rd32(save + kSaveOffItemSetPopBits + (storageIdx >> 5) * 4U);
        if (((bits >> (storageIdx & 31U)) & 1U) == 0U) return false;
    }
    const std::uintptr_t entry = save + kSaveOffItemSets + static_cast<std::uintptr_t>(storageIdx) * kItemSetStride;
    return Readable(entry, kItemSetStride);
}

bool CopyPlayerItemLoadout(std::uintptr_t save, std::uint32_t oneBasedDisplaySlot, CAcEquip& out,
                           std::int32_t* outStorageIdx) {
    const std::int32_t storageIdx = ResolveItemLoadoutStorageIdx(save, oneBasedDisplaySlot);
    if (storageIdx < 0) return false;
    if (!IsItemLoadoutStoragePopulated(save, static_cast<std::uint32_t>(storageIdx))) return false;
    const std::uintptr_t entry = save + kSaveOffItemSets + static_cast<std::uintptr_t>(storageIdx) * kItemSetStride;
    CopyPouchWorksToAcEquip(entry + 0x28U, 24U, entry + 0x1A8U, 16U, out, true, true);
    if (outStorageIdx) *outStorageIdx = storageIdx;
    return true;
}

bool ReadSaveLayeredAndPigments(std::uintptr_t save, std::int32_t outLayered[6], PigmentData& outPigments) {
    if (!save || !Readable(save + kSaveOffLayeredIds, 24) || !Readable(save + kSaveOffArmorPigments, 0x40)) {
        return false;
    }
    for (int i = 0; i < 6; ++i) {
        outLayered[i] = static_cast<std::int32_t>(Rd32(save + kSaveOffLayeredIds + static_cast<std::uintptr_t>(i) * 4U));
    }
    outPigments.armorEnable    = Rd32(save + kSaveOffArmorPigments + 0x00U);
    outPigments.armorRainbow   = Rd32(save + kSaveOffArmorPigments + 0x04U);
    for (int i = 0; i < 6; ++i) outPigments.armorRgba[i] = Rd32(save + kSaveOffArmorPigments + 0x08U + i * 4);
    outPigments.layeredEnable  = Rd32(save + kSaveOffLayeredPigments + 0x00U);
    outPigments.layeredRainbow = Rd32(save + kSaveOffLayeredPigments + 0x04U);
    for (int i = 0; i < 6; ++i) outPigments.layeredRgba[i] = Rd32(save + kSaveOffLayeredPigments + 0x08U + i * 4);
    return true;
}

void WriteSaveLayeredIds(std::uintptr_t save, const std::int32_t layered[6]) {
    if (!save || !Readable(save + kSaveOffLayeredIds, 24)) return;
    for (int i = 0; i < 6; ++i) {
        *reinterpret_cast<std::int32_t*>(save + kSaveOffLayeredIds + static_cast<std::uintptr_t>(i) * 4U) = layered[i];
    }
}

void WriteSavePigments(std::uintptr_t save, const PigmentData& p) {
    if (!save || !Readable(save + kSaveOffArmorPigments, 0x40)) return;
    *reinterpret_cast<std::uint32_t*>(save + kSaveOffArmorPigments + 0x00U) = p.armorEnable;
    *reinterpret_cast<std::uint32_t*>(save + kSaveOffArmorPigments + 0x04U) = p.armorRainbow;
    for (int i = 0; i < 6; ++i) {
        *reinterpret_cast<std::uint32_t*>(save + kSaveOffArmorPigments + 0x08U + i * 4) = p.armorRgba[i];
    }
    *reinterpret_cast<std::uint32_t*>(save + kSaveOffLayeredPigments + 0x00U) = p.layeredEnable;
    *reinterpret_cast<std::uint32_t*>(save + kSaveOffLayeredPigments + 0x04U) = p.layeredRainbow;
    for (int i = 0; i < 6; ++i) {
        *reinterpret_cast<std::uint32_t*>(save + kSaveOffLayeredPigments + 0x08U + i * 4) = p.layeredRgba[i];
    }
}

std::uint32_t ResolveLayeredModelId(std::uintptr_t exeBase, std::int32_t layeredId, std::uint32_t slot) {
    if (layeredId < 0 || slot >= 6U) return 0xFFFFFFFFu;
    const auto getLayered = reinterpret_cast<std::uintptr_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnGetLayeredSet);
    const std::uintptr_t res = getLayered(layeredId);
    if (!res || !Readable(res + 0x18U + static_cast<std::uintptr_t>(slot) * 8U, 8)) return 0xFFFFFFFFu;
    const std::uintptr_t armPtr = RdPtr(res + 0x18U + static_cast<std::uintptr_t>(slot) * 8U);
    if (!armPtr || !Readable(armPtr + 0x1EU, 2)) return 0xFFFFFFFFu;
    std::uint16_t modelId = 0U;
    std::memcpy(&modelId, reinterpret_cast<const void*>(armPtr + 0x1EU), sizeof(modelId));
    return static_cast<std::uint32_t>(modelId);
}

void ExtractWeaponExtrasFromWork(std::uintptr_t wpWork, CustomSetMeta& meta,
                                 bool usePendantOverride, std::int32_t pendantOverride) {
    if (!wpWork || !Readable(wpWork, kEquipWorkStride)) return;
    const std::int16_t layBase = static_cast<std::int16_t>(FastRd16(wpWork + kEquipOffLayeredBase));
    const std::int16_t layParts = static_cast<std::int16_t>(FastRd16(wpWork + kEquipOffLayeredParts));
    if (layBase >= 0 || layParts >= 0) {
        meta.hasWeaponLayered = true;
        meta.weaponLayeredBase = layBase;
        meta.weaponLayeredParts = layParts;
    }
    const std::int32_t pend = usePendantOverride ? pendantOverride
                                                 : static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffPendant));
    if (pend >= 0) {
        meta.hasPendant = true;
        meta.pendantId = pend;
    }
    bool anyCustom = false;
    for (int i = 0; i < 12; ++i) {
        const std::uint8_t b = FastRd8(wpWork + kEquipOffCustomParts + static_cast<std::uintptr_t>(i));
        meta.customParts[i] = b;
        if (b != 0xFFu) anyCustom = true;
    }
    meta.hasCustomParts = anyCustom;

    bool anySafi = false;
    for (int i = 0; i < 6; ++i) {
        const std::uint16_t v = FastRd16(wpWork + kEquipOffSafiAwaken + static_cast<std::uintptr_t>(i) * 2U);
        meta.safiAwaken[i] = v;
        if (v != 0U) anySafi = true;
    }
    meta.hasSafiAwaken = anySafi;
}

void ApplyWeaponWorkToAcEquip(std::uintptr_t exeBase, std::uintptr_t save, std::uintptr_t wpWork,
                              const std::int32_t* decoOverride, const std::uint32_t* modOverride,
                              CAcEquip& out) {
    const std::uint32_t wpType = FastRd32(wpWork + kEquipOffKind);
    const std::uint32_t wpId = FastRd32(wpWork + kEquipOffId);
    out.mWpType = (wpType < 14U) ? wpType : 0U;
    out.mWpId = ResolveWeaponRowIndex(exeBase, out.mWpType, wpId);

    for (int d = 0; d < 3; ++d) {
        const std::int32_t jid = decoOverride ? decoOverride[d]
                                              : static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffDecos + d * 4));
        out.mWeaponDecos[d] = ConvertJewelToItemId(exeBase, jid);
    }

    if (out.mWpType == 12U || out.mWpType == 13U) {
        for (int m = 0; m < 5; ++m) {
            out.mBowgunMods[m] = modOverride ? modOverride[m] : FastRd32(wpWork + kEquipOffBowgunMods + m * 4);
        }
    } else {
        for (int m = 0; m < 5; ++m) out.mBowgunMods[m] = 0xFFFFFFFFu;
    }

    if (out.mWpType == 10U) {
        const std::uint32_t kinBoxIdx = modOverride ? modOverride[0] : FastRd32(wpWork + kEquipOffBowgunMods);
        if (kinBoxIdx < kEquipBoxCount) {
            const std::uintptr_t kinWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(kinBoxIdx) * kEquipWorkStride;
            if (Readable(kinWork, kEquipWorkStride) && static_cast<std::int32_t>(FastRd32(kinWork + kEquipOffEquipType)) == 4) {
                out.mKinsectId = ResolveKinsectRowIndex(exeBase, FastRd32(kinWork + kEquipOffId));
                out.mKinsectLvl = FastRd32(kinWork + kEquipOffBowgunMods);
            }
        }
    }

    for (int s = 0; s < 3; ++s) {
        out.mSpecialUpgrades[s] = FastRd32(wpWork + 0x50U + s * 4);
    }
    out.mAugExtraSlots = FastRd8(wpWork + 0x68U);
    out.mAttackAug     = FastRd8(wpWork + 0x69U);
    out.mAffinityAug   = FastRd8(wpWork + 0x6AU);
    out.mDefenseAug    = FastRd8(wpWork + 0x6BU);
    out.mDecoSlotAug   = FastRd8(wpWork + 0x6CU);
    out.mHealthAug     = FastRd8(wpWork + 0x6DU);
    out.mElementAug    = FastRd8(wpWork + 0x6EU);
}

void ApplyArmorOrCharmWorkToAcEquip(std::uintptr_t exeBase, std::uintptr_t armWork, std::uint32_t expectedSlot,
                                    const std::int32_t* decoOverride, CAcEquip& out) {
    const std::int32_t equipType = static_cast<std::int32_t>(FastRd32(armWork + kEquipOffEquipType));
    std::uint32_t slot = expectedSlot;
    if (expectedSlot < 5U) {
        if (equipType != 0) return;
        const std::uint32_t kind = FastRd32(armWork + kEquipOffKind);
        if (kind >= 5U) return;
        slot = kind;
    } else if (expectedSlot == 5U) {
        if (equipType != 2 && equipType != 0) return;
        slot = 5U;
    } else {
        return;
    }

    const std::int32_t rowIdx = ResolveArmorRowIndex(exeBase, slot, FastRd32(armWork + kEquipOffId));
    if (rowIdx < 0) return;
    if (slot < 5U) {
        out.mArmors[slot] = rowIdx;
        out.mArmorLevels[slot] = FastRd32(armWork + kEquipOffLevel);
    } else {
        out.mCharm = rowIdx;
    }
    const std::int32_t j0 = decoOverride ? decoOverride[0] : static_cast<std::int32_t>(FastRd32(armWork + 0x30U));
    const std::int32_t j1 = decoOverride ? decoOverride[1] : static_cast<std::int32_t>(FastRd32(armWork + 0x34U));
    const std::int32_t j2 = decoOverride ? decoOverride[2] : static_cast<std::int32_t>(FastRd32(armWork + 0x38U));
    out.mArmorDecoSlot1[slot] = ConvertJewelToItemId(exeBase, j0);
    out.mArmorDecoSlot2[slot] = ConvertJewelToItemId(exeBase, j1);
    out.mArmorDecoSlot3[slot] = ConvertJewelToItemId(exeBase, j2);
}

void ApplyMantleToAcEquip(std::uintptr_t exeBase, std::uintptr_t save, int mantleSlot,
                          std::int32_t toolId, const std::int32_t* decoOverride, CAcEquip& out) {
    if (mantleSlot < 0 || mantleSlot > 1 || toolId < 0 || static_cast<std::uint32_t>(toolId) >= kMantleWorkCount) return;
    out.mMantles[mantleSlot] = static_cast<std::uint32_t>(toolId);
    const auto isUpgraded = reinterpret_cast<bool(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnIsMantleUpgraded);
    const std::uint8_t upg = isUpgraded(static_cast<std::uint32_t>(toolId)) ? 1u : 0u;
    if (mantleSlot == 0) out.mMantle1Upgraded = upg;
    else out.mMantle2Upgraded = upg;

    const std::uintptr_t mWork = save + kSaveOffMantleWorks + static_cast<std::uintptr_t>(toolId) * kEquipWorkStride;
    if (decoOverride) {
        out.mMantleDecoSlot1[mantleSlot] = ConvertJewelToItemId(exeBase, decoOverride[0]);
        out.mMantleDecoSlot2[mantleSlot] = ConvertJewelToItemId(exeBase, decoOverride[1]);
        out.mMantleDecoSlot3[mantleSlot] = ConvertJewelToItemId(exeBase, decoOverride[2]);
    } else if (Readable(mWork, kEquipWorkStride)) {
        out.mMantleDecoSlot1[mantleSlot] = ConvertJewelToItemId(exeBase, static_cast<std::int32_t>(FastRd32(mWork + 0x30U)));
        out.mMantleDecoSlot2[mantleSlot] = ConvertJewelToItemId(exeBase, static_cast<std::int32_t>(FastRd32(mWork + 0x34U)));
        out.mMantleDecoSlot3[mantleSlot] = ConvertJewelToItemId(exeBase, static_cast<std::int32_t>(FastRd32(mWork + 0x38U)));
    }
}

bool ExtractPlayerCurrentEquip(std::uintptr_t exeBase, std::uintptr_t save, CAcEquip& out, CustomSetMeta* outMeta) {
    if (!save || !Readable(save + kSaveOffCurEquipSlots, 0x24)) return false;
    out = MakeEmptyAcEquip();

    const std::uint32_t wpBoxIdx = FastRd32(save + kSaveOffCurEquipSlots);
    if (wpBoxIdx >= kEquipBoxCount) return false;
    const std::uintptr_t wpWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(wpBoxIdx) * kEquipWorkStride;
    if (!Readable(wpWork, kEquipWorkStride) || static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffEquipType)) != 1) {
        return false;
    }
    ApplyWeaponWorkToAcEquip(exeBase, save, wpWork, nullptr, nullptr, out);

    for (std::uint32_t i = 0U; i < 6U; ++i) {
        const std::uint32_t boxIdx = FastRd32(save + kSaveOffCurEquipSlots + (i + 1U) * 4U);
        if (boxIdx >= kEquipBoxCount) continue;
        const std::uintptr_t armWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(boxIdx) * kEquipWorkStride;
        if (!Readable(armWork, kEquipWorkStride)) continue;
        ApplyArmorOrCharmWorkToAcEquip(exeBase, armWork, i, nullptr, out);
    }

    for (int m = 0; m < 2; ++m) {
        const std::int32_t toolId = static_cast<std::int32_t>(FastRd32(save + kSaveOffCurMantles + m * 4));
        ApplyMantleToAcEquip(exeBase, save, m, toolId, nullptr, out);
    }

    CopyPouchWorksToAcEquip(save + kSaveOffItemPouch, 24U, save + kSaveOffAmmoPouch, 24U, out, true, true);
    if (outMeta) {
        ExtractWeaponExtrasFromWork(wpWork, *outMeta, false, -1);
        if (ReadSaveLayeredAndPigments(save, outMeta->layered, outMeta->pigments)) {
            outMeta->hasLayered = true;
            outMeta->hasPigments = true;
        }
        outMeta->keepItemBar = true;
        outMeta->keepRadial = true;
    }
    return true;
}

bool ExtractPlayerLoadoutEquip(std::uintptr_t exeBase, std::uintptr_t save, std::uint32_t oneBasedSlot,
                               CAcEquip& out, std::string* outName, CustomSetMeta* outMeta) {
    if (!save || oneBasedSlot == 0U || oneBasedSlot > kEquipLoadoutCount) return false;
    const std::uintptr_t entry = save + kSaveOffEquipLoadouts +
        static_cast<std::uintptr_t>(oneBasedSlot - 1U) * kEquipLoadoutStride;
    if (!Readable(entry, kEquipLoadoutStride)) return false;

    const std::uint32_t wpBoxIdx = FastRd32(entry + 0x10CU);
    if (wpBoxIdx >= kEquipBoxCount) return false;
    const std::uintptr_t wpWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(wpBoxIdx) * kEquipWorkStride;
    if (!Readable(wpWork, kEquipWorkStride) || static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffEquipType)) != 1) {
        return false;
    }

    out = MakeEmptyAcEquip();
    if (outName) {
        char nameBuf[256] = {};
        std::memcpy(nameBuf, reinterpret_cast<const void*>(entry + 0x0CU), 255U);
        *outName = TrimStr(nameBuf);
    }

    const std::int32_t wpDecos[3] = {
        static_cast<std::int32_t>(FastRd32(entry + 0x130U)),
        static_cast<std::int32_t>(FastRd32(entry + 0x134U)),
        static_cast<std::int32_t>(FastRd32(entry + 0x138U)),
    };
    const std::uint32_t wpMods[5] = {
        FastRd32(entry + 0x19CU), FastRd32(entry + 0x1A0U), FastRd32(entry + 0x1A4U),
        FastRd32(entry + 0x1A8U), FastRd32(entry + 0x1ACU),
    };
    ApplyWeaponWorkToAcEquip(exeBase, save, wpWork, wpDecos, wpMods, out);

    for (std::uint32_t slot = 1U; slot <= 6U; ++slot) {
        const std::uint32_t boxIdx = FastRd32(entry + 0x10CU + slot * 4U);
        if (boxIdx >= kEquipBoxCount) continue;
        const std::uintptr_t armWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(boxIdx) * kEquipWorkStride;
        if (!Readable(armWork, kEquipWorkStride)) continue;
        const std::int32_t decos[3] = {
            static_cast<std::int32_t>(FastRd32(entry + 0x130U + slot * 12U + 0U)),
            static_cast<std::int32_t>(FastRd32(entry + 0x130U + slot * 12U + 4U)),
            static_cast<std::int32_t>(FastRd32(entry + 0x130U + slot * 12U + 8U)),
        };
        ApplyArmorOrCharmWorkToAcEquip(exeBase, armWork, slot - 1U, decos, out);
    }

    for (int m = 0; m < 2; ++m) {
        const std::int32_t toolId = static_cast<std::int32_t>(FastRd32(entry + 0x128U + m * 4));
        const std::uint32_t slot = static_cast<std::uint32_t>(7 + m);
        const std::int32_t decos[3] = {
            static_cast<std::int32_t>(FastRd32(entry + 0x130U + slot * 12U + 0U)),
            static_cast<std::int32_t>(FastRd32(entry + 0x130U + slot * 12U + 4U)),
            static_cast<std::int32_t>(FastRd32(entry + 0x130U + slot * 12U + 8U)),
        };
        ApplyMantleToAcEquip(exeBase, save, m, toolId, decos, out);
    }

    CopyPouchWorksToAcEquip(save + kSaveOffItemPouch, 24U, save + kSaveOffAmmoPouch, 24U, out, true, true);
    if (outMeta) {
        const std::int32_t loadoutPendant = static_cast<std::int32_t>(FastRd32(entry + 0x2A8U));
        ExtractWeaponExtrasFromWork(wpWork, *outMeta, true, loadoutPendant);
        outMeta->hasLayered = true;
        outMeta->hasPigments = true;
        for (int i = 0; i < 6; ++i) {
            outMeta->layered[i] = static_cast<std::int32_t>(FastRd32(entry + 0x270U + static_cast<std::uintptr_t>(i) * 4U));
        }
        outMeta->pigments.armorEnable    = FastRd32(entry + 0x250U);
        outMeta->pigments.armorRainbow   = FastRd32(entry + 0x254U);
        for (int i = 0; i < 6; ++i) outMeta->pigments.armorRgba[i] = FastRd32(entry + 0x258U + i * 4);
        outMeta->pigments.layeredEnable  = FastRd32(entry + 0x288U);
        outMeta->pigments.layeredRainbow = FastRd32(entry + 0x28CU);
        for (int i = 0; i < 6; ++i) outMeta->pigments.layeredRgba[i] = FastRd32(entry + 0x290U + i * 4);
        outMeta->keepItemBar = true;
        outMeta->keepRadial = true;
    }
    return true;
}

void WriteWeaponExtrasToCreateInfo(std::uintptr_t exeBase, std::uintptr_t createInfo,
                                   const CustomSetMeta& meta, std::uintptr_t wpWorkForSafi) {
    if (!createInfo || !Readable(createInfo + kCreateInfoOffWpBlock, kCreateInfoWpBlockSize)) return;
    if (meta.hasPendant) {
        *reinterpret_cast<std::int32_t*>(createInfo + kCreateInfoOffPendant) = meta.pendantId;
    }
    if (meta.hasWeaponLayered) {
        *reinterpret_cast<std::int32_t*>(createInfo + kCreateInfoOffWpLayBase) =
            static_cast<std::int32_t>(meta.weaponLayeredBase);
        *reinterpret_cast<std::int32_t*>(createInfo + kCreateInfoOffWpLayParts) =
            static_cast<std::int32_t>(meta.weaponLayeredParts);
    }
    if (meta.hasCustomParts) {
        std::memcpy(reinterpret_cast<void*>(createInfo + kCreateInfoOffCustomPts),
                    meta.customParts, sizeof(meta.customParts));
    }
    if (meta.hasSafiAwaken) {
        std::memcpy(reinterpret_cast<void*>(createInfo + kCreateInfoOffSafiAwaken),
                    meta.safiAwaken, sizeof(meta.safiAwaken));
        if (wpWorkForSafi && Readable(wpWorkForSafi, kEquipWorkStride)) {
            const auto getSafiSkill = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t)>(
                exeBase + kRvaFnGetSafiSetSkill);
            *reinterpret_cast<std::uint32_t*>(createInfo + kCreateInfoOffSafiSkill) = getSafiSkill(wpWorkForSafi);
        }
    }
}

void ReadQuestRadialFromSave(std::uintptr_t exeBase, std::uintptr_t save, char outNames[4][32],
                             RadialSlotPayload outSlots[4][8], std::uint32_t& outPadWheel,
                             std::uint32_t& outPcWheel) {
    std::memset(outNames, 0, 4U * 32U);
    std::memset(outSlots, 0, sizeof(RadialSlotPayload) * 4U * 8U);
    outPadWheel = 0U;
    outPcWheel = 0U;
    if (!save || !Readable(save + kSaveOffRadialNames, 0x80) || !Readable(save + kSaveOffRadialSlots, 0x300)) {
        return;
    }
    std::memcpy(outNames, reinterpret_cast<const void*>(save + kSaveOffRadialNames), 4U * 32U);
    for (std::uint32_t w = 0U; w < 4U; ++w) {
        for (std::uint32_t s = 0U; s < 8U; ++s) {
            const std::uintptr_t p = save + kSaveOffRadialSlots + static_cast<std::uintptr_t>(w * 8U + s) * 0x18U;
            outSlots[w][s].type  = Rd32(p + 0x08U);
            outSlots[w][s].id    = Rd32(p + 0x0CU);
            outSlots[w][s].b0    = Rd8(p + 0x10U);
            outSlots[w][s].b1    = Rd8(p + 0x11U);
            outSlots[w][s].param = Rd32(p + 0x14U);
        }
    }
    if (Readable(save + kSaveOffRadialWheelPad, 4)) outPadWheel = Rd32(save + kSaveOffRadialWheelPad);
    const std::uintptr_t userMgr = RdPtr(exeBase + kRvaPUserData);
    if (userMgr && Readable(userMgr + kUserOffRadialWheelPc, 4)) outPcWheel = Rd32(userMgr + kUserOffRadialWheelPc);
}

void WriteQuestRadialToSave(std::uintptr_t exeBase, std::uintptr_t save, const char inNames[4][32],
                            const RadialSlotPayload inSlots[4][8], std::uint32_t padWheel,
                            std::uint32_t pcWheel) {
    if (!save || !Readable(save + kSaveOffRadialNames, 0x80) || !Readable(save + kSaveOffRadialSlots, 0x300)) {
        return;
    }
    for (std::uint32_t w = 0U; w < 4U; ++w) {
        char* dst = reinterpret_cast<char*>(save + kSaveOffRadialNames + static_cast<std::uintptr_t>(w) * 32U);
        std::memcpy(dst, inNames[w], 31U);
        dst[31] = '\0';
        for (std::uint32_t s = 0U; s < 8U; ++s) {
            const std::uintptr_t p = save + kSaveOffRadialSlots + static_cast<std::uintptr_t>(w * 8U + s) * 0x18U;
            *reinterpret_cast<std::uint32_t*>(p + 0x08U) = inSlots[w][s].type;
            *reinterpret_cast<std::uint32_t*>(p + 0x0CU) = inSlots[w][s].id;
            *reinterpret_cast<std::uint8_t*>(p + 0x10U)  = inSlots[w][s].b0;
            *reinterpret_cast<std::uint8_t*>(p + 0x11U)  = inSlots[w][s].b1;
            *reinterpret_cast<std::uint32_t*>(p + 0x14U) = inSlots[w][s].param;
        }
    }
    if (padWheel < 4U && Readable(save + kSaveOffRadialWheelPad, 4)) {
        *reinterpret_cast<std::uint32_t*>(save + kSaveOffRadialWheelPad) = padWheel;
    }
    const std::uintptr_t userMgr = RdPtr(exeBase + kRvaPUserData);
    if (pcWheel < 4U && userMgr && Readable(userMgr + kUserOffRadialWheelPc, 4)) {
        *reinterpret_cast<std::uint32_t*>(userMgr + kUserOffRadialWheelPc) = pcWheel;
    }
}

void CaptureSnapshot(std::uintptr_t exeBase, std::uintptr_t save, PreArenaSnapshot& snap) {
    snap = PreArenaSnapshot{};
    if (!save || !Readable(save + kSaveOffItemBarOrder, 0xA0) ||
        !Readable(save + kSaveOffAmmoBarOrder, 0xA0) ||
        !Readable(save + kSaveOffItemBarPrev, 0x3200)) {
        return;
    }
    std::memcpy(snap.itemBarRaw, reinterpret_cast<const void*>(save + kSaveOffItemBarOrder), sizeof(snap.itemBarRaw));
    std::memcpy(snap.ammoBarRaw, reinterpret_cast<const void*>(save + kSaveOffAmmoBarOrder), sizeof(snap.ammoBarRaw));
    std::memcpy(snap.itemPrevRaw, reinterpret_cast<const void*>(save + kSaveOffItemBarPrev), sizeof(snap.itemPrevRaw));

    const auto mantleToItem = reinterpret_cast<std::uint32_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnMantleToolToItemId);
    const auto itemToToken  = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t, std::uint32_t)>(
        exeBase + kRvaFnItemIdToBarToken);
    const std::int32_t m0Tool = static_cast<std::int32_t>(Rd32(save + kSaveOffCurMantles + 0U));
    const std::int32_t m1Tool = static_cast<std::int32_t>(Rd32(save + kSaveOffCurMantles + 4U));
    const std::uint32_t m0Item = (m0Tool >= 0) ? mantleToItem(m0Tool) : 0U;
    const std::uint32_t m1Item = (m1Tool >= 0) ? mantleToItem(m1Tool) : 0U;
    for (int i = 0; i < 40; ++i) {
        const std::uint32_t id = snap.itemBarRaw[i];
        if (id == 0U) {
            snap.itemBarTokens[i] = 0U;
        } else if (m0Item != 0U && id == m0Item) {
            snap.itemBarTokens[i] = 0x357u;
        } else if (m1Item != 0U && id == m1Item) {
            snap.itemBarTokens[i] = 0x358u;
        } else {
            const std::uint32_t tok = itemToToken(save, id);
            snap.itemBarTokens[i] = (tok != 0U) ? tok : id;
        }
    }

    ReadSaveLayeredAndPigments(save, snap.layeredIds, snap.pigments);
    ReadQuestRadialFromSave(exeBase, save, snap.radialNames, snap.radialSlots, snap.radialWheelPad, snap.radialWheelPc);
    snap.valid = true;
}

void BackupItemBarForArenaExit(std::uintptr_t save, const PreArenaSnapshot& snap) {
    if (!save || !Readable(save + kSaveOffHasBarBackup, 1)) return;
    if (Rd8(save + kSaveOffHasBarBackup) != 0U) return;
    if (!Readable(save + kSaveOffItemBarBak, 0xA0) ||
        !Readable(save + kSaveOffAmmoBarBak, 0xA0) ||
        !Readable(save + kSaveOffItemPrevBak, 0x3200)) {
        return;
    }
    if (snap.valid) {
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffItemBarBak), snap.itemBarRaw, sizeof(snap.itemBarRaw));
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffAmmoBarBak), snap.ammoBarRaw, sizeof(snap.ammoBarRaw));
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffItemPrevBak), snap.itemPrevRaw, sizeof(snap.itemPrevRaw));
    } else if (Readable(save + kSaveOffItemBarOrder, 0xA0) &&
               Readable(save + kSaveOffAmmoBarOrder, 0xA0) &&
               Readable(save + kSaveOffItemBarPrev, 0x3200)) {
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffItemBarBak), reinterpret_cast<const void*>(save + kSaveOffItemBarOrder), 0xA0);
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffAmmoBarBak), reinterpret_cast<const void*>(save + kSaveOffAmmoBarOrder), 0xA0);
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffItemPrevBak), reinterpret_cast<const void*>(save + kSaveOffItemBarPrev), 0x3200);
    }
    *reinterpret_cast<std::uint8_t*>(save + kSaveOffHasBarBackup) = 1U;
}

void RebuildItemBarPrevLinks(std::uintptr_t exeBase, std::uintptr_t save) {
    if (!save || !Readable(save + kSaveOffItemBarOrder, 0xA0) || !Readable(save + kSaveOffItemBarPrev, 0x3200)) return;
    const auto itemToToken = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t, std::uint32_t)>(
        exeBase + kRvaFnItemIdToBarToken);
    auto* bar = reinterpret_cast<std::uint32_t*>(save + kSaveOffItemBarOrder);
    auto* prev = reinterpret_cast<std::uint32_t*>(save + kSaveOffItemBarPrev);
    for (std::uint32_t i = 0U; i < 40U; ++i) {
        if (bar[i] == 0U) continue;
        const std::uint32_t curTok = itemToToken(save, bar[i]);
        if (curTok >= 0xC80U) continue;
        prev[curTok] = (i == 0U) ? 0xAD7u : itemToToken(save, bar[i - 1U]);
    }
}

void AppendMissingPouchItemsToBar(std::uintptr_t exeBase, std::uintptr_t save) {
    if (!save) return;
    const auto appendBar    = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t)>(exeBase + kRvaFnAppendItemBar);
    const auto mantleToItem = reinterpret_cast<std::uint32_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnMantleToolToItemId);
    for (std::uint32_t i = 0U; i < 24U; ++i) {
        const std::uintptr_t w = save + kSaveOffItemPouch + static_cast<std::uintptr_t>(i) * 0x10U;
        if (!Readable(w + 0x08U, 8)) break;
        const std::uint32_t id = FastRd32(w + 0x08U);
        if (id != 0U) appendBar(save, id);
    }
    for (std::uint32_t i = 0U; i < 16U; ++i) {
        const std::uintptr_t w = save + kSaveOffAmmoPouch + static_cast<std::uintptr_t>(i) * 0x10U;
        if (!Readable(w + 0x08U, 8)) break;
        const std::uint32_t id = FastRd32(w + 0x08U);
        if (id != 0U) appendBar(save, id);
    }
    for (std::uint32_t i = 0U; i < 5U; ++i) {
        const std::uintptr_t w = save + kSaveOffSpecialPouch + static_cast<std::uintptr_t>(i) * 0x10U;
        if (!Readable(w + 0x08U, 8)) break;
        const std::uint32_t id = FastRd32(w + 0x08U);
        if (id != 0U) appendBar(save, id);
    }
    const bool arenaActive = Readable(save + kSaveOffIsArenaEquip, 1) && (FastRd8(save + kSaveOffIsArenaEquip) != 0U);
    const std::int32_t m0 = arenaActive
        ? static_cast<std::int32_t>(Rd32(save + kSaveOffArenaMantle1Id))
        : static_cast<std::int32_t>(Rd32(save + kSaveOffCurMantles + 0U));
    const std::int32_t m1 = arenaActive
        ? static_cast<std::int32_t>(Rd32(save + kSaveOffArenaMantle2Id))
        : static_cast<std::int32_t>(Rd32(save + kSaveOffCurMantles + 4U));
    if (m0 >= 0) {
        const std::uint32_t id = mantleToItem(m0);
        if (id != 0U) appendBar(save, id);
    }
    if (m1 >= 0) {
        const std::uint32_t id = mantleToItem(m1);
        if (id != 0U) appendBar(save, id);
    }
}

void ApplyItemBarFromStorageIdx(std::uintptr_t exeBase, std::uintptr_t save, std::uint32_t sIdx) {
    if (!save || sIdx >= kItemSetCount) return;
    if (!Readable(save + kSaveOffItemBarOrder, 0xA0) ||
        !Readable(save + kSaveOffAmmoBarOrder, 0xA0) ||
        !Readable(save + kSaveOffItemBarPrev, 0x3200)) {
        return;
    }
    if (sIdx < kItemSetUiCount) {
        const auto loadBar = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t)>(
            exeBase + kRvaFnLoadItemSetBar);
        loadBar(save, sIdx);
    } else {
        const auto tokToItem = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t, std::uint32_t)>(
            exeBase + kRvaFnBarTokenToItemId);
        const auto sanitizeBar = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnSanitizeItemBar);
        const std::uintptr_t entry = save + kSaveOffItemSets + static_cast<std::uintptr_t>(sIdx) * kItemSetStride;
        if (Readable(entry, kItemSetStride)) {
            std::memcpy(reinterpret_cast<void*>(save + kSaveOffItemBarOrder),
                        reinterpret_cast<const void*>(entry + 0x2A8U), 0xA0);
            std::memcpy(reinterpret_cast<void*>(save + kSaveOffAmmoBarOrder),
                        reinterpret_cast<const void*>(entry + 0x348U), 0xA0);
            auto* bar = reinterpret_cast<std::uint32_t*>(save + kSaveOffItemBarOrder);
            for (int i = 0; i < 40; ++i) {
                if (bar[i] != 0U) bar[i] = tokToItem(save, bar[i]);
            }
            sanitizeBar(save);
            RebuildItemBarPrevLinks(exeBase, save);
        }
    }
    AppendMissingPouchItemsToBar(exeBase, save);
}

void ApplyRadialFromStorageIdx(std::uintptr_t exeBase, std::uintptr_t save, std::uint32_t sIdx,
                               std::uint32_t padWheel, std::uint32_t pcWheel) {
    if (!save || sIdx >= kItemSetCount) return;
    if (sIdx < kItemSetUiCount) {
        const auto loadRadial = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t)>(
            exeBase + kRvaFnLoadItemSetRadial);
        loadRadial(save, sIdx);
    } else {
        const std::uintptr_t entry = save + kSaveOffItemSets + static_cast<std::uintptr_t>(sIdx) * kItemSetStride;
        if (Readable(entry, kItemSetStride)) {
            char names[4][32] = {};
            RadialSlotPayload slots[4][8] = {};
            std::memcpy(names, reinterpret_cast<const void*>(entry + 0x3E8U), 4U * 32U);
            for (std::uint32_t w = 0U; w < 4U; ++w) {
                for (std::uint32_t s = 0U; s < 8U; ++s) {
                    const std::uintptr_t p = entry + 0x468U + static_cast<std::uintptr_t>(w * 8U + s) * 0x18U;
                    slots[w][s].type  = FastRd32(p + 0x08U);
                    slots[w][s].id    = FastRd32(p + 0x0CU);
                    slots[w][s].b0    = FastRd8(p + 0x10U);
                    slots[w][s].b1    = FastRd8(p + 0x11U);
                    slots[w][s].param = FastRd32(p + 0x14U);
                }
            }
            WriteQuestRadialToSave(exeBase, save, names, slots, padWheel, pcWheel);
        }
    }
}

void RestoreCustomItemBarOrder(std::uintptr_t exeBase, std::uintptr_t save, const CustomSetMeta& meta,
                               const PreArenaSnapshot& snap) {
    if (!save || !meta.keepItemBar) return;
    if (!Readable(save + kSaveOffItemBarOrder, 0xA0) ||
        !Readable(save + kSaveOffAmmoBarOrder, 0xA0) ||
        !Readable(save + kSaveOffItemBarPrev, 0x3200)) {
        return;
    }
    const auto tokToItem   = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t, std::uint32_t)>(
        exeBase + kRvaFnBarTokenToItemId);
    const auto sanitizeBar = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnSanitizeItemBar);

    if (meta.itemBarLoadoutStorageIdx >= 0 &&
        static_cast<std::uint32_t>(meta.itemBarLoadoutStorageIdx) < kItemSetCount) {
        ApplyItemBarFromStorageIdx(exeBase, save, static_cast<std::uint32_t>(meta.itemBarLoadoutStorageIdx));
    } else if (snap.valid) {
        auto* bar = reinterpret_cast<std::uint32_t*>(save + kSaveOffItemBarOrder);
        for (int i = 0; i < 40; ++i) {
            const std::uint32_t tok = snap.itemBarTokens[i];
            bar[i] = (tok != 0U) ? tokToItem(save, tok) : 0U;
        }
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffAmmoBarOrder), snap.ammoBarRaw, 0xA0);
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffItemBarPrev), snap.itemPrevRaw, 0x3200);
        sanitizeBar(save);
        RebuildItemBarPrevLinks(exeBase, save);
        AppendMissingPouchItemsToBar(exeBase, save);
    }
}

void RestoreCustomRadialMenu(std::uintptr_t exeBase, std::uintptr_t save, const CustomSetMeta& meta,
                             const PreArenaSnapshot& snap) {
    if (!save || !meta.keepRadial) return;
    if (meta.radialLoadoutStorageIdx >= 0 &&
        static_cast<std::uint32_t>(meta.radialLoadoutStorageIdx) < kItemSetCount) {
        ApplyRadialFromStorageIdx(exeBase, save, static_cast<std::uint32_t>(meta.radialLoadoutStorageIdx),
                                  snap.radialWheelPad, snap.radialWheelPc);
    } else if (snap.valid) {
        WriteQuestRadialToSave(exeBase, save, snap.radialNames, snap.radialSlots,
                               snap.radialWheelPad, snap.radialWheelPc);
    }
}

bool TryGetPlMaster(std::uintptr_t mainPl, std::uintptr_t& outCtrl) {
    outCtrl = 0U;
    if (!mainPl || !Readable(mainPl + kPlayerOffHmCtrl, 8)) return false;
    const std::uintptr_t ctrl = RdPtr(mainPl + kPlayerOffHmCtrl);
    if (!ctrl || !Readable(ctrl + kPlMasterOffMantleCds, sizeof(float) * 20U)) return false;
    outCtrl = ctrl;
    return true;
}

void SnapshotMantleCooldowns(std::uintptr_t exeBase, std::uintptr_t mainPl, bool inQuest,
                             std::int32_t& outActiveMantle, float outCds[20], bool& outHasCds) {
    outActiveMantle = -1;
    outHasCds = false;
    std::memset(outCds, 0, sizeof(float) * 20U);
    if (!inQuest) return;
    std::uintptr_t ctrl = 0U;
    if (!TryGetPlMaster(mainPl, ctrl)) return;

    const auto getActive = reinterpret_cast<std::int32_t(__fastcall*)(std::uintptr_t)>(
        exeBase + kRvaFnPlMasterActiveMantle);
    outActiveMantle = getActive(ctrl);
    std::memcpy(outCds, reinterpret_cast<const void*>(ctrl + kPlMasterOffMantleCds), sizeof(float) * 20U);
    outHasCds = true;
}

void RestoreMantleCooldowns(std::uintptr_t mainPl, const float savedCds[20], bool hasCds) {
    if (!hasCds) return;
    std::uintptr_t ctrl = 0U;
    if (!TryGetPlMaster(mainPl, ctrl)) return;
    auto* dst = reinterpret_cast<float*>(ctrl + kPlMasterOffMantleCds);
    for (int i = 0; i < 20; ++i) {
        if (savedCds[i] > dst[i]) {
            dst[i] = savedCds[i];
        }
    }
}

void RemoveIncompatibleActiveMantle(std::uintptr_t exeBase, std::uintptr_t mainPl,
                                    std::int32_t prevActiveMantle,
                                    std::int32_t newM0, std::int32_t newM1) {
    if (prevActiveMantle < 0) return;
    if (prevActiveMantle == newM0 || prevActiveMantle == newM1) return;
    std::uintptr_t ctrl = 0U;
    if (!TryGetPlMaster(mainPl, ctrl)) return;
    const auto removeMantle = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::int32_t)>(
        exeBase + kRvaFnPlMasterRemoveMantle);
    removeMantle(ctrl, prevActiveMantle);
}

void WriteBit6Mask(std::uintptr_t addr, std::uint32_t srcMask) {
    std::uint32_t cur = *reinterpret_cast<std::uint32_t*>(addr);
    for (std::uint32_t i = 0U; i < 6U; ++i) {
        if ((srcMask & (1U << i)) != 0U) cur |= (1U << i);
        else cur &= ~(1U << i);
    }
    *reinterpret_cast<std::uint32_t*>(addr) = cur;
}

} // namespace

bool Readable(std::uintptr_t a, std::size_t n) {
    if (a < 0x10000U) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(a), &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) return false;
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return a + n <= end;
}

std::uintptr_t RdPtr(std::uintptr_t a) {
    std::uintptr_t v = 0U;
    if (Readable(a, sizeof(v))) std::memcpy(&v, reinterpret_cast<const void*>(a), sizeof(v));
    return v;
}

std::uint32_t Rd32(std::uintptr_t a) {
    std::uint32_t v = 0U;
    if (Readable(a, sizeof(v))) std::memcpy(&v, reinterpret_cast<const void*>(a), sizeof(v));
    return v;
}

std::uint16_t Rd16(std::uintptr_t a) {
    std::uint16_t v = 0U;
    if (Readable(a, sizeof(v))) std::memcpy(&v, reinterpret_cast<const void*>(a), sizeof(v));
    return v;
}

std::uint8_t Rd8(std::uintptr_t a) {
    std::uint8_t v = 0U;
    if (Readable(a, sizeof(v))) std::memcpy(&v, reinterpret_cast<const void*>(a), sizeof(v));
    return v;
}

const char* WeaponTypeName(std::uint32_t wpType) {
    static const char* kNames[14] = {
        "GS", "SnS", "DB", "LS", "Hammer", "HH", "Lance",
        "GL", "SA", "CB", "IG", "Bow", "HBG", "LBG"
    };
    return (wpType < 14U) ? kNames[wpType] : "Unk";
}

bool IsInQuestField(std::uintptr_t exeBase) {
    const std::uintptr_t areaMgr = RdPtr(exeBase + kRvaPMhArea);
    return areaMgr && Readable(areaMgr + 0xD2EFU, 1) && (FastRd8(areaMgr + 0xD2EFU) == 0U);
}

bool IsInActiveQuest(std::uintptr_t exeBase) {
    const std::uintptr_t questMgr = RdPtr(exeBase + kRvaPQuest);
    if (!questMgr) return false;
    const auto isInQuest = reinterpret_cast<std::uint8_t(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnIsInQuest);
    return isInQuest(questMgr) != 0U;
}

std::uintptr_t GetActiveSave(std::uintptr_t exeBase) {
    const std::uintptr_t userMgr = RdPtr(exeBase + kRvaPUserData);
    if (!userMgr) return 0U;
    const auto getSave = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t)>(
        exeBase + kRvaFnGetSelectedSave);
    return getSave(userMgr);
}

std::uintptr_t GetMainPlayer(std::uintptr_t exeBase) {
    const std::uintptr_t playerMgr = RdPtr(exeBase + kRvaPPlayer);
    if (!playerMgr) return 0U;
    const auto getMain = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t)>(
        exeBase + kRvaFnGetMainPlayer);
    return getMain(playerMgr);
}

int FindQuestEntryIndex(std::uintptr_t exeBase, std::uintptr_t questMgr, std::uint32_t questId) {
    if (!questMgr) return -1;
    const std::uintptr_t list = questMgr + 0xAEA0U;
    if (!Readable(list + 0x2008U, 8)) return -1;
    const std::uint64_t count = RdPtr(list + 0x2008U);
    if (count == 0U || count > 2048U) return -1;
    const auto getData = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t)>(
        exeBase + kRvaFnQuestDataGet);
    for (std::uint64_t i = 0U; i < count; ++i) {
        const std::uintptr_t rQuest = RdPtr(list + 8U + i * 8U);
        if (!rQuest) continue;
        const std::uintptr_t qd = getData(rQuest);
        if (qd && Readable(qd + 0x30U, 4) && Rd32(qd + 0x30U) == questId) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::uintptr_t GetQuestRAcEquip(std::uintptr_t exeBase, std::uintptr_t questMgr,
                                std::uint32_t questId, int* outIdx) {
    const int idx = FindQuestEntryIndex(exeBase, questMgr, questId);
    if (outIdx) *outIdx = idx;
    if (idx < 0) return 0U;
    return RdPtr(questMgr + 0xAEA0U + 0x4018U + static_cast<std::uintptr_t>(idx) * 8U);
}

std::uint32_t GetRAcEquipCount(std::uintptr_t rAcEquip) {
    if (!rAcEquip || !Readable(rAcEquip + 0xB8U, 4)) return 0U;
    return Rd32(rAcEquip + 0xB8U);
}

CAcEquip* GetRAcEquipAt(std::uintptr_t rAcEquip, std::uint32_t idx) {
    if (!rAcEquip || !Readable(rAcEquip + 0xB8U, 0x18)) return nullptr;
    const std::uint32_t len = Rd32(rAcEquip + 0xB8U);
    if (idx >= len) return nullptr;
    const std::uintptr_t arr = RdPtr(rAcEquip + 0xC8U);
    if (!arr || !Readable(arr + static_cast<std::uintptr_t>(idx) * 8U, 8)) return nullptr;
    const std::uintptr_t elem = RdPtr(arr + static_cast<std::uintptr_t>(idx) * 8U);
    if (!elem || !Readable(elem, sizeof(CAcEquip))) return nullptr;
    return reinterpret_cast<CAcEquip*>(elem);
}

std::uintptr_t CreateOwnedRAcEquip(std::uintptr_t exeBase) {
    const auto createRAc = reinterpret_cast<std::uintptr_t(__fastcall*)()>(exeBase + kRvaFnCreateRAcEquip);
    const auto addRef    = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnResourceAddRef);
    const std::uintptr_t rAc = createRAc();
    if (!rAc) return 0U;
    *reinterpret_cast<std::uint8_t*>(rAc + 0xC0U) = 1U;
    addRef(rAc);
    return rAc;
}

bool PopulateRAcEquip(std::uintptr_t exeBase, std::uintptr_t rAcEquip, const std::vector<ResolvedSet>& sets) {
    if (!rAcEquip || sets.empty()) return false;
    const std::uint32_t count = static_cast<std::uint32_t>(sets.size());

    const std::uintptr_t mtArr = rAcEquip + 0xB0U;
    const auto mtClear    = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(exeBase + kRvaFnMtArrayClear);
    const auto mtReserve  = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t)>(exeBase + kRvaFnMtArrayReserve);
    const auto allocEquip = reinterpret_cast<void*(__fastcall*)(std::size_t, std::size_t)>(exeBase + kRvaFnAllocAcEquip);
    const auto ctorEquip  = reinterpret_cast<void*(__fastcall*)(void*)>(exeBase + kRvaFnAcEquipCtor);

    mtClear(mtArr, 1);
    const std::uint32_t curCap = Rd32(rAcEquip + 0xBCU);
    if (curCap < count) {
        mtReserve(mtArr, count + 8U);
    }
    auto** arrPtr = reinterpret_cast<CAcEquip**>(RdPtr(rAcEquip + 0xC8U));
    if (!arrPtr) {
        Logf("[EQUIP] MtArray::Reserve failed on rAcEquip=%p", reinterpret_cast<void*>(rAcEquip));
        return false;
    }

    std::uint32_t written = 0U;
    for (std::uint32_t i = 0U; i < count; ++i) {
        void* mem = allocEquip(sizeof(CAcEquip), 0x10U);
        if (!mem) break;
        ctorEquip(mem);
        std::memcpy(reinterpret_cast<std::uint8_t*>(mem) + 8,
                    reinterpret_cast<const std::uint8_t*>(&sets[i].equip) + 8,
                    sizeof(CAcEquip) - 8U);
        reinterpret_cast<CAcEquip*>(mem)->mId = i;
        arrPtr[written++] = reinterpret_cast<CAcEquip*>(mem);
    }
    *reinterpret_cast<std::uint32_t*>(rAcEquip + 0xB8U) = written;
    return written > 0U;
}

std::uint32_t EnumerateSavedLoadouts(std::uintptr_t exeBase, ArenaUiLoadoutInfo* outBuf, std::uint32_t capacity) {
    const std::uintptr_t save = GetActiveSave(exeBase);
    if (!save) return 0U;

    const bool bulkLoadouts = Readable(save + kSaveOffEquipLoadouts,
                                       static_cast<std::size_t>(kEquipLoadoutCount) * kEquipLoadoutStride);
    const bool bulkBox = Readable(save + kSaveOffEquipBox,
                                  static_cast<std::size_t>(kEquipBoxCount) * kEquipWorkStride);

    std::uint32_t found = 0U;
    for (std::uint32_t slot = 1U; slot <= kEquipLoadoutCount; ++slot) {
        const std::uintptr_t entry = save + kSaveOffEquipLoadouts +
            static_cast<std::uintptr_t>(slot - 1U) * kEquipLoadoutStride;
        if (!bulkLoadouts && !Readable(entry, kEquipLoadoutStride)) continue;
        const std::uint32_t wpBoxIdx = FastRd32(entry + 0x10CU);
        if (wpBoxIdx >= kEquipBoxCount) continue;
        const std::uintptr_t wpWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(wpBoxIdx) * kEquipWorkStride;
        if (!bulkBox && !Readable(wpWork, kEquipWorkStride)) continue;
        if (static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffEquipType)) != 1) continue;

        if (outBuf && found < capacity) {
            ArenaUiLoadoutInfo& info = outBuf[found];
            std::memset(&info, 0, sizeof(info));
            info.structSize = sizeof(ArenaUiLoadoutInfo);
            info.loadoutSlot = slot;
            info.wpType = FastRd32(wpWork + kEquipOffKind);
            info.wpId = FastRd32(wpWork + kEquipOffId);
            char rawName[256] = {};
            std::memcpy(rawName, reinterpret_cast<const void*>(entry + 0x0CU), 255U);
            const std::string trimmed = TrimStr(rawName);
            if (trimmed.empty()) {
                const std::uint32_t origIdx = FastRd32(entry + 0x08U);
                std::snprintf(info.name, sizeof(info.name), "Equipment Loadout %u", origIdx + 1U);
            } else {
                std::snprintf(info.name, sizeof(info.name), "%s", trimmed.c_str());
            }
        }
        ++found;
    }
    return found;
}

std::uint32_t EnumerateSavedItemLoadouts(std::uintptr_t exeBase, ArenaUiItemLoadoutInfo* outBuf, std::uint32_t capacity) {
    const std::uintptr_t save = GetActiveSave(exeBase);
    if (!save) return 0U;
    if (!Readable(save + kSaveOffItemSetIndices, kItemSetUiCount) ||
        !Readable(save + kSaveOffItemSetPopBits, 16)) {
        return 0U;
    }

    std::uint32_t found = 0U;
    for (std::uint32_t slot = 1U; slot <= kItemSetUiCount; ++slot) {
        const std::int32_t storageIdx = ResolveItemLoadoutStorageIdx(save, slot);
        if (storageIdx < 0) continue;
        if (!IsItemLoadoutStoragePopulated(save, static_cast<std::uint32_t>(storageIdx))) continue;

        const std::uintptr_t entry = save + kSaveOffItemSets +
            static_cast<std::uintptr_t>(storageIdx) * kItemSetStride;
        std::uint32_t itemCnt = 0U;
        for (std::uint32_t i = 0U; i < 24U; ++i) {
            const std::uintptr_t w = entry + 0x28U + static_cast<std::uintptr_t>(i) * 0x10U;
            if (FastRd32(w + 0x08U) != 0U && FastRd32(w + 0x0CU) != 0U) {
                ++itemCnt;
            }
        }
        std::uint32_t ammoCnt = 0U;
        for (std::uint32_t i = 0U; i < 16U; ++i) {
            const std::uintptr_t w = entry + 0x1A8U + static_cast<std::uintptr_t>(i) * 0x10U;
            if (FastRd32(w + 0x08U) != 0U && FastRd32(w + 0x0CU) != 0U) {
                ++ammoCnt;
            }
        }

        if (outBuf && found < capacity) {
            ArenaUiItemLoadoutInfo& info = outBuf[found];
            std::memset(&info, 0, sizeof(info));
            info.structSize = sizeof(ArenaUiItemLoadoutInfo);
            info.itemLoadoutSlot = slot;
            info.itemCount = itemCnt;
            info.ammoCount = ammoCnt;

            const std::string itemName = ReadItemLoadoutDisplayName(save, static_cast<std::uint32_t>(storageIdx));
            std::snprintf(info.name, sizeof(info.name), "%s", itemName.c_str());
        }
        ++found;
    }
    return found;
}

std::int32_t QueryItemLoadoutStorageSlot(std::uintptr_t exeBase, std::uint32_t oneBasedDisplaySlot) {
    if (!exeBase || oneBasedDisplaySlot == 0U || oneBasedDisplaySlot > kItemSetUiCount) return 0;
    const std::uintptr_t save = GetActiveSave(exeBase);
    if (!save) return 0;
    const std::int32_t storageIdx = ResolveItemLoadoutStorageIdx(save, oneBasedDisplaySlot);
    if (storageIdx < 0 || !IsItemLoadoutStoragePopulated(save, static_cast<std::uint32_t>(storageIdx))) {
        return 0;
    }
    return storageIdx + 1;
}

bool BuildFromCustomEquip(std::uintptr_t exeBase, std::uintptr_t save, const ArenaUiCustomEquip& ce,
                          CAcEquip& out, CustomSetMeta& outMeta) {
    if (!save || ce.wpType >= 14U || ce.wpId < 0) {
        return false;
    }
    out = MakeEmptyAcEquip();
    outMeta = CustomSetMeta{};

    const bool useRows = (ce.flags & ARENA_UI_EQUIP_USE_ROW_INDICES) != 0U;
    const bool decosAreJewels = (ce.flags & ARENA_UI_EQUIP_DECO_ARE_JEWEL_IDS) != 0U;
    auto resolveDecoItem = [&](std::int32_t raw) -> std::uint32_t {
        if (raw <= 0) return 0U;
        return decosAreJewels ? ConvertJewelToItemId(exeBase, raw) : static_cast<std::uint32_t>(raw);
    };

    out.mWpType = ce.wpType;
    out.mWpId = useRows
        ? static_cast<std::uint32_t>(ce.wpId)
        : ResolveWeaponRowIndex(exeBase, ce.wpType, static_cast<std::uint32_t>(ce.wpId));

    for (int d = 0; d < 3; ++d) {
        out.mWeaponDecos[d] = resolveDecoItem(ce.weaponDecos[d]);
    }
    if (out.mWpType == 12U || out.mWpType == 13U) {
        for (int m = 0; m < 5; ++m) out.mBowgunMods[m] = ce.bowgunMods[m];
    }
    if (out.mWpType == 10U && ce.kinsectId >= 0) {
        out.mKinsectId = useRows
            ? static_cast<std::uint32_t>(ce.kinsectId)
            : ResolveKinsectRowIndex(exeBase, static_cast<std::uint32_t>(ce.kinsectId));
        out.mKinsectLvl = ce.kinsectLvl;
    }
    for (int s = 0; s < 3; ++s) out.mSpecialUpgrades[s] = ce.specialUpgrades[s];
    out.mAugExtraSlots = ce.augExtraSlots;
    out.mAttackAug     = ce.attackAug;
    out.mAffinityAug   = ce.affinityAug;
    out.mDefenseAug    = ce.defenseAug;
    out.mDecoSlotAug   = ce.decoSlotAug;
    out.mHealthAug     = ce.healthAug;
    out.mElementAug    = ce.elementAug;

    for (std::uint32_t slot = 0U; slot < 5U; ++slot) {
        if (ce.armorIds[slot] >= 0) {
            out.mArmors[slot] = useRows
                ? ce.armorIds[slot]
                : ResolveArmorRowIndex(exeBase, slot, static_cast<std::uint32_t>(ce.armorIds[slot]));
            out.mArmorLevels[slot] = ce.armorLevels[slot];
        }
        out.mArmorDecoSlot1[slot] = resolveDecoItem(ce.armorDecos[slot][0]);
        out.mArmorDecoSlot2[slot] = resolveDecoItem(ce.armorDecos[slot][1]);
        out.mArmorDecoSlot3[slot] = resolveDecoItem(ce.armorDecos[slot][2]);
    }

    if (ce.charmId >= 0) {
        out.mCharm = useRows
            ? ce.charmId
            : ResolveArmorRowIndex(exeBase, 5U, static_cast<std::uint32_t>(ce.charmId));
    }
    out.mArmorDecoSlot1[5] = resolveDecoItem(ce.armorDecos[5][0]);
    out.mArmorDecoSlot2[5] = resolveDecoItem(ce.armorDecos[5][1]);
    out.mArmorDecoSlot3[5] = resolveDecoItem(ce.armorDecos[5][2]);

    const auto isUpgraded = reinterpret_cast<bool(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnIsMantleUpgraded);
    for (int m = 0; m < 2; ++m) {
        if (ce.mantleIds[m] >= 0 && static_cast<std::uint32_t>(ce.mantleIds[m]) < kMantleWorkCount) {
            out.mMantles[m] = static_cast<std::uint32_t>(ce.mantleIds[m]);
            const std::uint8_t upg = (ce.mantleUpgraded[m] >= 0)
                ? (ce.mantleUpgraded[m] != 0 ? 1u : 0u)
                : (isUpgraded(out.mMantles[m]) ? 1u : 0u);
            if (m == 0) out.mMantle1Upgraded = upg;
            else out.mMantle2Upgraded = upg;
            out.mMantleDecoSlot1[m] = resolveDecoItem(ce.mantleDecos[m][0]);
            out.mMantleDecoSlot2[m] = resolveDecoItem(ce.mantleDecos[m][1]);
            out.mMantleDecoSlot3[m] = resolveDecoItem(ce.mantleDecos[m][2]);
        }
    }

    CopyPouchWorksToAcEquip(save + kSaveOffItemPouch, 24U, save + kSaveOffAmmoPouch, 24U, out, true, true);
    ApplyCustomEquipExtrasToMeta(ce, outMeta);
    outMeta.keepItemBar = true;
    outMeta.keepRadial = true;
    return true;
}

bool BuildResolvedSet(std::uintptr_t exeBase, std::uintptr_t save, const ArenaUiSetDesc& desc,
                      std::uint32_t index, ResolvedSet& outSet) {
    outSet = ResolvedSet{};
    outSet.kind = desc.kind;
    outSet.loadoutSlot = desc.loadoutSlot;
    outSet.itemLoadoutSlot = desc.itemLoadoutSlot;
    outSet.userTag = desc.userTag;
    outSet.equip = MakeEmptyAcEquip();

    std::string autoName;
    if (desc.kind == kArenaUiSetPlayerCurrent) {
        if (!ExtractPlayerCurrentEquip(exeBase, save, outSet.equip, &outSet.meta)) {
            return false;
        }
        autoName = "Current Gear";
    } else if (desc.kind == kArenaUiSetPlayerLoadout) {
        if (!ExtractPlayerLoadoutEquip(exeBase, save, desc.loadoutSlot, outSet.equip, &autoName, &outSet.meta)) {
            return false;
        }
        if (autoName.empty()) {
            const std::uintptr_t entry = save + kSaveOffEquipLoadouts +
                static_cast<std::uintptr_t>(desc.loadoutSlot - 1U) * kEquipLoadoutStride;
            const std::uint32_t origIdx = Readable(entry + 0x08U, 4U) ? FastRd32(entry + 0x08U) : (desc.loadoutSlot - 1U);
            autoName = "Equipment Loadout " + std::to_string(origIdx + 1U);
        }
    } else if (desc.kind == kArenaUiSetRawAcEquip) {
        if (!desc.rawAcEquipPtr) return false;
        std::memcpy(&outSet.equip, desc.rawAcEquipPtr, sizeof(CAcEquip));
        outSet.equip.vft = 0U;
        if (desc.structSize >= sizeof(ArenaUiSetDesc) && desc.customEquipPtr) {
            ApplyCustomEquipExtrasToMeta(*desc.customEquipPtr, outSet.meta);
        }
        autoName = "Custom Preset #" + std::to_string(index + 1U);
    } else if (desc.kind == kArenaUiSetCustomEquip) {
        if (desc.structSize < offsetof(ArenaUiSetDesc, customEquipPtr) + sizeof(const ArenaUiCustomEquip*) ||
            !desc.customEquipPtr ||
            desc.customEquipPtr->structSize < sizeof(ArenaUiCustomEquip)) {
            return false;
        }
        if (!BuildFromCustomEquip(exeBase, save, *desc.customEquipPtr, outSet.equip, outSet.meta)) {
            return false;
        }
        autoName = "Custom Build #" + std::to_string(index + 1U);
    } else {
        return false;
    }

    if (desc.itemLoadoutSlot > 0U) {
        std::int32_t storageIdx = -1;
        if (CopyPlayerItemLoadout(save, desc.itemLoadoutSlot, outSet.equip, &storageIdx)) {
            outSet.itemLoadoutStorageIdx = storageIdx;
            outSet.itemLoadoutName = ReadItemLoadoutDisplayName(save, static_cast<std::uint32_t>(storageIdx));
            outSet.meta.keepItemBar = true;
            outSet.meta.itemBarLoadoutStorageIdx = storageIdx;
            outSet.meta.keepRadial = true;
            outSet.meta.radialLoadoutStorageIdx = storageIdx;
        } else {
            outSet.itemLoadoutSlot = 0U;
        }
    }

    if (desc.structSize >= sizeof(ArenaUiSetDesc) &&
        desc.customItemsPtr &&
        desc.customItemsPtr->structSize >= sizeof(ArenaUiCustomItems) &&
        desc.customItemsPtr->flags != ARENA_UI_ITEMS_NONE) {
        outSet.customItems = *desc.customItemsPtr;
        outSet.customItems.itemCount = (std::min)(outSet.customItems.itemCount, ARENA_UI_MAX_POUCH_ITEMS);
        outSet.customItems.ammoCount = (std::min)(outSet.customItems.ammoCount, ARENA_UI_MAX_POUCH_AMMO);
        outSet.hasCustomItems = true;

        if ((outSet.customItems.flags & ARENA_UI_ITEMS_HAS_POUCH) != 0U) {
            std::memset(outSet.equip.mItemIds, 0, sizeof(outSet.equip.mItemIds));
            std::memset(outSet.equip.mItemCounts, 0, sizeof(outSet.equip.mItemCounts));
            std::uint32_t dstI = 0U;
            for (std::uint32_t i = 0U; i < outSet.customItems.itemCount && dstI < 24U; ++i) {
                const std::uint32_t id = outSet.customItems.items[i].itemId;
                const std::uint32_t cnt = outSet.customItems.items[i].count;
                if (id != 0U && cnt != 0U) {
                    outSet.equip.mItemIds[dstI] = id;
                    outSet.equip.mItemCounts[dstI] = cnt;
                    ++dstI;
                }
            }
            std::memset(outSet.equip.mAmmoIds, 0, sizeof(outSet.equip.mAmmoIds));
            std::memset(outSet.equip.mAmmoCounts, 0, sizeof(outSet.equip.mAmmoCounts));
            std::uint32_t dstA = 0U;
            for (std::uint32_t i = 0U; i < outSet.customItems.ammoCount && dstA < 16U; ++i) {
                const std::uint32_t id = outSet.customItems.ammo[i].itemId;
                const std::uint32_t cnt = outSet.customItems.ammo[i].count;
                if (id != 0U && cnt != 0U) {
                    outSet.equip.mAmmoIds[dstA] = id;
                    outSet.equip.mAmmoCounts[dstA] = cnt;
                    ++dstA;
                }
            }
        }
        if ((outSet.customItems.flags & (ARENA_UI_ITEMS_HAS_ITEM_BAR | ARENA_UI_ITEMS_HAS_AMMO_BAR)) != 0U) {
            outSet.meta.keepItemBar = true;
        }
        if ((outSet.customItems.flags & ARENA_UI_ITEMS_HAS_RADIAL) != 0U) {
            outSet.meta.keepRadial = true;
        }
    }

    outSet.equip.mId = index;
    if (desc.displayName[0] != '\0') {
        outSet.displayName = desc.displayName;
    } else {
        outSet.displayName = autoName;
    }
    outSet.valid = true;
    return true;
}

void WriteWeaponExtrasToWork(std::uintptr_t wpWork, const CustomSetMeta& meta) {
    if (!wpWork || !Readable(wpWork, kEquipWorkStride)) return;
    if (meta.hasPendant) {
        *reinterpret_cast<std::int32_t*>(wpWork + kEquipOffPendant) = meta.pendantId;
    }
    if (meta.hasCustomParts) {
        std::memcpy(reinterpret_cast<void*>(wpWork + kEquipOffCustomParts),
                    meta.customParts, sizeof(meta.customParts));
    }
    if (meta.hasWeaponLayered) {
        *reinterpret_cast<std::int16_t*>(wpWork + kEquipOffLayeredBase) = meta.weaponLayeredBase;
        *reinterpret_cast<std::int16_t*>(wpWork + kEquipOffLayeredParts) = meta.weaponLayeredParts;
    }
    if (meta.hasSafiAwaken) {
        std::memcpy(reinterpret_cast<void*>(wpWork + kEquipOffSafiAwaken),
                    meta.safiAwaken, sizeof(meta.safiAwaken));
    }
}

void SyncCreateInfoWeaponExtrasFromWork(std::uintptr_t exeBase, std::uintptr_t createInfo, std::uintptr_t wpWork) {
    if (!createInfo || !wpWork || !Readable(wpWork, kEquipWorkStride) ||
        !Readable(createInfo + kCreateInfoOffWpBlock, kCreateInfoWpBlockSize)) {
        return;
    }
    *reinterpret_cast<std::int32_t*>(createInfo + kCreateInfoOffPendant) =
        static_cast<std::int32_t>(Rd32(wpWork + kEquipOffPendant));
    *reinterpret_cast<std::int32_t*>(createInfo + kCreateInfoOffWpLayBase) =
        static_cast<std::int32_t>(static_cast<std::int16_t>(Rd16(wpWork + kEquipOffLayeredBase)));
    *reinterpret_cast<std::int32_t*>(createInfo + kCreateInfoOffWpLayParts) =
        static_cast<std::int32_t>(static_cast<std::int16_t>(Rd16(wpWork + kEquipOffLayeredParts)));
    std::memcpy(reinterpret_cast<void*>(createInfo + kCreateInfoOffCustomPts),
                reinterpret_cast<const void*>(wpWork + kEquipOffCustomParts), 12U);
    std::memcpy(reinterpret_cast<void*>(createInfo + kCreateInfoOffSafiAwaken),
                reinterpret_cast<const void*>(wpWork + kEquipOffSafiAwaken), 12U);
    const auto getSafiSkill = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t)>(
        exeBase + kRvaFnGetSafiSetSkill);
    *reinterpret_cast<std::uint32_t*>(createInfo + kCreateInfoOffSafiSkill) = getSafiSkill(wpWork);
}

void SyncCreateInfoLayeredAndPigments(std::uintptr_t exeBase, std::uintptr_t createInfo,
                                       std::uintptr_t save, const CustomSetMeta& meta) {
    if (!createInfo || !save || (!meta.hasLayered && !meta.hasPigments && !meta.HasWeaponExtras())) return;
    if (!Readable(createInfo + kCreateInfoOffLayered, 24) ||
        !Readable(createInfo + kCreateInfoOffWpBlock, kCreateInfoWpBlockSize)) {
        return;
    }

    if (meta.hasLayered || meta.hasPigments) {
        std::uint8_t savedWpBlock[kCreateInfoWpBlockSize] = {};
        std::memcpy(savedWpBlock, reinterpret_cast<const void*>(createInfo + kCreateInfoOffWpBlock),
                    sizeof(savedWpBlock));

        std::int32_t savedLayered[6] = {-1, -1, -1, -1, -1, -1};
        PigmentData savedPigments{};
        const bool hadSave = ReadSaveLayeredAndPigments(save, savedLayered, savedPigments);

        if (meta.hasLayered) {
            WriteSaveLayeredIds(save, meta.layered);
            for (std::uint32_t s = 0U; s < 6U; ++s) {
                *reinterpret_cast<std::uint32_t*>(createInfo + kCreateInfoOffLayered +
                                                  static_cast<std::uintptr_t>(s) * 4U) =
                    ResolveLayeredModelId(exeBase, meta.layered[s], s);
            }
        }
        if (meta.hasPigments) {
            WriteSavePigments(save, meta.pigments);
        }

        const auto fillExtras = reinterpret_cast<void(__fastcall*)(void*, std::uintptr_t)>(
            exeBase + kRvaFnFillCreateInfoExtras);
        fillExtras(reinterpret_cast<void*>(createInfo), save);

        if (hadSave) {
            WriteSaveLayeredIds(save, savedLayered);
            WriteSavePigments(save, savedPigments);
        }
        std::memcpy(reinterpret_cast<void*>(createInfo + kCreateInfoOffWpBlock),
                    savedWpBlock, sizeof(savedWpBlock));
    }

    if (meta.HasWeaponExtras()) {
        const std::uintptr_t wpWorkForSafi =
            (Rd8(save + kSaveOffIsArenaEquip) != 0U) ? (save + kSaveOffArenaWeapon) : 0U;
        WriteWeaponExtrasToCreateInfo(exeBase, createInfo, meta, wpWorkForSafi);
    }
}

void RebuildPlayerSkillsAndStatus(std::uintptr_t exeBase, std::uintptr_t mainPl) {
    if (!mainPl || !Readable(mainPl + kPlayerOffSkillCtrl, 8) || !Readable(mainPl + kPlayerOffStatusMgr, 8)) {
        return;
    }
    const std::uintptr_t skillCtrl = RdPtr(mainPl + kPlayerOffSkillCtrl);
    const std::uintptr_t statusMgr = RdPtr(mainPl + kPlayerOffStatusMgr);
    if (!skillCtrl || !statusMgr) return;

    const auto slotCtor      = reinterpret_cast<void*(__fastcall*)(void*)>(exeBase + kRvaFnSkillEquipSlotCtor);
    const auto buildSkillEq  = reinterpret_cast<void(__fastcall*)(const void*, void*)>(exeBase + kRvaFnUPlayerBuildSkillEq);
    const auto rebuildSkills = reinterpret_cast<void(__fastcall*)(std::uintptr_t, const void*)>(exeBase + kRvaFnPlSkillCtrlRebuild);
    const auto markDirty     = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnStatusMgrDirty);

    alignas(16) std::uint8_t equipBuf[kSkillEquipBufSize] = {};
    for (std::size_t i = 0U; i < kSkillSlotCount; ++i) {
        slotCtor(equipBuf + i * kSkillSlotSize);
    }
    buildSkillEq(reinterpret_cast<const void*>(mainPl), equipBuf);
    rebuildSkills(skillCtrl, equipBuf);
    markDirty(statusMgr);
}

bool CommitItemLoadout(std::uintptr_t exeBase, std::uintptr_t save, std::uint32_t oneBasedDisplaySlot) {
    if (!save || oneBasedDisplaySlot == 0U || oneBasedDisplaySlot > kItemSetUiCount) {
        return false;
    }
    const std::int32_t storageIdx = ResolveItemLoadoutStorageIdx(save, oneBasedDisplaySlot);
    if (storageIdx < 0 || !IsItemLoadoutStoragePopulated(save, static_cast<std::uint32_t>(storageIdx))) {
        Logf("[COMMIT] Item Loadout #%u is empty or invalid (storageIdx=%d)", oneBasedDisplaySlot, storageIdx);
        return false;
    }

    const auto itemWorkCtor = reinterpret_cast<void*(__fastcall*)(void*)>(exeBase + kRvaFnItemWorkCtor);
    const auto applyItemCat = reinterpret_cast<std::uint32_t(__fastcall*)(
        void*, std::int32_t, std::uint32_t, void*, std::uint32_t)>(exeBase + kRvaFnApplyItemLoadoutCat);

    alignas(16) std::uint8_t itemWorkBuf[24U * 0x10U] = {};
    alignas(16) std::uint8_t ammoWorkBuf[16U * 0x10U] = {};
    for (std::uint32_t i = 0U; i < 24U; ++i) {
        itemWorkCtor(itemWorkBuf + static_cast<std::uintptr_t>(i) * 0x10U);
    }
    for (std::uint32_t i = 0U; i < 16U; ++i) {
        itemWorkCtor(ammoWorkBuf + static_cast<std::uintptr_t>(i) * 0x10U);
    }

    static alignas(16) std::uint8_t s_dummyItemCtx[0x2900] = {};
    std::memset(s_dummyItemCtx + 0x28F0U, 0, 12U);
    applyItemCat(s_dummyItemCtx, storageIdx, 0U, itemWorkBuf, 24U);
    std::memset(s_dummyItemCtx + 0x28F0U, 0, 12U);
    applyItemCat(s_dummyItemCtx, storageIdx, 1U, ammoWorkBuf, 16U);

    const std::uint32_t sIdx = static_cast<std::uint32_t>(storageIdx);
    const std::uint32_t padWheel = Readable(save + kSaveOffRadialWheelPad, 4) ? FastRd32(save + kSaveOffRadialWheelPad) : 0U;
    const std::uintptr_t userMgr = RdPtr(exeBase + kRvaPUserData);
    const std::uint32_t pcWheel = (userMgr && Readable(userMgr + kUserOffRadialWheelPc, 4))
        ? FastRd32(userMgr + kUserOffRadialWheelPc) : 0U;

    ApplyItemBarFromStorageIdx(exeBase, save, sIdx);
    ApplyRadialFromStorageIdx(exeBase, save, sIdx, padWheel, pcWheel);

    Logf("[COMMIT] Applied Item Loadout #%u (storageIdx=%d)", oneBasedDisplaySlot, storageIdx);
    return true;
}

bool ApplyCustomItemsToSave(std::uintptr_t exeBase, std::uintptr_t save,
                            const ArenaUiCustomItems& ci, bool clearMaterialPouch) {
    if (!save || ci.flags == ARENA_UI_ITEMS_NONE) return false;

    auto* saveCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);
    const auto addItem = reinterpret_cast<std::int32_t(__fastcall*)(std::uint32_t, std::int32_t, std::int32_t, std::uint64_t)>(
        exeBase + kRvaFnAddItemToPouch);
    const std::uint32_t f = ci.flags;

    if ((f & ARENA_UI_ITEMS_HAS_POUCH) != 0U) {
        const std::uint32_t nItems = (std::min)(ci.itemCount, ARENA_UI_MAX_POUCH_ITEMS);
        const std::uint32_t nAmmo  = (std::min)(ci.ammoCount, ARENA_UI_MAX_POUCH_AMMO);

        if ((f & ARENA_UI_ITEMS_PULL_FROM_BOX) != 0U) {
            auto depositRange = [&](std::uintptr_t base, std::uint32_t slots) {
                if (!Readable(base, static_cast<std::size_t>(slots) * 0x10U)) return;
                for (std::uint32_t i = 0U; i < slots; ++i) {
                    const std::uintptr_t w = base + static_cast<std::uintptr_t>(i) * 0x10U;
                    const std::uint32_t id = FastRd32(w + 0x08U);
                    const std::uint32_t cnt = FastRd32(w + 0x0CU);
                    if (id == 0U || cnt == 0U) continue;
                    const std::int32_t leftover = addItem(id, static_cast<std::int32_t>(cnt), 1, 0ULL);
                    EnterCriticalSection(saveCs);
                    if (leftover <= 0) {
                        *reinterpret_cast<std::uint32_t*>(w + 0x08U) = 0U;
                        *reinterpret_cast<std::uint32_t*>(w + 0x0CU) = 0U;
                    } else {
                        *reinterpret_cast<std::uint32_t*>(w + 0x0CU) = static_cast<std::uint32_t>(leftover);
                    }
                    LeaveCriticalSection(saveCs);
                }
            };
            depositRange(save + kSaveOffItemPouch, 24U);
            depositRange(save + kSaveOffAmmoPouch, 16U);

            auto pullAndInsert = [&](const ArenaUiItemEntry* entries, std::uint32_t count) {
                for (std::uint32_t i = 0U; i < count; ++i) {
                    const std::uint32_t id = entries[i].itemId;
                    const std::int32_t want = static_cast<std::int32_t>(entries[i].count);
                    if (id == 0U || want <= 0) continue;
                    const std::int32_t remNeg = addItem(id, -want, 1, 0ULL);
                    const std::int32_t taken = (remNeg <= 0) ? (want + remNeg) : want;
                    if (taken > 0) {
                        const std::int32_t unplaced = addItem(id, taken, 0, 0ULL);
                        if (unplaced > 0) {
                            addItem(id, unplaced, 1, 0ULL);
                        }
                    }
                }
            };
            pullAndInsert(ci.items, nItems);
            pullAndInsert(ci.ammo, nAmmo);
        } else {
            EnterCriticalSection(saveCs);
            ClearPouchWorkRange(save + kSaveOffItemPouch, 24U);
            ClearPouchWorkRange(save + kSaveOffAmmoPouch, 24U);
            if (clearMaterialPouch) {
                ClearPouchWorkRange(save + kSaveOffMaterialPouch, 24U);
            }
            LeaveCriticalSection(saveCs);

            for (std::uint32_t i = 0U; i < nItems; ++i) {
                if (ci.items[i].itemId != 0U && ci.items[i].count != 0U) {
                    addItem(ci.items[i].itemId, static_cast<std::int32_t>(ci.items[i].count), 0, 0ULL);
                }
            }
            for (std::uint32_t i = 0U; i < nAmmo; ++i) {
                if (ci.ammo[i].itemId != 0U && ci.ammo[i].count != 0U) {
                    addItem(ci.ammo[i].itemId, static_cast<std::int32_t>(ci.ammo[i].count), 0, 0ULL);
                }
            }
        }
    }

    if ((f & ARENA_UI_ITEMS_HAS_ITEM_BAR) != 0U &&
        Readable(save + kSaveOffItemBarOrder, 0xA0U) &&
        Readable(save + kSaveOffItemBarPrev, 0x3200U)) {
        const auto tokToItem = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t, std::uint32_t)>(
            exeBase + kRvaFnBarTokenToItemId);
        EnterCriticalSection(saveCs);
        auto* bar = reinterpret_cast<std::uint32_t*>(save + kSaveOffItemBarOrder);
        for (std::uint32_t i = 0U; i < ARENA_UI_ITEM_BAR_SLOTS; ++i) {
            const std::uint32_t raw = ci.itemBarOrder[i];
            bar[i] = (raw != 0U) ? tokToItem(save, raw) : 0U;
        }
        std::memset(reinterpret_cast<void*>(save + kSaveOffItemBarPrev), 0, 0x3200U);
        LeaveCriticalSection(saveCs);
    } else if ((f & ARENA_UI_ITEMS_HAS_POUCH) != 0U &&
               Readable(save + kSaveOffItemBarPrev, 0x3200U)) {
        EnterCriticalSection(saveCs);
        std::memset(reinterpret_cast<void*>(save + kSaveOffItemBarPrev), 0, 0x3200U);
        LeaveCriticalSection(saveCs);
    }

    if ((f & ARENA_UI_ITEMS_HAS_AMMO_BAR) != 0U &&
        Readable(save + kSaveOffAmmoBarOrder, 0xA0U)) {
        EnterCriticalSection(saveCs);
        std::memcpy(reinterpret_cast<void*>(save + kSaveOffAmmoBarOrder),
                    ci.ammoBarOrder, sizeof(ci.ammoBarOrder));
        LeaveCriticalSection(saveCs);
    }

    if ((f & (ARENA_UI_ITEMS_HAS_POUCH | ARENA_UI_ITEMS_HAS_ITEM_BAR | ARENA_UI_ITEMS_HAS_AMMO_BAR)) != 0U &&
        Readable(save + kSaveOffItemBarOrder, 0xA0U) &&
        Readable(save + kSaveOffAmmoBarOrder, 0xA0U) &&
        Readable(save + kSaveOffItemBarPrev, 0x3200U)) {
        const auto sanitizeBar = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnSanitizeItemBar);
        EnterCriticalSection(saveCs);
        sanitizeBar(save);
        RebuildItemBarPrevLinks(exeBase, save);
        LeaveCriticalSection(saveCs);
        AppendMissingPouchItemsToBar(exeBase, save);
    }

    if ((f & ARENA_UI_ITEMS_HAS_RADIAL) != 0U) {
        char names[4][32] = {};
        RadialSlotPayload slots[4][8] = {};
        std::memcpy(names, ci.radialNames, sizeof(names));
        for (std::uint32_t w = 0U; w < 4U; ++w) {
            for (std::uint32_t s = 0U; s < 8U; ++s) {
                slots[w][s].type  = ci.radialSlots[w][s].type;
                slots[w][s].id    = ci.radialSlots[w][s].id;
                slots[w][s].b0    = ci.radialSlots[w][s].b0;
                slots[w][s].b1    = ci.radialSlots[w][s].b1;
                slots[w][s].param = ci.radialSlots[w][s].param;
            }
        }
        const std::uint32_t padWheel = ((f & ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS) != 0U)
            ? ci.activePadWheel : 0xFFFFFFFFu;
        const std::uint32_t pcWheel = ((f & ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS) != 0U)
            ? ci.activePcWheel : 0xFFFFFFFFu;
        EnterCriticalSection(saveCs);
        WriteQuestRadialToSave(exeBase, save, names, slots, padWheel, pcWheel);
        LeaveCriticalSection(saveCs);
    } else if ((f & ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS) != 0U) {
        EnterCriticalSection(saveCs);
        if (ci.activePadWheel < 4U && Readable(save + kSaveOffRadialWheelPad, 4U)) {
            *reinterpret_cast<std::uint32_t*>(save + kSaveOffRadialWheelPad) = ci.activePadWheel;
        }
        const std::uintptr_t userMgr = RdPtr(exeBase + kRvaPUserData);
        if (ci.activePcWheel < 4U && userMgr && Readable(userMgr + kUserOffRadialWheelPc, 4U)) {
            *reinterpret_cast<std::uint32_t*>(userMgr + kUserOffRadialWheelPc) = ci.activePcWheel;
        }
        LeaveCriticalSection(saveCs);
    }

    Logf("[ITEMS] Applied ArenaUiCustomItems flags=0x%X items=%u ammo=%u",
         f, ci.itemCount, ci.ammoCount);
    return true;
}

bool CaptureCurrentEquipSnapshot(std::uintptr_t exeBase, ArenaUiCustomEquip& outEquip) {
    const std::uintptr_t save = GetActiveSave(exeBase);
    if (!save) return false;

    std::memset(&outEquip, 0, sizeof(outEquip));
    outEquip.structSize = sizeof(ArenaUiCustomEquip);
    outEquip.flags = 0U;
    for (int i = 0; i < 5; ++i) outEquip.bowgunMods[i] = 0xFFFFFFFFu;
    outEquip.kinsectId = -1;
    for (int i = 0; i < 5; ++i) outEquip.armorIds[i] = -1;
    outEquip.charmId = -1;
    for (int m = 0; m < 2; ++m) {
        outEquip.mantleIds[m] = -1;
        outEquip.mantleUpgraded[m] = -1;
    }
    outEquip.weaponLayeredBase = -1;
    outEquip.weaponLayeredParts = -1;
    outEquip.pendantId = -1;
    for (int i = 0; i < 12; ++i) outEquip.customParts[i] = 0xFFu;
    for (int i = 0; i < 6; ++i) outEquip.layeredIds[i] = -1;

    auto readWorkDecos = [&](std::uintptr_t work, std::int32_t dst[3]) {
        for (int d = 0; d < 3; ++d) {
            const std::int32_t jid = static_cast<std::int32_t>(FastRd32(work + kEquipOffDecos + d * 4));
            dst[d] = (jid >= 0) ? static_cast<std::int32_t>(ConvertJewelToItemId(exeBase, jid)) : 0;
        }
    };

    const bool arenaActive = Readable(save + kSaveOffIsArenaEquip, 1U) && (FastRd8(save + kSaveOffIsArenaEquip) != 0U);
    if (arenaActive) {
        const std::uintptr_t wpWork = save + kSaveOffArenaWeapon;
        if (!Readable(wpWork, kEquipWorkStride) || static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffEquipType)) != 1) {
            return false;
        }
        outEquip.wpType = FastRd32(wpWork + kEquipOffKind);
        outEquip.wpId = static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffId));
        readWorkDecos(wpWork, outEquip.weaponDecos);
        if (outEquip.wpType == 12U || outEquip.wpType == 13U) {
            for (int m = 0; m < 5; ++m) outEquip.bowgunMods[m] = FastRd32(wpWork + kEquipOffBowgunMods + m * 4);
        }
        for (int s = 0; s < 3; ++s) outEquip.specialUpgrades[s] = FastRd32(wpWork + 0x50U + s * 4);
        outEquip.augExtraSlots = FastRd8(wpWork + 0x68U);
        outEquip.attackAug     = FastRd8(wpWork + 0x69U);
        outEquip.affinityAug   = FastRd8(wpWork + 0x6AU);
        outEquip.defenseAug    = FastRd8(wpWork + 0x6BU);
        outEquip.decoSlotAug   = FastRd8(wpWork + 0x6CU);
        outEquip.healthAug     = FastRd8(wpWork + 0x6DU);
        outEquip.elementAug    = FastRd8(wpWork + 0x6EU);

        const std::int16_t layBase  = static_cast<std::int16_t>(FastRd16(wpWork + kEquipOffLayeredBase));
        const std::int16_t layParts = static_cast<std::int16_t>(FastRd16(wpWork + kEquipOffLayeredParts));
        if (layBase >= 0 || layParts >= 0) {
            outEquip.flags |= ARENA_UI_EQUIP_HAS_WEAPON_LAYERED;
            outEquip.weaponLayeredBase = layBase;
            outEquip.weaponLayeredParts = layParts;
        }
        outEquip.pendantId = static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffPendant));
        if (outEquip.pendantId >= 0) outEquip.flags |= ARENA_UI_EQUIP_HAS_PENDANT;

        bool anyCustom = false;
        for (int i = 0; i < 12; ++i) {
            outEquip.customParts[i] = FastRd8(wpWork + kEquipOffCustomParts + static_cast<std::uintptr_t>(i));
            if (outEquip.customParts[i] != 0xFFu) anyCustom = true;
        }
        if (anyCustom) outEquip.flags |= ARENA_UI_EQUIP_HAS_CUSTOM_PARTS;

        bool anySafi = false;
        for (int i = 0; i < 6; ++i) {
            outEquip.safiAwaken[i] = FastRd16(wpWork + kEquipOffSafiAwaken + static_cast<std::uintptr_t>(i) * 2U);
            if (outEquip.safiAwaken[i] != 0U) anySafi = true;
        }
        if (anySafi) outEquip.flags |= ARENA_UI_EQUIP_HAS_SAFI_AWAKEN;

        const std::uintptr_t kinWork = save + kSaveOffArenaWeapon + 9U * kEquipWorkStride;
        if (outEquip.wpType == 10U && Readable(kinWork, kEquipWorkStride) &&
            static_cast<std::int32_t>(FastRd32(kinWork + kEquipOffEquipType)) == 4) {
            outEquip.kinsectId = static_cast<std::int32_t>(FastRd32(kinWork + kEquipOffId));
            outEquip.kinsectLvl = FastRd32(kinWork + kEquipOffBowgunMods);
        }

        for (std::uint32_t slot = 0U; slot < 5U; ++slot) {
            const std::uintptr_t w = save + kSaveOffArenaWeapon + static_cast<std::uintptr_t>(1U + slot) * kEquipWorkStride;
            if (!Readable(w, kEquipWorkStride)) continue;
            if (static_cast<std::int32_t>(FastRd32(w + kEquipOffEquipType)) == 0 &&
                static_cast<std::int32_t>(FastRd32(w + kEquipOffId)) >= 0) {
                outEquip.armorIds[slot] = static_cast<std::int32_t>(FastRd32(w + kEquipOffId));
                outEquip.armorLevels[slot] = FastRd32(w + kEquipOffLevel);
                readWorkDecos(w, outEquip.armorDecos[slot]);
            }
        }
        const std::uintptr_t chWork = save + kSaveOffArenaWeapon + 6U * kEquipWorkStride;
        if (Readable(chWork, kEquipWorkStride) &&
            static_cast<std::int32_t>(FastRd32(chWork + kEquipOffEquipType)) == 0 &&
            static_cast<std::int32_t>(FastRd32(chWork + kEquipOffId)) >= 0) {
            outEquip.charmId = static_cast<std::int32_t>(FastRd32(chWork + kEquipOffId));
            readWorkDecos(chWork, outEquip.armorDecos[5]);
        }
        for (int m = 0; m < 2; ++m) {
            const std::uintptr_t mw = save + kSaveOffArenaWeapon + static_cast<std::uintptr_t>(7 + m) * kEquipWorkStride;
            if (Readable(mw, kEquipWorkStride) && static_cast<std::int32_t>(FastRd32(mw + kEquipOffEquipType)) == 3) {
                const std::int32_t mid = static_cast<std::int32_t>(FastRd32(mw + kEquipOffId));
                if (mid >= 0) {
                    outEquip.mantleIds[m] = mid;
                    outEquip.mantleUpgraded[m] = (FastRd32(mw + kEquipOffLevel) != 0U) ? 1 : 0;
                    readWorkDecos(mw, outEquip.mantleDecos[m]);
                }
            }
        }
    } else {
        if (!Readable(save + kSaveOffCurEquipSlots, 0x24U)) return false;
        const std::uint32_t wpBoxIdx = FastRd32(save + kSaveOffCurEquipSlots);
        if (wpBoxIdx >= kEquipBoxCount) return false;
        const std::uintptr_t wpWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(wpBoxIdx) * kEquipWorkStride;
        if (!Readable(wpWork, kEquipWorkStride) || static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffEquipType)) != 1) {
            return false;
        }
        outEquip.wpType = FastRd32(wpWork + kEquipOffKind);
        outEquip.wpId = static_cast<std::int32_t>(FastRd32(wpWork + kEquipOffId));
        readWorkDecos(wpWork, outEquip.weaponDecos);
        const std::uint32_t rawMod0 = FastRd32(wpWork + kEquipOffBowgunMods);
        if (outEquip.wpType == 12U || outEquip.wpType == 13U) {
            for (int m = 0; m < 5; ++m) outEquip.bowgunMods[m] = FastRd32(wpWork + kEquipOffBowgunMods + m * 4);
        }
        for (int s = 0; s < 3; ++s) outEquip.specialUpgrades[s] = FastRd32(wpWork + 0x50U + s * 4);
        outEquip.augExtraSlots = FastRd8(wpWork + 0x68U);
        outEquip.attackAug     = FastRd8(wpWork + 0x69U);
        outEquip.affinityAug   = FastRd8(wpWork + 0x6AU);
        outEquip.defenseAug    = FastRd8(wpWork + 0x6BU);
        outEquip.decoSlotAug   = FastRd8(wpWork + 0x6CU);
        outEquip.healthAug     = FastRd8(wpWork + 0x6DU);
        outEquip.elementAug    = FastRd8(wpWork + 0x6EU);

        CustomSetMeta extras{};
        ExtractWeaponExtrasFromWork(wpWork, extras, false, -1);
        if (extras.hasWeaponLayered) {
            outEquip.flags |= ARENA_UI_EQUIP_HAS_WEAPON_LAYERED;
            outEquip.weaponLayeredBase = extras.weaponLayeredBase;
            outEquip.weaponLayeredParts = extras.weaponLayeredParts;
        }
        if (extras.hasPendant) {
            outEquip.flags |= ARENA_UI_EQUIP_HAS_PENDANT;
            outEquip.pendantId = extras.pendantId;
        }
        if (extras.hasCustomParts) {
            outEquip.flags |= ARENA_UI_EQUIP_HAS_CUSTOM_PARTS;
            std::memcpy(outEquip.customParts, extras.customParts, sizeof(outEquip.customParts));
        }
        if (extras.hasSafiAwaken) {
            outEquip.flags |= ARENA_UI_EQUIP_HAS_SAFI_AWAKEN;
            std::memcpy(outEquip.safiAwaken, extras.safiAwaken, sizeof(outEquip.safiAwaken));
        }
        if (outEquip.wpType == 10U && rawMod0 < kEquipBoxCount) {
            const std::uintptr_t kinWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(rawMod0) * kEquipWorkStride;
            if (Readable(kinWork, kEquipWorkStride) && static_cast<std::int32_t>(FastRd32(kinWork + kEquipOffEquipType)) == 4) {
                outEquip.kinsectId = static_cast<std::int32_t>(FastRd32(kinWork + kEquipOffId));
                outEquip.kinsectLvl = FastRd32(kinWork + kEquipOffBowgunMods);
            }
        }

        for (std::uint32_t slot = 0U; slot < 5U; ++slot) {
            const std::uint32_t boxIdx = FastRd32(save + kSaveOffCurEquipSlots + (slot + 1U) * 4U);
            if (boxIdx >= kEquipBoxCount) continue;
            const std::uintptr_t w = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(boxIdx) * kEquipWorkStride;
            if (!Readable(w, kEquipWorkStride) || static_cast<std::int32_t>(FastRd32(w + kEquipOffEquipType)) != 0) continue;
            outEquip.armorIds[slot] = static_cast<std::int32_t>(FastRd32(w + kEquipOffId));
            outEquip.armorLevels[slot] = FastRd32(w + kEquipOffLevel);
            readWorkDecos(w, outEquip.armorDecos[slot]);
        }
        const std::uint32_t chBoxIdx = FastRd32(save + kSaveOffCurEquipSlots + 6U * 4U);
        if (chBoxIdx < kEquipBoxCount) {
            const std::uintptr_t w = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(chBoxIdx) * kEquipWorkStride;
            if (Readable(w, kEquipWorkStride)) {
                outEquip.charmId = static_cast<std::int32_t>(FastRd32(w + kEquipOffId));
                readWorkDecos(w, outEquip.armorDecos[5]);
            }
        }
        for (int m = 0; m < 2; ++m) {
            const std::int32_t toolId = static_cast<std::int32_t>(FastRd32(save + kSaveOffCurMantles + m * 4));
            if (toolId >= 0 && static_cast<std::uint32_t>(toolId) < kMantleWorkCount) {
                outEquip.mantleIds[m] = toolId;
                const std::uintptr_t mw = save + kSaveOffMantleWorks + static_cast<std::uintptr_t>(toolId) * kEquipWorkStride;
                if (Readable(mw, kEquipWorkStride)) {
                    readWorkDecos(mw, outEquip.mantleDecos[m]);
                }
            }
        }
    }

    PigmentData pigs{};
    std::int32_t lay[6] = {-1, -1, -1, -1, -1, -1};
    if (ReadSaveLayeredAndPigments(save, lay, pigs)) {
        outEquip.flags |= ARENA_UI_EQUIP_HAS_LAYERED | ARENA_UI_EQUIP_HAS_PIGMENTS;
        for (int i = 0; i < 6; ++i) {
            outEquip.layeredIds[i]        = lay[i];
            outEquip.armorPigmentRgba[i]  = pigs.armorRgba[i];
            outEquip.layeredPigmentRgba[i]= pigs.layeredRgba[i];
        }
        outEquip.armorPigmentEnable    = pigs.armorEnable;
        outEquip.armorPigmentRainbow   = pigs.armorRainbow;
        outEquip.layeredPigmentEnable  = pigs.layeredEnable;
        outEquip.layeredPigmentRainbow = pigs.layeredRainbow;
    }
    return true;
}

bool CaptureCurrentItemsSnapshot(std::uintptr_t exeBase, ArenaUiCustomItems& outItems) {
    const std::uintptr_t save = GetActiveSave(exeBase);
    if (!save) return false;

    std::memset(&outItems, 0, sizeof(outItems));
    outItems.structSize = sizeof(ArenaUiCustomItems);

    if (Readable(save + kSaveOffItemPouch, 24U * 0x10U)) {
        std::uint32_t dst = 0U;
        for (std::uint32_t i = 0U; i < 24U && dst < ARENA_UI_MAX_POUCH_ITEMS; ++i) {
            const std::uintptr_t w = save + kSaveOffItemPouch + static_cast<std::uintptr_t>(i) * 0x10U;
            const std::uint32_t id = FastRd32(w + 0x08U);
            const std::uint32_t cnt = FastRd32(w + 0x0CU);
            if (id != 0U && cnt != 0U) {
                outItems.items[dst].itemId = id;
                outItems.items[dst].count = cnt;
                ++dst;
            }
        }
        outItems.itemCount = dst;
        outItems.flags |= ARENA_UI_ITEMS_HAS_POUCH;
    }

    if (Readable(save + kSaveOffAmmoPouch, 16U * 0x10U)) {
        std::uint32_t dst = 0U;
        for (std::uint32_t i = 0U; i < 16U && dst < ARENA_UI_MAX_POUCH_AMMO; ++i) {
            const std::uintptr_t w = save + kSaveOffAmmoPouch + static_cast<std::uintptr_t>(i) * 0x10U;
            const std::uint32_t id = FastRd32(w + 0x08U);
            const std::uint32_t cnt = FastRd32(w + 0x0CU);
            if (id != 0U && cnt != 0U) {
                outItems.ammo[dst].itemId = id;
                outItems.ammo[dst].count = cnt;
                ++dst;
            }
        }
        outItems.ammoCount = dst;
        outItems.flags |= ARENA_UI_ITEMS_HAS_POUCH;
    }

    if (Readable(save + kSaveOffItemBarOrder, 0xA0U)) {
        const auto itemToToken = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t, std::uint32_t)>(
            exeBase + kRvaFnItemIdToBarToken);
        for (std::uint32_t i = 0U; i < ARENA_UI_ITEM_BAR_SLOTS; ++i) {
            const std::uint32_t id = FastRd32(save + kSaveOffItemBarOrder + static_cast<std::uintptr_t>(i) * 4U);
            if (id == 0U) {
                outItems.itemBarOrder[i] = 0U;
            } else {
                const std::uint32_t tok = itemToToken(save, id);
                outItems.itemBarOrder[i] = (tok != 0U) ? tok : id;
            }
        }
        outItems.flags |= ARENA_UI_ITEMS_HAS_ITEM_BAR;
    }

    if (Readable(save + kSaveOffAmmoBarOrder, 0xA0U)) {
        std::memcpy(outItems.ammoBarOrder, reinterpret_cast<const void*>(save + kSaveOffAmmoBarOrder),
                    sizeof(outItems.ammoBarOrder));
        outItems.flags |= ARENA_UI_ITEMS_HAS_AMMO_BAR;
    }

    RadialSlotPayload slots[4][8] = {};
    ReadQuestRadialFromSave(exeBase, save, outItems.radialNames, slots,
                            outItems.activePadWheel, outItems.activePcWheel);
    for (std::uint32_t w = 0U; w < ARENA_UI_RADIAL_WHEELS; ++w) {
        for (std::uint32_t s = 0U; s < ARENA_UI_RADIAL_SLOTS; ++s) {
            outItems.radialSlots[w][s].type  = slots[w][s].type;
            outItems.radialSlots[w][s].id    = slots[w][s].id;
            outItems.radialSlots[w][s].b0    = slots[w][s].b0;
            outItems.radialSlots[w][s].b1    = slots[w][s].b1;
            outItems.radialSlots[w][s].param = slots[w][s].param;
        }
    }
    outItems.flags |= ARENA_UI_ITEMS_HAS_RADIAL | ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS;
    return true;
}

bool CommitEquipmentLoadout(std::uintptr_t exeBase, std::uintptr_t save, std::uintptr_t mainPl,
                            std::uint32_t oneBasedSlot, std::uint32_t itemLoadoutSlot,
                            bool applyLayered, bool preserveMantleCd) {
    if (!save || oneBasedSlot == 0U || oneBasedSlot > kEquipLoadoutCount) {
        Logf("[COMMIT] Rejected invalid save=%p slot=%u", reinterpret_cast<void*>(save), oneBasedSlot);
        return false;
    }
    const std::uintptr_t entry = save + kSaveOffEquipLoadouts +
        static_cast<std::uintptr_t>(oneBasedSlot - 1U) * kEquipLoadoutStride;
    if (!Readable(entry, kEquipLoadoutStride)) {
        Logf("[COMMIT] Loadout #%u memory unreadable", oneBasedSlot);
        return false;
    }

    // Validate weapon slot first before mutating any save state.
    const std::uint32_t wpBoxIdx = FastRd32(entry + 0x10CU);
    if (wpBoxIdx >= kEquipBoxCount) {
        Logf("[COMMIT] Loadout #%u has invalid weapon box slot 0x%X", oneBasedSlot, wpBoxIdx);
        return false;
    }
    const std::uintptr_t wpWorkCheck = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(wpBoxIdx) * kEquipWorkStride;
    if (!Readable(wpWorkCheck, kEquipWorkStride) ||
        static_cast<std::int32_t>(FastRd32(wpWorkCheck + kEquipOffEquipType)) != 1) {
        Logf("[COMMIT] Loadout #%u weapon box slot %u is not a weapon", oneBasedSlot, wpBoxIdx);
        return false;
    }

    // Exit scratch arena state cleanly without firing a synchronous mid-quest FUN_142041700(..., true) reload.
    if (Rd8(save + kSaveOffIsArenaEquip) != 0U) {
        const auto restoreArena = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(
            exeBase + kRvaHkRestoreArenaEquip);
        restoreArena(save, 1U);
        auto* preCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);
        EnterCriticalSection(preCs);
        CopyPouchWorkRange(save + kSaveOffItemPouch, save + kSaveOffItemPouchBak, 24U);
        CopyPouchWorkRange(save + kSaveOffAmmoPouch, save + kSaveOffAmmoPouchBak, 24U);
        CopyPouchWorkRange(save + kSaveOffMaterialPouch, save + kSaveOffMaterialPouchBak, 24U);
        ClearPouchWorkRange(save + kSaveOffItemPouchBak, 24U);
        ClearPouchWorkRange(save + kSaveOffAmmoPouchBak, 24U);
        ClearPouchWorkRange(save + kSaveOffMaterialPouchBak, 24U);
        if (Readable(save + kSaveOffLayeredIds, 24U) && Readable(save + kSaveOffLayeredBak, 24U)) {
            std::int32_t bakLayered[6] = {};
            std::memcpy(bakLayered, reinterpret_cast<const void*>(save + kSaveOffLayeredBak), sizeof(bakLayered));
            WriteSaveLayeredIds(save, bakLayered);
            ClearLayeredBackupSlots(save);
        }
        LeaveCriticalSection(preCs);
    }

    const bool inQuest = IsInQuestField(exeBase);

    std::int32_t prevActiveMantle = -1;
    float savedMantleCds[20] = {};
    bool hasSavedMantleCds = false;
    if (preserveMantleCd) {
        SnapshotMantleCooldowns(exeBase, mainPl, inQuest, prevActiveMantle, savedMantleCds, hasSavedMantleCds);
    }

    const auto setEquipDeco  = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t, std::int32_t)>(
        exeBase + kRvaFnEquipWorkSetDeco);
    const auto jewelToItem   = reinterpret_cast<std::uint32_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnJewelToItemId);
    const auto getBoxCount   = reinterpret_cast<std::int32_t(__fastcall*)(std::uint32_t, std::int32_t)>(
        exeBase + kRvaFnGetItemBoxCount);
    const auto removeFromBox = reinterpret_cast<void(__fastcall*)(std::uint32_t, std::int32_t, std::uint64_t, std::uint32_t)>(
        exeBase + kRvaFnRemoveItemFromBox);
    const auto returnToBox   = reinterpret_cast<void(__fastcall*)(std::int32_t, std::int32_t, std::uint64_t, std::uint8_t)>(
        exeBase + kRvaFnReturnJewelToBox);
    const auto saveEquipWp   = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t)>(
        exeBase + kRvaFnSaveEquipWeapon);
    const auto saveSetMantle = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::int32_t, std::int32_t)>(
        exeBase + kRvaFnSaveSetMantle);
    const auto saveGetMantle = reinterpret_cast<std::int32_t(__fastcall*)(std::uintptr_t, std::int32_t)>(
        exeBase + kRvaFnSaveGetMantle);
    const auto refreshKeysA  = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnRefreshKeybindsA);
    const auto refreshKeysB  = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnRefreshKeybindsB);

    auto* saveCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);

    std::int32_t loadoutSlots[9] = {};
    for (int i = 0; i < 9; ++i) {
        loadoutSlots[i] = static_cast<std::int32_t>(Rd32(entry + 0x10CU + static_cast<std::uintptr_t>(i) * 4U));
    }

    std::int32_t jewelDelta[kMaxJewelIndex] = {};

    auto isProtectedEquipWork = [&](std::int32_t curSlotIdx, std::uint32_t candBoxIdx,
                                    std::uintptr_t candWork, std::uintptr_t curWork, bool isMantlePass) -> bool {
        if (candWork == curWork) return true;
        const std::uint32_t candType = Rd32(candWork + kEquipOffEquipType);
        const std::uint32_t candKind = Rd32(candWork + kEquipOffKind);
        const std::uint32_t curKind  = Rd32(curWork + kEquipOffKind);
        if (candType >= 2U) return true;

        for (int j = 0; j < 7; ++j) {
            if (loadoutSlots[j] >= 0 && static_cast<std::uint32_t>(loadoutSlots[j]) == candBoxIdx) {
                if (isMantlePass) return true;
                if (curSlotIdx == 0) {
                    // Weapon pass only protects weapon itself (handled by candWork == curWork).
                    continue;
                }
                // Armor pass protects weapon and armor pieces at or before curKind.
                if (candType == 1U || candKind <= curKind) return true;
            }
        }
        return false;
    };

    auto applyDecosToWork = [&](int slotIdx, std::uintptr_t targetWork, bool isMantlePass) {
        for (std::uint32_t d = 0U; d < 3U; ++d) {
            const std::int32_t curJ = static_cast<std::int32_t>(Rd32(targetWork + kEquipOffDecos + d * 4U));
            const std::int32_t wantJ = static_cast<std::int32_t>(
                Rd32(entry + 0x130U + static_cast<std::uintptr_t>(slotIdx) * 12U + d * 4U));

            if (curJ >= 0 && static_cast<std::uint32_t>(curJ) < kMaxJewelIndex) {
                setEquipDeco(targetWork, d, -1);
                jewelDelta[curJ] += 1;
            }
            if (wantJ < 0 || static_cast<std::uint32_t>(wantJ) >= kMaxJewelIndex) {
                continue;
            }

            const std::uint32_t itemId = jewelToItem(wantJ);
            const std::int32_t boxAvail = getBoxCount(itemId, 2);
            if (boxAvail + jewelDelta[wantJ] != 0) {
                setEquipDeco(targetWork, d, wantJ);
                jewelDelta[wantJ] -= 1;
                continue;
            }

            // Scan equipment box & mantles to borrow an already-slotted jewel (matching FUN_141E032B0).
            bool placed = false;
            for (std::uint32_t b = 0U; b < kEquipBoxCount && !placed; ++b) {
                const std::uintptr_t candWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(b) * kEquipWorkStride;
                if (!Readable(candWork, kEquipWorkStride)) continue;
                const std::uint32_t candType = Rd32(candWork + kEquipOffEquipType);
                if (candType >= 2U) continue;
                const std::uint32_t candIdx = Rd32(candWork + kEquipOffIndex);

                if (candWork == targetWork) {
                    for (std::uint32_t d2 = d + 1U; d2 < 3U; ++d2) {
                        if (static_cast<std::int32_t>(Rd32(candWork + kEquipOffDecos + d2 * 4U)) == wantJ) {
                            setEquipDeco(candWork, d2, -1);
                            setEquipDeco(targetWork, d, wantJ);
                            placed = true;
                            break;
                        }
                    }
                    continue;
                }

                if (isProtectedEquipWork(slotIdx, candIdx, candWork, targetWork, isMantlePass)) continue;

                for (std::uint32_t d2 = 0U; d2 < 3U; ++d2) {
                    if (static_cast<std::int32_t>(Rd32(candWork + kEquipOffDecos + d2 * 4U)) == wantJ) {
                        setEquipDeco(candWork, d2, -1);
                        setEquipDeco(targetWork, d, wantJ);
                        placed = true;
                        break;
                    }
                }
            }

            for (std::uint32_t m = 0U; m < kMantleWorkCount && !placed; ++m) {
                const std::uintptr_t mWork = save + kSaveOffMantleWorks + static_cast<std::uintptr_t>(m) * kEquipWorkStride;
                if (!Readable(mWork, kEquipWorkStride)) continue;
                if (isMantlePass && slotIdx == 8 && static_cast<std::int32_t>(m) == loadoutSlots[7]) {
                    continue; // Mantle 1 was just slotted in this loadout.
                }
                const std::uint32_t startD = (mWork == targetWork) ? (d + 1U) : 0U;
                for (std::uint32_t d2 = startD; d2 < 3U; ++d2) {
                    if (static_cast<std::int32_t>(Rd32(mWork + kEquipOffDecos + d2 * 4U)) == wantJ) {
                        setEquipDeco(mWork, d2, -1);
                        setEquipDeco(targetWork, d, wantJ);
                        placed = true;
                        break;
                    }
                }
            }
        }
    };

    for (int slotIdx = 0; slotIdx < 9; ++slotIdx) {
        const std::int32_t rawVal = loadoutSlots[slotIdx];
        if (slotIdx == 7 || slotIdx == 8) {
            const std::int32_t mIdx = slotIdx - 7;
            if (rawVal < 0 || static_cast<std::uint32_t>(rawVal) >= kMantleWorkCount) {
                saveSetMantle(save, mIdx, -1);
                continue;
            }
            if (mIdx == 0 && saveGetMantle(save, 1) == rawVal) {
                saveSetMantle(save, 1, -1);
            }
            saveSetMantle(save, mIdx, rawVal);
            const std::uintptr_t mWork = save + kSaveOffMantleWorks + static_cast<std::uintptr_t>(rawVal) * kEquipWorkStride;
            if (Readable(mWork, kEquipWorkStride)) {
                applyDecosToWork(slotIdx, mWork, true);
            }
            continue;
        }

        if (rawVal < 0 || static_cast<std::uint32_t>(rawVal) >= kEquipBoxCount) {
            if (slotIdx >= 1 && slotIdx <= 6) {
                EnterCriticalSection(saveCs);
                *reinterpret_cast<std::int32_t*>(save + kSaveOffCurEquipSlots + static_cast<std::uintptr_t>(slotIdx) * 4U) = -1;
                LeaveCriticalSection(saveCs);
            }
            continue;
        }

        const std::uint32_t boxIdx = static_cast<std::uint32_t>(rawVal);
        const std::uintptr_t eqWork = save + kSaveOffEquipBox + static_cast<std::uintptr_t>(boxIdx) * kEquipWorkStride;
        if (!Readable(eqWork, kEquipWorkStride)) continue;

        if (slotIdx == 0) {
            for (int m = 0; m < 5; ++m) {
                *reinterpret_cast<std::uint32_t*>(eqWork + kEquipOffBowgunMods + m * 4) =
                    Rd32(entry + 0x19CU + static_cast<std::uintptr_t>(m) * 4U);
            }
            saveEquipWp(save, boxIdx);
            const std::uintptr_t kbA = RdPtr(exeBase + kRvaPKeybindA);
            const std::uintptr_t kbB = RdPtr(exeBase + kRvaPKeybindB);
            if (kbA) refreshKeysA(kbA);
            if (kbB) refreshKeysB(kbB);
            *reinterpret_cast<std::int32_t*>(eqWork + kEquipOffPendant) =
                static_cast<std::int32_t>(Rd32(entry + 0x2A8U));
            applyDecosToWork(slotIdx, eqWork, false);
        } else if (slotIdx <= 5) {
            const std::uint32_t armorKind = Rd32(eqWork + kEquipOffKind);
            if (armorKind < 5U) {
                EnterCriticalSection(saveCs);
                *reinterpret_cast<std::uint32_t*>(save + kSaveOffCurEquipSlots + (armorKind + 1U) * 4U) = boxIdx;
                LeaveCriticalSection(saveCs);
            }
            applyDecosToWork(slotIdx, eqWork, false);
        } else {
            // Charm (slot 6)
            EnterCriticalSection(saveCs);
            *reinterpret_cast<std::uint32_t*>(save + kSaveOffCurEquipSlots + 6U * 4U) = boxIdx;
            LeaveCriticalSection(saveCs);
        }
    }

    // Commit net jewel deltas to the item box.
    for (std::uint32_t j = 0U; j < kMaxJewelIndex; ++j) {
        const std::int32_t d = jewelDelta[j];
        if (d < 0) {
            const std::uint32_t itemId = jewelToItem(static_cast<std::int32_t>(j));
            removeFromBox(itemId, -d, 0ULL, 1U);
        } else if (d > 0) {
            returnToBox(static_cast<std::int32_t>(j), d, 1ULL, 1U);
        }
    }

    // Write armor pigments, and optionally layered armor + layered pigments.
    if (Readable(save + kSaveOffArmorPigments, 0x40) && Readable(save + kSaveOffLayeredIds, 24)) {
        EnterCriticalSection(saveCs);
        WriteBit6Mask(save + kSaveOffArmorPigments + 0x00U, Rd32(entry + 0x250U));
        WriteBit6Mask(save + kSaveOffArmorPigments + 0x04U, Rd32(entry + 0x254U));
        for (int i = 0; i < 6; ++i) {
            *reinterpret_cast<std::uint32_t*>(save + kSaveOffArmorPigments + 0x08U + i * 4) =
                Rd32(entry + 0x258U + static_cast<std::uintptr_t>(i) * 4U);
        }
        if (applyLayered) {
            WriteBit6Mask(save + kSaveOffLayeredPigments + 0x00U, Rd32(entry + 0x288U));
            WriteBit6Mask(save + kSaveOffLayeredPigments + 0x04U, Rd32(entry + 0x28CU));
            for (int i = 0; i < 6; ++i) {
                *reinterpret_cast<std::uint32_t*>(save + kSaveOffLayeredPigments + 0x08U + i * 4) =
                    Rd32(entry + 0x290U + static_cast<std::uintptr_t>(i) * 4U);
                *reinterpret_cast<std::int32_t*>(save + kSaveOffLayeredIds + i * 4) =
                    static_cast<std::int32_t>(Rd32(entry + 0x270U + static_cast<std::uintptr_t>(i) * 4U));
            }
        }
        LeaveCriticalSection(saveCs);
    }

    bool itemApplied = false;
    if (itemLoadoutSlot > 0U) {
        itemApplied = CommitItemLoadout(exeBase, save, itemLoadoutSlot);
    }

    // Rebuild uPlayer visuals, weapons, skills & status!
    if (mainPl) {
        const std::int32_t newM0 = saveGetMantle(save, 0);
        const std::int32_t newM1 = saveGetMantle(save, 1);
        if (inQuest) {
            RemoveIncompatibleActiveMantle(exeBase, mainPl, prevActiveMantle, newM0, newM1);
        }

        const auto ciCtor    = reinterpret_cast<void(__fastcall*)(void*)>(exeBase + kRvaFnCreateInfoCtor);
        const auto fillCi    = reinterpret_cast<void(__fastcall*)(void*, std::uintptr_t)>(exeBase + kRvaFnFillCreateInfo);
        const auto writeBack = reinterpret_cast<void(__fastcall*)(std::uintptr_t, void*)>(exeBase + kRvaFnWriteBackCreateInfo);
        const auto reloadVis = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t, std::uint8_t)>(
            exeBase + kRvaFnReloadPlayerVisuals);

        alignas(16) std::uint8_t ciBuf[0x280] = {};
        ciCtor(ciBuf);
        fillCi(ciBuf, save);
        writeBack(mainPl, ciBuf);
        reloadVis(mainPl, 1U, 0U);
        RebuildPlayerSkillsAndStatus(exeBase, mainPl);

        if (preserveMantleCd) {
            RestoreMantleCooldowns(mainPl, savedMantleCds, hasSavedMantleCds);
        }
    }

    Logf("[COMMIT] Committed Equipment Loadout #%u (wpBox=%u itemSet=%u/%d inQuest=%d layered=%d preserveCd=%d)",
         oneBasedSlot, wpBoxIdx, itemLoadoutSlot, itemApplied ? 1 : 0,
         inQuest ? 1 : 0, applyLayered ? 1 : 0, preserveMantleCd ? 1 : 0);
    return true;
}

bool ApplyScratchEquip(std::uintptr_t exeBase, std::uintptr_t save, std::uintptr_t mainPl,
                       const ResolvedSet& set, bool applyLayered, bool keepPouch,
                       bool preserveMantleCd, PreArenaSnapshot& scratchBackup) {
    if (!save) return false;

    const bool inQuest = IsInQuestField(exeBase);

    std::int32_t prevActiveMantle = -1;
    float savedMantleCds[20] = {};
    bool hasSavedMantleCds = false;
    if (preserveMantleCd) {
        SnapshotMantleCooldowns(exeBase, mainPl, inQuest, prevActiveMantle, savedMantleCds, hasSavedMantleCds);
    }

    const bool enteringScratch = (Rd8(save + kSaveOffIsArenaEquip) == 0U);
    const bool prevPouchReplaced  = (!enteringScratch && scratchBackup.valid) ? scratchBackup.pouchReplaced  : false;
    const bool prevBarReplaced    = (!enteringScratch && scratchBackup.valid) ? scratchBackup.barReplaced    : false;
    const bool prevRadialReplaced = (!enteringScratch && scratchBackup.valid) ? scratchBackup.radialReplaced : false;
    if (enteringScratch || !scratchBackup.valid) {
        CaptureSnapshot(exeBase, save, scratchBackup);
    }

    const std::uint32_t customItemFlags = set.hasCustomItems ? set.customItems.flags : ARENA_UI_ITEMS_NONE;
    const bool thisReplacesPouch  = !keepPouch || ((customItemFlags & ARENA_UI_ITEMS_HAS_POUCH) != 0U);
    const bool thisReplacesBar    = !keepPouch || ((customItemFlags & (ARENA_UI_ITEMS_HAS_POUCH | ARENA_UI_ITEMS_HAS_ITEM_BAR | ARENA_UI_ITEMS_HAS_AMMO_BAR)) != 0U);
    const bool thisReplacesRadial = (!keepPouch && set.meta.keepRadial) ||
                                    ((customItemFlags & (ARENA_UI_ITEMS_HAS_RADIAL | ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS)) != 0U);
    scratchBackup.pouchReplaced  = prevPouchReplaced  || thisReplacesPouch;
    scratchBackup.barReplaced    = prevBarReplaced    || thisReplacesBar;
    scratchBackup.radialReplaced = prevRadialReplaced || thisReplacesRadial;

    auto* saveCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);
    if (enteringScratch) {
        EnterCriticalSection(saveCs);
        if (Readable(save + kSaveOffLayeredIds, 24U) && Readable(save + kSaveOffLayeredBak, 24U)) {
            std::memcpy(reinterpret_cast<void*>(save + kSaveOffLayeredBak),
                        reinterpret_cast<const void*>(save + kSaveOffLayeredIds), 24U);
        }
        // Always back up all 3 pouches even when keepPouch=true, because FUN_14134FEE0(save, 0)
        // on stage exit / quest reset unconditionally copies 0x38568.. -> 0x38080.. when 0x2691A0 != 0.
        CopyPouchWorkRange(save + kSaveOffItemPouchBak, save + kSaveOffItemPouch, 24U);
        CopyPouchWorkRange(save + kSaveOffAmmoPouchBak, save + kSaveOffAmmoPouch, 24U);
        CopyPouchWorkRange(save + kSaveOffMaterialPouchBak, save + kSaveOffMaterialPouch, 24U);
        LeaveCriticalSection(saveCs);
        BackupItemBarForArenaExit(save, scratchBackup);
    }

    CAcEquip eqCopy = set.equip;
    const CustomSetMeta& meta = set.meta;

    // Pass previewOnly=1 so FUN_141367150 populates save+0x9DCC8 & sets save+0x2691A0=1
    // without wiping layered IDs or firing an extra asynchronous reload before createInfo is rebuilt.
    const auto applyAcEquip = reinterpret_cast<void(__fastcall*)(std::uintptr_t, CAcEquip*, std::uint8_t)>(
        exeBase + kRvaHkApplyAcEquipSave);
    applyAcEquip(save, &eqCopy, 1U);

    if (meta.HasWeaponExtras()) {
        WriteWeaponExtrasToWork(save + kSaveOffArenaWeapon, meta);
    }

    EnterCriticalSection(saveCs);
    if (applyLayered && meta.hasLayered) {
        WriteSaveLayeredIds(save, meta.layered);
    } else if (scratchBackup.valid) {
        WriteSaveLayeredIds(save, scratchBackup.layeredIds);
    }
    if (meta.hasPigments) {
        WriteSavePigments(save, meta.pigments);
    } else if (scratchBackup.valid) {
        WriteSavePigments(save, scratchBackup.pigments);
    }
    LeaveCriticalSection(saveCs);

    if (set.hasCustomItems && set.customItems.flags != ARENA_UI_ITEMS_NONE) {
        const bool hasCustomPouch = (set.customItems.flags & ARENA_UI_ITEMS_HAS_POUCH) != 0U;
        if (!hasCustomPouch && !keepPouch) {
            EnterCriticalSection(saveCs);
            ClearPouchWorkRange(save + kSaveOffItemPouch, 24U);
            ClearPouchWorkRange(save + kSaveOffAmmoPouch, 24U);
            ClearPouchWorkRange(save + kSaveOffMaterialPouch, 24U);
            LeaveCriticalSection(saveCs);

            const auto addItem = reinterpret_cast<std::int32_t(__fastcall*)(std::uint32_t, std::int32_t, std::int32_t, std::uint64_t)>(
                exeBase + kRvaFnAddItemToPouch);
            for (int i = 0; i < 24; ++i) {
                if (eqCopy.mItemIds[i] != 0U && eqCopy.mItemCounts[i] != 0U) {
                    addItem(eqCopy.mItemIds[i], static_cast<std::int32_t>(eqCopy.mItemCounts[i]), 0, 0ULL);
                }
            }
            for (int i = 0; i < 16; ++i) {
                if (eqCopy.mAmmoIds[i] != 0U && eqCopy.mAmmoCounts[i] != 0U) {
                    addItem(eqCopy.mAmmoIds[i], static_cast<std::int32_t>(eqCopy.mAmmoCounts[i]), 0, 0ULL);
                }
            }

            if (Readable(save + kSaveOffItemBarPrev, 0x3200U)) {
                EnterCriticalSection(saveCs);
                std::memset(reinterpret_cast<void*>(save + kSaveOffItemBarPrev), 0, 0x3200U);
                LeaveCriticalSection(saveCs);
            }
            const auto rebuildBar = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(
                exeBase + kRvaFnRebuildArenaItemBar);
            rebuildBar(save);
            RestoreCustomItemBarOrder(exeBase, save, meta, scratchBackup);
            RestoreCustomRadialMenu(exeBase, save, meta, scratchBackup);
        }
        ApplyCustomItemsToSave(exeBase, save, set.customItems, hasCustomPouch);
    } else if (!keepPouch) {
        EnterCriticalSection(saveCs);
        ClearPouchWorkRange(save + kSaveOffItemPouch, 24U);
        ClearPouchWorkRange(save + kSaveOffAmmoPouch, 24U);
        ClearPouchWorkRange(save + kSaveOffMaterialPouch, 24U);
        LeaveCriticalSection(saveCs);

        const auto addItem = reinterpret_cast<std::int32_t(__fastcall*)(std::uint32_t, std::int32_t, std::int32_t, std::uint64_t)>(
            exeBase + kRvaFnAddItemToPouch);
        for (int i = 0; i < 24; ++i) {
            if (eqCopy.mItemIds[i] != 0U && eqCopy.mItemCounts[i] != 0U) {
                addItem(eqCopy.mItemIds[i], static_cast<std::int32_t>(eqCopy.mItemCounts[i]), 0, 0ULL);
            }
        }
        for (int i = 0; i < 16; ++i) {
            if (eqCopy.mAmmoIds[i] != 0U && eqCopy.mAmmoCounts[i] != 0U) {
                addItem(eqCopy.mAmmoIds[i], static_cast<std::int32_t>(eqCopy.mAmmoCounts[i]), 0, 0ULL);
            }
        }

        if (Readable(save + kSaveOffItemBarPrev, 0x3200U)) {
            EnterCriticalSection(saveCs);
            std::memset(reinterpret_cast<void*>(save + kSaveOffItemBarPrev), 0, 0x3200U);
            LeaveCriticalSection(saveCs);
        }
        const auto rebuildBar = reinterpret_cast<void(__fastcall*)(std::uintptr_t)>(
            exeBase + kRvaFnRebuildArenaItemBar);
        rebuildBar(save);
        RestoreCustomItemBarOrder(exeBase, save, meta, scratchBackup);
        RestoreCustomRadialMenu(exeBase, save, meta, scratchBackup);
    }

    if (mainPl) {
        if (inQuest) {
            RemoveIncompatibleActiveMantle(exeBase, mainPl, prevActiveMantle,
                                           static_cast<std::int32_t>(eqCopy.mMantles[0]),
                                           static_cast<std::int32_t>(eqCopy.mMantles[1]));
        }
        const auto ciCtor    = reinterpret_cast<void(__fastcall*)(void*)>(exeBase + kRvaFnCreateInfoCtor);
        const auto fillCi    = reinterpret_cast<void(__fastcall*)(void*, std::uintptr_t)>(exeBase + kRvaFnFillCreateInfo);
        const auto writeBack = reinterpret_cast<void(__fastcall*)(std::uintptr_t, void*)>(exeBase + kRvaFnWriteBackCreateInfo);
        const auto reloadVis = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t, std::uint8_t)>(
            exeBase + kRvaFnReloadPlayerVisuals);

        alignas(16) std::uint8_t ciBuf[0x280] = {};
        ciCtor(ciBuf);
        fillCi(ciBuf, save);
        if (meta.HasWeaponExtras()) {
            SyncCreateInfoWeaponExtrasFromWork(exeBase, reinterpret_cast<std::uintptr_t>(ciBuf), save + kSaveOffArenaWeapon);
        }
        writeBack(mainPl, ciBuf);
        reloadVis(mainPl, 1U, 0U);
        RebuildPlayerSkillsAndStatus(exeBase, mainPl);
        if (preserveMantleCd) {
            RestoreMantleCooldowns(mainPl, savedMantleCds, hasSavedMantleCds);
        }
    }

    Logf("[SCRATCH] Applied scratch set '%s' (equipSlot=%u itemSlot=%u itemStorage=%d keepPouch=%d layered=%d inQuest=%d firstEntry=%d)",
         set.displayName.c_str(), set.loadoutSlot, set.itemLoadoutSlot, set.itemLoadoutStorageIdx,
         keepPouch ? 1 : 0, applyLayered ? 1 : 0, inQuest ? 1 : 0, enteringScratch ? 1 : 0);
    return true;
}

void RestoreScratchSaveOverridesOnly(std::uintptr_t exeBase, std::uintptr_t save,
                                     const PreArenaSnapshot& scratchBackup) {
    if (!save || !scratchBackup.valid) return;
    auto* saveCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);
    EnterCriticalSection(saveCs);
    WriteSaveLayeredIds(save, scratchBackup.layeredIds);
    ClearLayeredBackupSlots(save);
    WriteSavePigments(save, scratchBackup.pigments);
    if (scratchBackup.radialReplaced) {
        WriteQuestRadialToSave(exeBase, save, scratchBackup.radialNames, scratchBackup.radialSlots,
                               scratchBackup.radialWheelPad, scratchBackup.radialWheelPc);
    }
    LeaveCriticalSection(saveCs);
}

void SyncLivePouchToArenaBackupIfUnreplaced(std::uintptr_t save,
                                            const PreArenaSnapshot& scratchBackup) {
    if (!save || !scratchBackup.valid) return;
    auto* saveCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);
    EnterCriticalSection(saveCs);
    if (!scratchBackup.pouchReplaced) {
        // Keep-pouch scratch never modified the player's live pouches; sync live -> backup so
        // native FUN_14134FEE0(save, 0) on stage exit preserves newly looted/restocked items.
        CopyPouchWorkRange(save + kSaveOffItemPouchBak, save + kSaveOffItemPouch, 24U);
        CopyPouchWorkRange(save + kSaveOffAmmoPouchBak, save + kSaveOffAmmoPouch, 24U);
        CopyPouchWorkRange(save + kSaveOffMaterialPouchBak, save + kSaveOffMaterialPouch, 24U);
    }
    if (!scratchBackup.barReplaced && Readable(save + kSaveOffHasBarBackup, 1)) {
        *reinterpret_cast<std::uint8_t*>(save + kSaveOffHasBarBackup) = 0U;
        if (Readable(save + kSaveOffItemBarBak, 0x3340U)) {
            std::memset(reinterpret_cast<void*>(save + kSaveOffItemBarBak), 0, 0x3340U);
        }
    }
    LeaveCriticalSection(saveCs);
}

bool RestoreScratchSaveStateOnly(std::uintptr_t exeBase, std::uintptr_t save,
                                 const PreArenaSnapshot& scratchBackup, bool hadOverrides) {
    if (!save || Rd8(save + kSaveOffIsArenaEquip) == 0U) return false;

    const bool restorePouch  = !scratchBackup.valid || scratchBackup.pouchReplaced;
    const bool restoreBar    = !scratchBackup.valid || scratchBackup.barReplaced;
    const bool restoreRadial = scratchBackup.valid && scratchBackup.radialReplaced;

    auto* saveCs = reinterpret_cast<LPCRITICAL_SECTION>(save + kSaveOffCritSec);
    if (!restoreBar && Readable(save + kSaveOffHasBarBackup, 1)) {
        EnterCriticalSection(saveCs);
        *reinterpret_cast<std::uint8_t*>(save + kSaveOffHasBarBackup) = 0U;
        if (Readable(save + kSaveOffItemBarBak, 0x3340U)) {
            std::memset(reinterpret_cast<void*>(save + kSaveOffItemBarBak), 0, 0x3340U);
        }
        LeaveCriticalSection(saveCs);
    }

    const auto restoreArena = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint8_t)>(
        exeBase + kRvaHkRestoreArenaEquip);
    // flag=1: clear save+0x2691A0, save+0x9DCC8, and (if 0x2691A1!=0) restore item bar without sync reload.
    restoreArena(save, 1U);

    EnterCriticalSection(saveCs);
    if (restorePouch) {
        CopyPouchWorkRange(save + kSaveOffItemPouch, save + kSaveOffItemPouchBak, 24U);
        CopyPouchWorkRange(save + kSaveOffAmmoPouch, save + kSaveOffAmmoPouchBak, 24U);
        CopyPouchWorkRange(save + kSaveOffMaterialPouch, save + kSaveOffMaterialPouchBak, 24U);
    }
    ClearPouchWorkRange(save + kSaveOffItemPouchBak, 24U);
    ClearPouchWorkRange(save + kSaveOffAmmoPouchBak, 24U);
    ClearPouchWorkRange(save + kSaveOffMaterialPouchBak, 24U);

    if (hadOverrides && scratchBackup.valid) {
        WriteSaveLayeredIds(save, scratchBackup.layeredIds);
        WriteSavePigments(save, scratchBackup.pigments);
        if (restoreRadial) {
            WriteQuestRadialToSave(exeBase, save, scratchBackup.radialNames, scratchBackup.radialSlots,
                                   scratchBackup.radialWheelPad, scratchBackup.radialWheelPc);
        }
    } else if (Readable(save + kSaveOffLayeredIds, 24U) && Readable(save + kSaveOffLayeredBak, 24U)) {
        std::int32_t bakLayered[6] = {};
        std::memcpy(bakLayered, reinterpret_cast<const void*>(save + kSaveOffLayeredBak), sizeof(bakLayered));
        WriteSaveLayeredIds(save, bakLayered);
    }
    ClearLayeredBackupSlots(save);
    LeaveCriticalSection(saveCs);
    return true;
}

void ReloadMainPlayerAfterScratchExit(std::uintptr_t exeBase, std::uintptr_t save,
                                      std::uintptr_t mainPl, bool preserveMantleCd) {
    if (!save || !mainPl) return;
    const bool inQuest = IsInQuestField(exeBase);
    std::int32_t prevActiveMantle = -1;
    float savedMantleCds[20] = {};
    bool hasSavedMantleCds = false;
    SnapshotMantleCooldowns(exeBase, mainPl, inQuest, prevActiveMantle, savedMantleCds, hasSavedMantleCds);

    if (inQuest) {
        const auto saveGetMantle = reinterpret_cast<std::int32_t(__fastcall*)(std::uintptr_t, std::int32_t)>(
            exeBase + kRvaFnSaveGetMantle);
        const std::int32_t newM0 = saveGetMantle(save, 0);
        const std::int32_t newM1 = saveGetMantle(save, 1);
        RemoveIncompatibleActiveMantle(exeBase, mainPl, prevActiveMantle, newM0, newM1);
    }

    const auto ciCtor    = reinterpret_cast<void(__fastcall*)(void*)>(exeBase + kRvaFnCreateInfoCtor);
    const auto fillCi    = reinterpret_cast<void(__fastcall*)(void*, std::uintptr_t)>(exeBase + kRvaFnFillCreateInfo);
    const auto writeBack = reinterpret_cast<void(__fastcall*)(std::uintptr_t, void*)>(exeBase + kRvaFnWriteBackCreateInfo);
    const auto reloadVis = reinterpret_cast<void(__fastcall*)(std::uintptr_t, std::uint32_t, std::uint8_t)>(
        exeBase + kRvaFnReloadPlayerVisuals);

    alignas(16) std::uint8_t ciBuf[0x280] = {};
    ciCtor(ciBuf);
    fillCi(ciBuf, save);
    writeBack(mainPl, ciBuf);
    reloadVis(mainPl, 1U, 0U);
    RebuildPlayerSkillsAndStatus(exeBase, mainPl);
    if (preserveMantleCd) {
        RestoreMantleCooldowns(mainPl, savedMantleCds, hasSavedMantleCds);
    }
}

bool RestoreScratchEquip(std::uintptr_t exeBase, std::uintptr_t save, std::uintptr_t mainPl,
                         const PreArenaSnapshot& scratchBackup, bool hadOverrides) {
    if (!RestoreScratchSaveStateOnly(exeBase, save, scratchBackup, hadOverrides)) {
        return false;
    }
    ReloadMainPlayerAfterScratchExit(exeBase, save, mainPl, true);
    Logf("[SCRATCH] Restored original gear (inQuest=%d hadOverrides=%d pouchReplaced=%d)",
         IsInQuestField(exeBase) ? 1 : 0, hadOverrides ? 1 : 0,
         scratchBackup.pouchReplaced ? 1 : 0);
    return true;
}

} // namespace arena_ui
