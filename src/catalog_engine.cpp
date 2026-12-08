#include "catalog_engine.h"
#include "engine_1523.h"
#include "equip_engine.h"
#include "log.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace arena_ui {

namespace {

constexpr std::uint32_t kMaxItemId = 0xAD6U;

constexpr std::uint32_t kBowCoatingItemIds[ARENA_UI_MAX_BOW_COATINGS] = {
    0xADU, // 0: Close-range Coating
    0xAFU, // 1: Power Coating
    0xB1U, // 2: Paralysis Coating
    0xB0U, // 3: Poison Coating
    0xB2U, // 4: Sleep Coating
    0xB4U  // 5: Blast Coating
};

struct CachedArmorRow {
    ArenaUiArmorInfo info{};
    bool             isRealName = false;
};

struct CachedItemEntry {
    ArenaUiItemInfo info{};
    bool            isRealName = false;
    bool            isConsumable = false;
    bool            isBgAmmo = false;
    bool            isCoating = false;
    bool            isMaterial = false;
    bool            isSpecialFixed = false;
};

struct CatalogCacheState {
    std::mutex mu;

    bool weaponsBuilt[14] = {};
    std::vector<ArenaUiWeaponInfo> weapons[14];
    std::unordered_map<std::uint32_t, std::size_t> weaponById[14];
    std::unordered_map<std::uint32_t, std::size_t> weaponByRow[14];

    bool armorsBuilt[6] = {};
    std::vector<CachedArmorRow> armors[6];
    std::unordered_map<std::uint32_t, std::size_t> armorById[6];
    std::unordered_map<std::uint32_t, std::size_t> armorByRow[6];

    bool kinsectsBuilt = false;
    std::vector<ArenaUiKinsectInfo> kinsects;
    std::unordered_map<std::uint32_t, std::size_t> kinsectById;
    std::unordered_map<std::uint32_t, std::size_t> kinsectByRow;

    bool mantlesBuilt = false;
    std::vector<ArenaUiMantleInfo> mantles;
    std::unordered_map<std::uint32_t, std::size_t> mantleByToolId;

    bool decosBuilt = false;
    std::vector<ArenaUiDecoInfo> decos;
    std::unordered_map<std::uint32_t, std::size_t> decoByItemId;
    std::unordered_map<std::int32_t, std::size_t> decoByJewelId;

    bool itemsBuilt = false;
    bool itemsMainPlPrimed = false;
    std::vector<CachedItemEntry> allItems;
    std::int32_t itemIndexById[kMaxItemId + 1U] = {};

    bool recipesBuilt = false;
    std::vector<ArenaUiRecipeInfo> recipes;
    std::unordered_map<std::uint32_t, std::size_t> recipeById;

    bool bowgunModsBuilt = false;
    std::vector<ArenaUiBowgunModInfo> bowgunMods;

    bool skillsBuilt = false;
    std::vector<ArenaUiSkillInfo> skills;
    std::unordered_map<std::uint32_t, std::size_t> skillById;

    bool layeredBuilt = false;
    std::vector<ArenaUiLayeredArmorInfo> layeredArmors;

    bool pendantsBuilt = false;
    std::vector<ArenaUiPendantInfo> pendants;

    bool wpLayeredBuilt[14] = {};
    std::vector<ArenaUiWeaponLayeredInfo> wpLayered[14];
};

CatalogCacheState g_cache;

bool ReadGenericList(std::uintptr_t listPtr, std::uint32_t& outCount, std::uintptr_t& outArr) {
    outCount = 0U;
    outArr = 0U;
    if (!listPtr || !Readable(listPtr + 0xB8U, 0x18U)) return false;
    const std::uint32_t cnt = FastRd32(listPtr + 0xB8U);
    const std::uintptr_t arr = FastRdPtr(listPtr + 0xC8U);
    if (!arr || cnt == 0U || cnt > 65536U || !Readable(arr, static_cast<std::size_t>(cnt) * 8U)) {
        return false;
    }
    outCount = cnt;
    outArr = arr;
    return true;
}

std::uintptr_t ReadGenericElement(std::uintptr_t listPtr, std::uint32_t idx) {
    std::uint32_t cnt = 0U;
    std::uintptr_t arr = 0U;
    if (!ReadGenericList(listPtr, cnt, arr) || idx >= cnt) return 0U;
    return FastRdPtr(arr + static_cast<std::uintptr_t>(idx) * 8U);
}

void SafeCopyCString(const char* src, char* dst, std::size_t cap) {
    if (!dst || cap == 0U) return;
    dst[0] = '\0';
    if (!src || !Readable(reinterpret_cast<std::uintptr_t>(src), 1U)) return;
    std::size_t i = 0U;
    while (i + 1U < cap) {
        const std::uintptr_t addr = reinterpret_cast<std::uintptr_t>(src) + i;
        if (!Readable(addr, 1U)) break;
        const char ch = src[i];
        if (ch == '\0') break;
        dst[i] = ch;
        ++i;
    }
    dst[i] = '\0';
}

bool IsDummyGameName(const char* s) {
    if (!s || s[0] == '\0') return true;
    if (std::strcmp(s, "---") == 0 ||
        std::strcmp(s, "Unavailable") == 0 ||
        std::strcmp(s, "HARDUMMY") == 0 ||
        std::strcmp(s, "Invalid Message") == 0 ||
        std::strcmp(s, "Dummy") == 0 ||
        std::strcmp(s, "DUMMY") == 0) {
        return true;
    }
    return false;
}

std::uintptr_t GetWeaponRowPtr(std::uintptr_t exeBase, std::uint32_t wpType, std::uint32_t row) {
    if (wpType >= 14U || row >= 0x141U) return 0U;
    if (wpType >= 11U) {
        const auto fn = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t, std::uint32_t)>(
            exeBase + kRvaFnGetRangedWpByRow);
        return fn(wpType, row);
    }
    const auto fn = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t, std::uint32_t)>(
        exeBase + kRvaFnGetMeleeWpByRow);
    return fn(wpType, row);
}

std::uintptr_t GetWeaponByIdPtr(std::uintptr_t exeBase, std::uint32_t wpType, std::uint32_t wpId) {
    if (wpType >= 14U || wpId >= 0x141U) return 0U;
    const std::uintptr_t resMgr = RdPtr(exeBase + kRvaPResidentData);
    if (!resMgr) return 0U;
    const std::uintptr_t wpData = resMgr + 0x58U;
    if (wpType >= 11U) {
        const auto fn = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t, std::int32_t, std::uint32_t)>(
            exeBase + kRvaFnGetRangedWpById);
        return fn(wpData, static_cast<std::int32_t>(wpType), wpId);
    }
    const auto fn = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uintptr_t, std::uint32_t, std::uint32_t)>(
        exeBase + kRvaFnGetMeleeWpById);
    return fn(wpData, wpType, wpId);
}

bool LoadAmmoTable(std::uintptr_t exeBase, std::uint32_t outAmmo[ARENA_UI_MAX_BOWGUN_AMMO]) {
    if (!Readable(exeBase + kRvaAmmoItemIdTable, ARENA_UI_MAX_BOWGUN_AMMO * sizeof(std::uint32_t))) {
        std::memset(outAmmo, 0, ARENA_UI_MAX_BOWGUN_AMMO * sizeof(std::uint32_t));
        return false;
    }
    std::memcpy(outAmmo, reinterpret_cast<const void*>(exeBase + kRvaAmmoItemIdTable),
                ARENA_UI_MAX_BOWGUN_AMMO * sizeof(std::uint32_t));
    return true;
}

std::int32_t FindAmmoTableIndex(const std::uint32_t ammoTable[ARENA_UI_MAX_BOWGUN_AMMO], std::uint32_t itemId) {
    for (std::uint32_t k = 0U; k < ARENA_UI_MAX_BOWGUN_AMMO; ++k) {
        if (ammoTable[k] == itemId) return static_cast<std::int32_t>(k);
    }
    for (std::uint32_t c = 0U; c < ARENA_UI_MAX_BOW_COATINGS; ++c) {
        if (kBowCoatingItemIds[c] == itemId) return static_cast<std::int32_t>(c);
    }
    return -1;
}

void SafeGetItemName(std::uintptr_t exeBase, std::uintptr_t mainPl, std::uint32_t itemId,
                     char* dst, std::size_t cap) {
    if (itemId == 0x3BCU && !mainPl) {
        SafeCopyCString("Igni Sign", dst, cap);
        return;
    }
    const auto getItemName = reinterpret_cast<const char*(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnGetItemName);
    SafeCopyCString(getItemName(itemId), dst, cap);
}

bool IsGenderLegal(std::uint32_t armorGenderMask, std::uint32_t playerGender) {
    if (armorGenderMask == 3U) return true;
    if (playerGender == 0U && armorGenderMask == 1U) return true;
    if (playerGender == 1U && armorGenderMask == 2U) return true;
    return false;
}

bool EnsureWeaponsCacheLocked(std::uintptr_t exeBase, std::uint32_t wpType) {
    if (wpType >= 14U) return false;
    if (g_cache.weaponsBuilt[wpType]) return true;
    if (!RdPtr(exeBase + kRvaPResidentData)) return false;

    const auto getWpName = reinterpret_cast<const char*(__fastcall*)(std::uint32_t, std::uint32_t)>(
        exeBase + kRvaFnGetWeaponName);
    const auto getModSlots = reinterpret_cast<std::uint32_t(__fastcall*)(std::uint32_t, std::int32_t)>(
        exeBase + kRvaFnGetBowgunModSlots);
    const std::uintptr_t shellList = RdPtr(exeBase + kRvaPShellTable);
    const std::uintptr_t coatList = RdPtr(exeBase + kRvaPBowCoatingTable);

    std::vector<ArenaUiWeaponInfo> list;
    std::unordered_map<std::uint32_t, std::size_t> byId;
    std::unordered_map<std::uint32_t, std::size_t> byRow;
    std::unordered_set<std::uint32_t> seenIds;

    for (std::uint32_t row = 0U; row < 0x141U; ++row) {
        const std::uintptr_t p = GetWeaponRowPtr(exeBase, wpType, row);
        if (!p || !Readable(p, 0x4CU)) continue;

        std::uint8_t rarity = 0U;
        std::uint16_t raw = 0U;
        std::uint8_t slotCount = 0U;
        std::uint8_t slotLevels[3] = {};
        std::uint16_t wpId = 0U;
        std::uint16_t shellIdx = 0U;
        std::uint8_t coatOrSp = 0U;

        if (wpType >= 11U) {
            rarity = FastRd8(p + 0x20U);
            raw = FastRd16(p + 0x22U);
            shellIdx = FastRd16(p + 0x30U);
            slotCount = FastRd8(p + 0x33U);
            slotLevels[0] = FastRd8(p + 0x34U);
            slotLevels[1] = FastRd8(p + 0x35U);
            slotLevels[2] = FastRd8(p + 0x36U);
            coatOrSp = FastRd8(p + 0x45U);
            wpId = FastRd16(p + 0x48U);
        } else {
            rarity = FastRd8(p + 0x1CU);
            raw = FastRd16(p + 0x20U);
            slotCount = FastRd8(p + 0x2DU);
            slotLevels[0] = FastRd8(p + 0x2EU);
            slotLevels[1] = FastRd8(p + 0x2FU);
            slotLevels[2] = FastRd8(p + 0x30U);
            wpId = FastRd16(p + 0x42U);
        }

        if (raw == 0U || wpId >= 0x141U) continue;
        if (!seenIds.insert(wpId).second) continue;
        if (GetWeaponByIdPtr(exeBase, wpType, wpId) != p) continue;

        char nameBuf[128] = {};
        SafeCopyCString(getWpName(wpType, wpId), nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiWeaponInfo info{};
        info.structSize = sizeof(ArenaUiWeaponInfo);
        info.wpType = wpType;
        info.wpId = wpId;
        info.tableRow = row;
        info.rarity = rarity;
        info.slotCount = (std::min)(slotCount, static_cast<std::uint8_t>(3U));
        for (int i = 0; i < 3; ++i) {
            info.slotLevels[i] = (std::min)(slotLevels[i], static_cast<std::uint8_t>(4U));
        }
        info.rawAttack = raw;
        if (wpType == 11U) {
            const std::uintptr_t coatRow = ReadGenericElement(coatList, coatOrSp);
            if (coatRow && Readable(coatRow + 8U, ARENA_UI_MAX_BOW_COATINGS)) {
                for (std::uint32_t c = 0U; c < ARENA_UI_MAX_BOW_COATINGS; ++c) {
                    const std::uint8_t v = FastRd8(coatRow + 8U + c);
                    if (v >= 1U) info.bowCoatingMask |= (1U << c);
                    if (v >= 2U) info.bowCoatingMask |= (1U << (8U + c));
                }
            }
        } else if (wpType == 12U || wpType == 13U) {
            info.bowgunModSlots = static_cast<std::uint8_t>(
                (std::min)(getModSlots(rarity, static_cast<std::int32_t>(wpType)), 5U));
            if (wpType == 12U) info.specialAmmo = coatOrSp;
            const std::uintptr_t shRow = ReadGenericElement(shellList, shellIdx);
            if (shRow && Readable(shRow + 8U, 37U)) {
                for (std::uint32_t k = 0U; k < 37U; ++k) {
                    if (FastRd8(shRow + 8U + k) > 0U) {
                        info.bowgunAmmoMask |= (1ULL << k);
                    }
                }
            }
        }
        std::memcpy(info.name, nameBuf, sizeof(info.name));

        const std::size_t idx = list.size();
        list.push_back(info);
        byId.emplace(wpId, idx);
        byRow.emplace(row, idx);
    }

    if (list.empty()) return false;
    g_cache.weapons[wpType] = std::move(list);
    g_cache.weaponById[wpType] = std::move(byId);
    g_cache.weaponByRow[wpType] = std::move(byRow);
    g_cache.weaponsBuilt[wpType] = true;
    return true;
}

bool EnsureArmorsCacheLocked(std::uintptr_t exeBase, std::uint32_t equipSlot) {
    if (equipSlot >= 6U) return false;
    if (g_cache.armorsBuilt[equipSlot]) return true;

    const std::uintptr_t amRes = RdPtr(exeBase + kRvaPArmorDataList);
    std::uint32_t rowCount = 0U;
    std::uintptr_t arr = 0U;
    if (!ReadGenericList(amRes, rowCount, arr)) return false;

    const auto bySlotId = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t, std::uint32_t)>(
        exeBase + kRvaFnGetArmorBySlotId);
    const auto getArmorName = reinterpret_cast<const char*(__fastcall*)(std::uint32_t, std::int32_t)>(
        exeBase + kRvaFnGetArmorName);

    std::vector<CachedArmorRow> list;
    std::unordered_map<std::uint32_t, std::size_t> byId;
    std::unordered_map<std::uint32_t, std::size_t> byRow;
    std::unordered_set<std::uint32_t> seenIds;

    for (std::uint32_t row = 0U; row < rowCount; ++row) {
        const std::uintptr_t p = FastRdPtr(arr + static_cast<std::uintptr_t>(row) * 8U);
        if (!p || !Readable(p, 0x44U)) continue;
        if (FastRd8(p + 0x0CU) != equipSlot) continue;

        const std::uint8_t armorType = FastRd8(p + 0x13U);
        const std::uint16_t defense = FastRd16(p + 0x16U);
        if (armorType > 1U || (equipSlot < 5U && defense == 0U)) continue;

        const std::uint16_t armorId = FastRd16(p + 0x1EU);
        if (bySlotId(equipSlot, armorId) != p) continue;
        if (!seenIds.insert(armorId).second) continue;

        char nameBuf[128] = {};
        SafeCopyCString(getArmorName(equipSlot, static_cast<std::int32_t>(armorId)), nameBuf, sizeof(nameBuf));

        CachedArmorRow entry{};
        entry.isRealName = !IsDummyGameName(nameBuf);
        entry.info.structSize = sizeof(ArenaUiArmorInfo);
        entry.info.equipSlot = equipSlot;
        entry.info.armorId = armorId;
        entry.info.tableRow = row;
        entry.info.rarity = FastRd8(p + 0x10U);
        entry.info.armorType = armorType;
        entry.info.slotCount = (std::min)(FastRd8(p + 0x11U), static_cast<std::uint8_t>(3U));
        entry.info.slotLevels[0] = (std::min)(FastRd8(p + 0x40U), static_cast<std::uint8_t>(4U));
        entry.info.slotLevels[1] = (std::min)(FastRd8(p + 0x41U), static_cast<std::uint8_t>(4U));
        entry.info.slotLevels[2] = (std::min)(FastRd8(p + 0x42U), static_cast<std::uint8_t>(4U));
        entry.info.genderMask = static_cast<std::uint8_t>(FastRd32(p + 0x28U) & 0xFFU);
        entry.info.defense = defense;
        entry.info.setId = FastRd16(p + 0x14U);
        entry.info.skillIds[0] = FastRd16(p + 0x3AU);
        entry.info.skillIds[1] = FastRd16(p + 0x3CU);
        entry.info.skillIds[2] = FastRd16(p + 0x3EU);
        entry.info.skillLevels[0] = FastRd8(p + 0x33U);
        entry.info.skillLevels[1] = FastRd8(p + 0x34U);
        entry.info.skillLevels[2] = FastRd8(p + 0x35U);
        std::memcpy(entry.info.name, nameBuf, sizeof(entry.info.name));

        const std::size_t idx = list.size();
        list.push_back(entry);
        byId.emplace(armorId, idx);
        byRow.emplace(row, idx);
    }

    if (list.empty()) return false;
    g_cache.armors[equipSlot] = std::move(list);
    g_cache.armorById[equipSlot] = std::move(byId);
    g_cache.armorByRow[equipSlot] = std::move(byRow);
    g_cache.armorsBuilt[equipSlot] = true;
    return true;
}

bool EnsureKinsectsCacheLocked(std::uintptr_t exeBase) {
    if (g_cache.kinsectsBuilt) return true;
    if (!RdPtr(exeBase + kRvaPResidentData)) return false;

    const auto byId = reinterpret_cast<std::uintptr_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnGetKinsectById);
    const auto byRow = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnGetKinsectByRow);
    const auto getName = reinterpret_cast<const char*(__fastcall*)(std::uintptr_t)>(exeBase + kRvaFnGetKinsectName);

    std::unordered_map<std::uintptr_t, std::uint32_t> ptrToRow;
    for (std::uint32_t r = 0U; r < 0xC9U; ++r) {
        const std::uintptr_t p = byRow(r);
        if (p) ptrToRow.emplace(p, r);
    }

    std::vector<ArenaUiKinsectInfo> list;
    std::unordered_map<std::uint32_t, std::size_t> byIdMap;
    std::unordered_map<std::uint32_t, std::size_t> byRowMap;

    for (std::uint32_t id = 0U; id < 0xC9U; ++id) {
        const std::uintptr_t p = byId(static_cast<std::int32_t>(id));
        if (!p || !Readable(p, 0x20U)) continue;
        char nameBuf[128] = {};
        SafeCopyCString(getName(p), nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiKinsectInfo info{};
        info.structSize = sizeof(ArenaUiKinsectInfo);
        info.kinsectId = id;
        const auto itR = ptrToRow.find(p);
        info.tableRow = (itR != ptrToRow.end()) ? itR->second : id;
        info.dustEffect = FastRd8(p + 0x0EU);
        info.attackType = FastRd8(p + 0x12U);
        std::memcpy(info.name, nameBuf, sizeof(info.name));

        const std::size_t idx = list.size();
        list.push_back(info);
        byIdMap.emplace(id, idx);
        byRowMap.emplace(info.tableRow, idx);
    }

    if (list.empty()) return false;
    g_cache.kinsects = std::move(list);
    g_cache.kinsectById = std::move(byIdMap);
    g_cache.kinsectByRow = std::move(byRowMap);
    g_cache.kinsectsBuilt = true;
    return true;
}

bool EnsureMantlesCacheLocked(std::uintptr_t exeBase) {
    if (g_cache.mantlesBuilt) return true;
    const std::uintptr_t mantleList = RdPtr(exeBase + kRvaPMantleDataList);
    std::uint32_t count = 0U;
    std::uintptr_t arr = 0U;
    if (!ReadGenericList(mantleList, count, arr)) return false;

    const auto toolToItem = reinterpret_cast<std::uint32_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnMantleToolToItemId);
    const auto getMantleName = reinterpret_cast<const char*(__fastcall*)(std::int32_t)>(exeBase + kRvaFnGetMantleName);
    const std::uintptr_t mainPl = GetMainPlayer(exeBase);

    std::vector<ArenaUiMantleInfo> list;
    std::unordered_map<std::uint32_t, std::size_t> byToolId;
    for (std::uint32_t toolId = 0U; toolId < count; ++toolId) {
        const std::uintptr_t md = FastRdPtr(arr + static_cast<std::uintptr_t>(toolId) * 8U);
        if (!md || !Readable(md, 0x28U)) continue;
        const std::uint32_t itemId = toolToItem(static_cast<std::int32_t>(toolId));
        if (itemId == 0U) continue;

        char nameBuf[128] = {};
        SafeGetItemName(exeBase, mainPl, itemId, nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) {
            SafeCopyCString(getMantleName(static_cast<std::int32_t>(toolId)), nameBuf, sizeof(nameBuf));
        }
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiMantleInfo info{};
        info.structSize = sizeof(ArenaUiMantleInfo);
        info.toolId = toolId;
        info.itemId = itemId;
        info.upgradedSlots[0] = (std::min)(FastRd8(md + 0x21U), static_cast<std::uint8_t>(4U));
        info.upgradedSlots[1] = (std::min)(FastRd8(md + 0x22U), static_cast<std::uint8_t>(4U));
        info.upgradedSlots[2] = (std::min)(FastRd8(md + 0x23U), static_cast<std::uint8_t>(4U));
        std::memcpy(info.name, nameBuf, sizeof(info.name));

        byToolId.emplace(toolId, list.size());
        list.push_back(info);
    }

    if (list.empty()) return false;
    g_cache.mantles = std::move(list);
    g_cache.mantleByToolId = std::move(byToolId);
    g_cache.mantlesBuilt = true;
    return true;
}

bool EnsureDecosCacheLocked(std::uintptr_t exeBase) {
    if (g_cache.decosBuilt) return true;
    const std::uintptr_t jewelList = RdPtr(exeBase + kRvaPJewelDataList);
    std::uint32_t count = 0U;
    std::uintptr_t arr = 0U;
    if (!ReadGenericList(jewelList, count, arr)) return false;

    const std::uintptr_t mainPl = GetMainPlayer(exeBase);
    std::vector<ArenaUiDecoInfo> list;
    std::unordered_map<std::uint32_t, std::size_t> byItem;
    std::unordered_map<std::int32_t, std::size_t> byJewel;

    for (std::uint32_t i = 0U; i < count; ++i) {
        const std::uintptr_t p = FastRdPtr(arr + static_cast<std::uintptr_t>(i) * 8U);
        if (!p || !Readable(p, 0x24U)) continue;
        const std::uint32_t itemId = FastRd32(p + 0x08U);
        const std::int32_t jewelId = static_cast<std::int32_t>(FastRd32(p + 0x0CU));
        const std::uint32_t slotLv = FastRd32(p + 0x10U);
        const std::uint32_t sk1 = FastRd32(p + 0x14U);
        if (itemId == 0U || jewelId < 0 || slotLv == 0U || slotLv > 4U || sk1 == 0U) continue;

        char nameBuf[128] = {};
        SafeGetItemName(exeBase, mainPl, itemId, nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiDecoInfo info{};
        info.structSize = sizeof(ArenaUiDecoInfo);
        info.itemId = itemId;
        info.jewelId = jewelId;
        info.slotLevel = slotLv;
        info.skill1Id = sk1;
        info.skill1Lv = FastRd32(p + 0x18U);
        info.skill2Id = FastRd32(p + 0x1CU);
        info.skill2Lv = FastRd32(p + 0x20U);
        std::memcpy(info.name, nameBuf, sizeof(info.name));

        const std::size_t idx = list.size();
        list.push_back(info);
        byItem.emplace(itemId, idx);
        byJewel.emplace(jewelId, idx);
    }

    if (list.empty()) return false;
    g_cache.decos = std::move(list);
    g_cache.decoByItemId = std::move(byItem);
    g_cache.decoByJewelId = std::move(byJewel);
    g_cache.decosBuilt = true;
    return true;
}

bool EnsureItemsCacheLocked(std::uintptr_t exeBase) {
    const std::uintptr_t mainPl = GetMainPlayer(exeBase);
    const auto getUseAct = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t, std::int32_t)>(
        exeBase + kRvaFnGetItemUseAction);

    if (g_cache.itemsBuilt) {
        if (!g_cache.itemsMainPlPrimed && mainPl != 0U) {
            for (CachedItemEntry& e : g_cache.allItems) {
                const bool actUsable = (getUseAct(mainPl, static_cast<std::int32_t>(e.info.itemId)) != 0xFFFFFFFFU);
                e.info.barUsable = actUsable ? 1U : 0U;
            }
            g_cache.itemsMainPlPrimed = true;
        }
        return true;
    }

    std::uint32_t ammoTable[ARENA_UI_MAX_BOWGUN_AMMO] = {};
    LoadAmmoTable(exeBase, ammoTable);

    const auto getItemData = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnGetItemData);
    const auto getPouchType = reinterpret_cast<std::int32_t(__fastcall*)(std::int32_t)>(exeBase + kRvaFnGetPouchType);

    std::vector<CachedItemEntry> list;
    std::fill(std::begin(g_cache.itemIndexById), std::end(g_cache.itemIndexById), -1);

    for (std::uint32_t itemId = 1U; itemId <= kMaxItemId; ++itemId) {
        const std::uintptr_t p = getItemData(itemId);
        if (!p || !Readable(p, 0x1CU)) continue;

        const std::uint32_t mType = FastRd32(p + 0x0CU);
        const std::uint8_t subType = FastRd8(p + 0x10U);
        const std::uint8_t carryLimit = FastRd8(p + 0x12U);
        const std::uint32_t mFlags = FastRd32(p + 0x18U);
        const std::int32_t pouchType = getPouchType(static_cast<std::int32_t>(itemId));
        if (pouchType < 0) continue;

        char nameBuf[128] = {};
        SafeGetItemName(exeBase, mainPl, itemId, nameBuf, sizeof(nameBuf));
        const bool realName = !IsDummyGameName(nameBuf);

        const std::int32_t ammoIdx = FindAmmoTableIndex(ammoTable, itemId);
        const bool isBgAmmo = (ammoIdx >= 0 && pouchType == 1 && subType == 1);
        const bool isCoating = (ammoIdx >= 0 && pouchType == 1 && subType == 4);
        const bool isConsumable = (pouchType == 0 && mType == 0U && (mFlags & 0x02U) == 0U && carryLimit > 0U);
        const bool isMaterial = (pouchType == 0 && mType == 1U && (mFlags & 0x02U) == 0U && carryLimit > 0U);
        const bool isSpecialFixed = (pouchType == 3);
        const bool barUsable = mainPl
            ? (getUseAct(mainPl, static_cast<std::int32_t>(itemId)) != 0xFFFFFFFFU)
            : (isConsumable || isSpecialFixed);

        CachedItemEntry e{};
        e.isRealName = realName;
        e.isConsumable = isConsumable;
        e.isBgAmmo = isBgAmmo;
        e.isCoating = isCoating;
        e.isMaterial = isMaterial;
        e.isSpecialFixed = isSpecialFixed;
        e.info.structSize = sizeof(ArenaUiItemInfo);
        e.info.itemId = itemId;
        e.info.itemType = mType;
        e.info.subType = subType;
        e.info.pouchType = static_cast<std::uint8_t>(pouchType);
        e.info.carryLimit = carryLimit;
        e.info.barUsable = barUsable ? 1U : 0U;
        e.info.itemFlags = mFlags;
        e.info.ammoTableIndex = ammoIdx;
        std::memcpy(e.info.name, nameBuf, sizeof(e.info.name));

        g_cache.itemIndexById[itemId] = static_cast<std::int32_t>(list.size());
        list.push_back(e);
    }

    if (list.empty()) return false;
    g_cache.allItems = std::move(list);
    g_cache.itemsBuilt = true;
    g_cache.itemsMainPlPrimed = (mainPl != 0U);
    return true;
}

bool EnsureRecipesCacheLocked(std::uintptr_t exeBase) {
    if (g_cache.recipesBuilt) return true;
    if (!RdPtr(exeBase + kRvaPRecipeDataList)) return false;

    const auto getCount = reinterpret_cast<std::uint32_t(__fastcall*)()>(exeBase + kRvaFnGetRecipeCount);
    const auto getRecipe = reinterpret_cast<std::uintptr_t(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnGetRecipeData);
    const std::uintptr_t mainPl = GetMainPlayer(exeBase);

    const std::uint32_t count = (std::min)(getCount(), 4096U);
    if (count == 0U) return false;

    std::vector<ArenaUiRecipeInfo> list;
    std::unordered_map<std::uint32_t, std::size_t> byId;
    for (std::uint32_t idx = 0U; idx < count; ++idx) {
        const std::uintptr_t p = getRecipe(idx);
        if (!p || !Readable(p, 0x18U)) continue;
        const std::uint32_t recipeId = FastRd32(p + 0x08U);
        const std::uint32_t ing1 = FastRd32(p + 0x0CU);
        const std::uint32_t ing2 = FastRd32(p + 0x10U);
        const std::uint32_t resId = FastRd32(p + 0x14U);
        if (ing1 == 0U || resId == 0U) continue;

        char nameBuf[128] = {};
        SafeGetItemName(exeBase, mainPl, resId, nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiRecipeInfo info{};
        info.structSize = sizeof(ArenaUiRecipeInfo);
        info.recipeId = recipeId;
        info.ingredient1ItemId = ing1;
        info.ingredient2ItemId = ing2;
        info.resultItemId = resId;
        std::memcpy(info.resultName, nameBuf, sizeof(info.resultName));

        byId.emplace(recipeId, list.size());
        list.push_back(info);
    }

    if (list.empty()) return false;
    g_cache.recipes = std::move(list);
    g_cache.recipeById = std::move(byId);
    g_cache.recipesBuilt = true;
    return true;
}

bool EnsureBowgunModsCacheLocked(std::uintptr_t exeBase) {
    if (g_cache.bowgunModsBuilt) return true;
    const auto getModCost = reinterpret_cast<std::uint32_t(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnGetBowgunModCost);
    const auto getModName = reinterpret_cast<const char*(__fastcall*)(std::int32_t)>(exeBase + kRvaFnGetBowgunModName);

    std::vector<ArenaUiBowgunModInfo> list;
    for (std::uint32_t m = 0U; m < ARENA_UI_BOWGUN_MOD_COUNT; ++m) {
        char nameBuf[128] = {};
        SafeCopyCString(getModName(static_cast<std::int32_t>(m)), nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiBowgunModInfo info{};
        info.structSize = sizeof(ArenaUiBowgunModInfo);
        info.modId = m;
        info.slotCost = getModCost(m);
        info.allowHbg = (m != 7U && m != 10U) ? 1U : 0U;
        info.allowLbg = (m != 5U && m != 6U && m != 9U) ? 1U : 0U;
        info.maxStack = (m <= 5U || m == 7U) ? 4U : 1U;
        std::memcpy(info.name, nameBuf, sizeof(info.name));
        list.push_back(info);
    }

    if (list.empty()) return false;
    g_cache.bowgunMods = std::move(list);
    g_cache.bowgunModsBuilt = true;
    return true;
}

bool EnsureSkillsCacheLocked(std::uintptr_t exeBase) {
    if (g_cache.skillsBuilt) return true;
    if (!RdPtr(exeBase + kRvaPSkillNameGmd)) return false;

    const std::uintptr_t skList = RdPtr(exeBase + kRvaPSkillDataList);
    const std::uintptr_t skLvList = RdPtr(exeBase + kRvaPSkillLevelDataList);
    std::uint32_t skCnt = 0U, lvCnt = 0U;
    std::uintptr_t skArr = 0U, lvArr = 0U;
    if (!ReadGenericList(skList, skCnt, skArr) || !ReadGenericList(skLvList, lvCnt, lvArr)) {
        return false;
    }

    std::vector<std::uint8_t> maxLvById(skCnt + 1U, 0U);
    for (std::uint32_t i = 0U; i < lvCnt; ++i) {
        const std::uintptr_t p = FastRdPtr(lvArr + static_cast<std::uintptr_t>(i) * 8U);
        if (!p || !Readable(p, 0x0CU)) continue;
        const std::uint16_t sid = FastRd16(p + 0x08U);
        const std::uint8_t lv = FastRd8(p + 0x0AU);
        if (sid < maxLvById.size() && lv > maxLvById[sid]) {
            maxLvById[sid] = lv;
        }
    }

    const auto getSkillName = reinterpret_cast<const char*(__fastcall*)(std::int32_t)>(exeBase + kRvaFnGetSkillName);
    std::vector<ArenaUiSkillInfo> list;
    std::unordered_map<std::uint32_t, std::size_t> byId;

    for (std::uint32_t sid = 1U; sid < skCnt; ++sid) {
        const std::uintptr_t p = FastRdPtr(skArr + static_cast<std::uintptr_t>(sid) * 8U);
        if (!p || !Readable(p, 0x0CU)) continue;

        char nameBuf[128] = {};
        SafeCopyCString(getSkillName(static_cast<std::int32_t>(sid)), nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiSkillInfo info{};
        info.structSize = sizeof(ArenaUiSkillInfo);
        info.skillId = sid;
        info.maxLevel = maxLvById[sid];
        info.isSetBonus = (FastRd8(p + 0x08U) != 0U) ? 1U : 0U; // rSkillData +0x08 != 0 for set bonus skills (0x141979930)
        info.iconColor = FastRd8(p + 0x09U);
        std::memcpy(info.name, nameBuf, sizeof(info.name));

        byId.emplace(sid, list.size());
        list.push_back(info);
    }

    if (list.empty()) return false;
    g_cache.skills = std::move(list);
    g_cache.skillById = std::move(byId);
    g_cache.skillsBuilt = true;
    return true;
}

bool EnsureLayeredArmorsCacheLocked(std::uintptr_t exeBase) {
    if (g_cache.layeredBuilt) return true;
    if (!RdPtr(exeBase + kRvaPResidentData) || !RdPtr(exeBase + kRvaPLayeredNameGmd)) return false;

    const auto getLayeredSet = reinterpret_cast<std::uintptr_t(__fastcall*)(std::int32_t)>(
        exeBase + kRvaFnGetLayeredSet);
    const auto getLayeredName = reinterpret_cast<const char*(__fastcall*)(std::uint32_t)>(
        exeBase + kRvaFnGetLayeredSetName);

    std::vector<ArenaUiLayeredArmorInfo> list;
    for (std::uint32_t id = 0U; id < 0x2F0U; ++id) {
        const std::uintptr_t res = getLayeredSet(static_cast<std::int32_t>(id));
        if (!res || !Readable(res + 0x18U, 5U * 8U)) continue;

        std::uint8_t slotMask = 0U;
        std::uint8_t genderMask = 3U;
        bool hasMaleOnly = false;
        bool hasFemaleOnly = false;
        for (std::uint32_t slot = 0U; slot < 5U; ++slot) {
            const std::uintptr_t armPtr = FastRdPtr(res + 0x18U + static_cast<std::uintptr_t>(slot) * 8U);
            if (!armPtr || !Readable(armPtr, 0x2CU)) continue;
            slotMask |= static_cast<std::uint8_t>(1U << slot);
            const std::uint32_t g = FastRd32(armPtr + 0x28U);
            if (g == 1U) hasMaleOnly = true;
            else if (g == 2U) hasFemaleOnly = true;
        }
        if (slotMask == 0U) continue;
        if (hasMaleOnly && !hasFemaleOnly) genderMask = 1U;
        else if (hasFemaleOnly && !hasMaleOnly) genderMask = 2U;

        char nameBuf[128] = {};
        SafeCopyCString(getLayeredName(id), nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiLayeredArmorInfo info{};
        info.structSize = sizeof(ArenaUiLayeredArmorInfo);
        info.layeredId = id;
        info.slotMask = slotMask;
        info.genderMask = genderMask;
        std::memcpy(info.name, nameBuf, sizeof(info.name));
        list.push_back(info);
    }

    if (list.empty()) return false;
    g_cache.layeredArmors = std::move(list);
    g_cache.layeredBuilt = true;
    return true;
}

bool EnsurePendantsCacheLocked(std::uintptr_t exeBase) {
    if (g_cache.pendantsBuilt) return true;
    if (!RdPtr(exeBase + kRvaPPendantNameGmd)) return false;

    const std::uintptr_t pList = RdPtr(exeBase + kRvaPPendantDataList);
    std::uint32_t count = 0U;
    std::uintptr_t arr = 0U;
    if (!ReadGenericList(pList, count, arr)) return false;

    const auto getPendantName = reinterpret_cast<const char*(__fastcall*)(std::uint32_t)>(
        exeBase + kRvaFnGetPendantName);

    std::vector<ArenaUiPendantInfo> list;
    for (std::uint32_t id = 0U; id < count; ++id) {
        const std::uintptr_t p = FastRdPtr(arr + static_cast<std::uintptr_t>(id) * 8U);
        if (!p || !Readable(p, 0x24U)) continue;

        char nameBuf[128] = {};
        SafeCopyCString(getPendantName(id), nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiPendantInfo info{};
        info.structSize = sizeof(ArenaUiPendantInfo);
        info.pendantId = id;
        std::memcpy(info.name, nameBuf, sizeof(info.name));
        list.push_back(info);
    }

    if (list.empty()) return false;
    g_cache.pendants = std::move(list);
    g_cache.pendantsBuilt = true;
    return true;
}

bool EnsureWeaponLayeredCacheLocked(std::uintptr_t exeBase, std::uint32_t wpType) {
    if (wpType >= 14U) return false;
    if (g_cache.wpLayeredBuilt[wpType]) return true;

    const auto getCount = reinterpret_cast<std::uint32_t(__fastcall*)(std::uint32_t)>(
        exeBase + kRvaFnGetWeaponLayeredCount);
    const auto getName = reinterpret_cast<const char*(__fastcall*)(std::uint32_t, std::uint32_t)>(
        exeBase + kRvaFnGetWeaponLayeredName);
    const auto getBase = reinterpret_cast<std::int32_t(__fastcall*)(std::uint32_t, std::uint32_t)>(
        exeBase + kRvaFnGetWeaponLayeredBase);
    const auto getParts = reinterpret_cast<std::int32_t(__fastcall*)(std::uint32_t, std::uint32_t)>(
        exeBase + kRvaFnGetWeaponLayeredParts);

    const std::uint32_t count = (std::min)(getCount(wpType), 4096U);
    if (count == 0U) return false;

    std::vector<ArenaUiWeaponLayeredInfo> list;
    for (std::uint32_t id = 0U; id < count; ++id) {
        const std::int32_t baseModel = getBase(wpType, id);
        const std::int32_t partsModel = getParts(wpType, id);
        if (baseModel < 0 && partsModel < 0) continue;

        char nameBuf[128] = {};
        SafeCopyCString(getName(wpType, id), nameBuf, sizeof(nameBuf));
        if (IsDummyGameName(nameBuf)) continue;

        ArenaUiWeaponLayeredInfo info{};
        info.structSize = sizeof(ArenaUiWeaponLayeredInfo);
        info.wpType = wpType;
        info.layeredId = static_cast<std::int32_t>(id);
        info.baseModelId = baseModel;
        info.partsModelId = partsModel;
        std::memcpy(info.name, nameBuf, sizeof(info.name));
        list.push_back(info);
    }

    if (list.empty()) return false;
    g_cache.wpLayered[wpType] = std::move(list);
    g_cache.wpLayeredBuilt[wpType] = true;
    return true;
}

bool CheckMushroomancerUsable(std::uintptr_t exeBase, std::uintptr_t mainPl, std::uint32_t itemId, bool defaultUsable) {
    if (!mainPl) return defaultUsable;
    if (itemId == 0x2AU || itemId == 0x2BU || itemId == 0x2DU || itemId == 0x2FU || itemId == 0x30U) {
        const auto getUseAct = reinterpret_cast<std::uint32_t(__fastcall*)(std::uintptr_t, std::int32_t)>(
            exeBase + kRvaFnGetItemUseAction);
        return getUseAct(mainPl, static_cast<std::int32_t>(itemId)) != 0xFFFFFFFFU;
    }
    return defaultUsable;
}

void ComputeEffectiveWeaponSlotLevels(std::uintptr_t exeBase, const ArenaUiCustomEquip& eq,
                                      const std::uint8_t baseSlots[3], std::uint8_t outSlots[3]) {
    // Replicates FUN_1416B6EA0 effective decoration slot calculation
    std::uint32_t slotAug = 0U;
    for (int i = 0; i < 3; ++i) {
        if (eq.specialUpgrades[i] == 4U) ++slotAug;
    }
    if (eq.decoSlotAug != 0U) {
        slotAug = eq.decoSlotAug;
    }
    slotAug = (std::min)(slotAug, 4U);

    std::uint32_t safiSlot = 0U;
    if ((eq.flags & ARENA_UI_EQUIP_HAS_SAFI_AWAKEN) != 0U) {
        const std::uintptr_t awakeTypeList = RdPtr(exeBase + kRvaPSafiAwakeType);
        const std::uintptr_t awakeValList = RdPtr(exeBase + kRvaPSafiAwakeVal);
        if (awakeTypeList && awakeValList && eq.wpType < 14U) {
            for (int i = 0; i < 6; ++i) {
                const std::uint32_t awId = eq.safiAwaken[i];
                if (awId == 0U) continue;
                const std::uintptr_t te = ReadGenericElement(awakeTypeList, awId);
                if (te && Readable(te + 0x0CU, 4U) && FastRd32(te + 0x0CU) == 5U) {
                    const std::uintptr_t ve = ReadGenericElement(awakeValList, awId);
                    const std::uintptr_t valOff = 0x0AU + static_cast<std::uintptr_t>(eq.wpType) * 2U;
                    if (ve && Readable(ve + valOff, 2U)) {
                        safiSlot = (std::min)(static_cast<std::uint32_t>(FastRd16(ve + valOff)), 4U);
                    }
                }
            }
        }
    }

    for (std::uint32_t s = 0U; s < 3U; ++s) {
        if (baseSlots[s] != 0U) {
            outSlots[s] = baseSlots[s];
            continue;
        }
        const bool prevZero = (s > 0U && baseSlots[s - 1U] == 0U);
        if (slotAug == 0U) {
            outSlots[s] = (prevZero || safiSlot == 0U) ? 0U : static_cast<std::uint8_t>(safiSlot);
        } else if (!prevZero) {
            outSlots[s] = static_cast<std::uint8_t>(slotAug);
        } else {
            outSlots[s] = static_cast<std::uint8_t>(safiSlot);
        }
    }
}

bool LookupDecoSlotLevelCachedLocked(std::int32_t rawId, bool isJewelId, std::uint32_t& outSlotLv) {
    outSlotLv = 0U;
    if (rawId == 0 || rawId == -1) return true;
    if (rawId < 0) return false;
    if (isJewelId) {
        const auto it = g_cache.decoByJewelId.find(rawId);
        if (it == g_cache.decoByJewelId.end()) return false;
        outSlotLv = g_cache.decos[it->second].slotLevel;
        return true;
    }
    const auto it = g_cache.decoByItemId.find(static_cast<std::uint32_t>(rawId));
    if (it == g_cache.decoByItemId.end()) return false;
    outSlotLv = g_cache.decos[it->second].slotLevel;
    return true;
}

bool IsBowgunModAllowedOnWeapon(std::uint32_t modId, std::uint32_t wpType, std::uint16_t wpEquipId,
                                std::uint8_t specialAmmo, const std::uint32_t modCounts[ARENA_UI_BOWGUN_MOD_COUNT]) {
    if (modId >= ARENA_UI_BOWGUN_MOD_COUNT) return false;
    const bool isStormslinger = (wpType == 13U && wpEquipId == 0xEFU);
    if (modId == 5U || modId == 6U || modId == 9U) {
        if (wpType == 13U) return false;
    }
    if (modId == 7U || modId == 10U) {
        if (wpType == 12U) return false;
    }
    if (modId == 8U) {
        if (wpType == 13U && !isStormslinger) return false;
        if (wpType == 12U && specialAmmo != 1U) return false;
    }
    if (modId == 9U) {
        if (wpType == 12U && specialAmmo != 2U) return false;
    }
    if (modId == 11U && modCounts[12] > 0U) return false;
    if (modId == 12U && modCounts[11] > 0U) return false;
    if (isStormslinger && modId == 8U && modCounts[10] > 0U) return false;
    if (isStormslinger && modId == 10U && modCounts[8] > 0U) return false;

    const std::uint32_t maxStack = (modId <= 5U || modId == 7U) ? 4U : 1U;
    if (modCounts[modId] >= maxStack) return false;
    return true;
}

bool IsBarSpecialToken(std::uint32_t tok) {
    return tok == ARENA_UI_BAR_TOKEN_MANTLE_1 ||
           tok == ARENA_UI_BAR_TOKEN_MANTLE_2 ||
           tok == ARENA_UI_BAR_TOKEN_PALICO_1 ||
           tok == ARENA_UI_BAR_TOKEN_PALICO_2 ||
           tok == ARENA_UI_BAR_TOKEN_PALICO_3;
}

std::uint64_t SplitMix64(std::uint64_t& state) {
    state += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

std::uint32_t RngBounded(std::uint64_t& state, std::uint32_t bound) {
    if (bound <= 1U) return 0U;
    return static_cast<std::uint32_t>(SplitMix64(state) % bound);
}

} // namespace

bool QueryPlayerGender(std::uintptr_t exeBase, std::uint32_t* outGender) {
    if (!exeBase || !outGender) return false;
    const std::uintptr_t save = GetActiveSave(exeBase);
    if (!save || !Readable(save + kSaveOffPlayerGender, sizeof(std::uint32_t))) {
        return false;
    }
    *outGender = (FastRd32(save + kSaveOffPlayerGender) != 0U) ? 1U : 0U;
    return true;
}

std::uint32_t QueryWeaponsCatalog(std::uintptr_t exeBase, std::uint32_t wpType,
                                  ArenaUiWeaponInfo* outBuf, std::uint32_t capacity) {
    if (!exeBase || wpType >= 14U) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureWeaponsCacheLocked(exeBase, wpType)) return 0U;

    const std::vector<ArenaUiWeaponInfo>& list = g_cache.weapons[wpType];
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        std::memcpy(outBuf, list.data(), static_cast<std::size_t>(copyCnt) * sizeof(ArenaUiWeaponInfo));
    }
    return static_cast<std::uint32_t>(list.size());
}

std::uint32_t QueryArmorsCatalog(std::uintptr_t exeBase, std::uint32_t equipSlot,
                                 std::uint32_t filterFlags,
                                 ArenaUiArmorInfo* outBuf, std::uint32_t capacity) {
    if (!exeBase || equipSlot >= 6U) return 0U;

    std::uint32_t playerGender = 0U;
    const bool haveGender = QueryPlayerGender(exeBase, &playerGender);
    const bool checkGender = (filterFlags & ARENA_UI_ARMOR_FILTER_MATCH_PLAYER_GENDER) != 0U && haveGender;
    const bool exclFullSets = (filterFlags & ARENA_UI_ARMOR_FILTER_EXCLUDE_FULL_SETS) != 0U;
    const bool realOnly = (filterFlags & ARENA_UI_ARMOR_FILTER_REAL_ONLY) != 0U;

    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureArmorsCacheLocked(exeBase, equipSlot)) return 0U;

    std::uint32_t found = 0U;
    for (const CachedArmorRow& row : g_cache.armors[equipSlot]) {
        if (realOnly && !row.isRealName) continue;
        if (exclFullSets && row.info.armorType == 1U) continue;
        if (checkGender && equipSlot < 5U && !IsGenderLegal(row.info.genderMask, playerGender)) continue;
        if (outBuf && found < capacity) {
            outBuf[found] = row.info;
        }
        ++found;
    }
    return found;
}

std::uint32_t QueryKinsectsCatalog(std::uintptr_t exeBase, ArenaUiKinsectInfo* outBuf,
                                   std::uint32_t capacity) {
    if (!exeBase) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureKinsectsCacheLocked(exeBase)) return 0U;

    const std::vector<ArenaUiKinsectInfo>& list = g_cache.kinsects;
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        std::memcpy(outBuf, list.data(), static_cast<std::size_t>(copyCnt) * sizeof(ArenaUiKinsectInfo));
    }
    return static_cast<std::uint32_t>(list.size());
}

std::uint32_t QueryMantlesCatalog(std::uintptr_t exeBase, ArenaUiMantleInfo* outBuf,
                                  std::uint32_t capacity) {
    if (!exeBase) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureMantlesCacheLocked(exeBase)) return 0U;

    const auto isUpgraded = reinterpret_cast<bool(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnIsMantleUpgraded);
    const std::vector<ArenaUiMantleInfo>& list = g_cache.mantles;
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        for (std::uint32_t i = 0U; i < copyCnt; ++i) {
            outBuf[i] = list[i];
            outBuf[i].isPlayerUpgraded = isUpgraded(outBuf[i].toolId) ? 1U : 0U;
        }
    }
    return static_cast<std::uint32_t>(list.size());
}

std::uint32_t QueryDecorationsCatalog(std::uintptr_t exeBase, ArenaUiDecoInfo* outBuf,
                                      std::uint32_t capacity) {
    if (!exeBase) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureDecosCacheLocked(exeBase)) return 0U;

    const std::vector<ArenaUiDecoInfo>& list = g_cache.decos;
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        std::memcpy(outBuf, list.data(), static_cast<std::size_t>(copyCnt) * sizeof(ArenaUiDecoInfo));
    }
    return static_cast<std::uint32_t>(list.size());
}

std::uint32_t QueryItemsCatalog(std::uintptr_t exeBase, std::uint32_t filterFlags,
                                ArenaUiItemInfo* outBuf, std::uint32_t capacity) {
    if (!exeBase || filterFlags == 0U) return 0U;
    const std::uintptr_t mainPl = GetMainPlayer(exeBase);

    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureItemsCacheLocked(exeBase)) return 0U;

    std::uint32_t found = 0U;
    for (const CachedItemEntry& e : g_cache.allItems) {
        if (!e.isRealName) continue;
        const bool usableNow = CheckMushroomancerUsable(exeBase, mainPl, e.info.itemId, e.info.barUsable != 0U);
        bool matched = false;
        if ((filterFlags & ARENA_UI_ITEM_FILTER_CONSUMABLES) != 0U && e.isConsumable) {
            if ((filterFlags & ARENA_UI_ITEM_FILTER_BAR_USABLE_ONLY) == 0U || usableNow) {
                matched = true;
            }
        }
        if ((filterFlags & ARENA_UI_ITEM_FILTER_BOWGUN_AMMO) != 0U && e.isBgAmmo) matched = true;
        if ((filterFlags & ARENA_UI_ITEM_FILTER_BOW_COATINGS) != 0U && e.isCoating) matched = true;
        if ((filterFlags & ARENA_UI_ITEM_FILTER_MATERIALS) != 0U && e.isMaterial) matched = true;
        if ((filterFlags & ARENA_UI_ITEM_FILTER_SPECIAL_FIXED) != 0U && e.isSpecialFixed) matched = true;
        if (!matched) continue;

        if (outBuf && found < capacity) {
            outBuf[found] = e.info;
            outBuf[found].barUsable = usableNow ? 1U : 0U;
        }
        ++found;
    }
    return found;
}

std::uint32_t QueryCraftRecipesCatalog(std::uintptr_t exeBase, ArenaUiRecipeInfo* outBuf,
                                       std::uint32_t capacity) {
    if (!exeBase) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureRecipesCacheLocked(exeBase)) return 0U;

    const std::vector<ArenaUiRecipeInfo>& list = g_cache.recipes;
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        std::memcpy(outBuf, list.data(), static_cast<std::size_t>(copyCnt) * sizeof(ArenaUiRecipeInfo));
    }
    return static_cast<std::uint32_t>(list.size());
}

std::uint32_t QueryBowgunModsCatalog(std::uintptr_t exeBase, ArenaUiBowgunModInfo* outBuf,
                                     std::uint32_t capacity) {
    if (!exeBase) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureBowgunModsCacheLocked(exeBase)) return 0U;

    const std::vector<ArenaUiBowgunModInfo>& list = g_cache.bowgunMods;
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        std::memcpy(outBuf, list.data(), static_cast<std::size_t>(copyCnt) * sizeof(ArenaUiBowgunModInfo));
    }
    return static_cast<std::uint32_t>(list.size());
}

std::uint32_t QuerySkillsCatalog(std::uintptr_t exeBase, ArenaUiSkillInfo* outBuf,
                                 std::uint32_t capacity) {
    if (!exeBase) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureSkillsCacheLocked(exeBase)) return 0U;

    const std::vector<ArenaUiSkillInfo>& list = g_cache.skills;
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        std::memcpy(outBuf, list.data(), static_cast<std::size_t>(copyCnt) * sizeof(ArenaUiSkillInfo));
    }
    return static_cast<std::uint32_t>(list.size());
}

std::uint32_t QueryLayeredArmorsCatalog(std::uintptr_t exeBase, std::uint32_t filterFlags,
                                        ArenaUiLayeredArmorInfo* outBuf, std::uint32_t capacity) {
    if (!exeBase) return 0U;

    std::uint32_t playerGender = 0U;
    const bool haveGender = QueryPlayerGender(exeBase, &playerGender);
    const bool checkGender = (filterFlags & ARENA_UI_ARMOR_FILTER_MATCH_PLAYER_GENDER) != 0U && haveGender;

    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureLayeredArmorsCacheLocked(exeBase)) return 0U;

    std::uint32_t found = 0U;
    for (const ArenaUiLayeredArmorInfo& lay : g_cache.layeredArmors) {
        if (checkGender && !IsGenderLegal(lay.genderMask, playerGender)) continue;
        if (outBuf && found < capacity) {
            outBuf[found] = lay;
        }
        ++found;
    }
    return found;
}

std::uint32_t QueryPendantsCatalog(std::uintptr_t exeBase, ArenaUiPendantInfo* outBuf,
                                   std::uint32_t capacity) {
    if (!exeBase) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsurePendantsCacheLocked(exeBase)) return 0U;

    const std::vector<ArenaUiPendantInfo>& list = g_cache.pendants;
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        std::memcpy(outBuf, list.data(), static_cast<std::size_t>(copyCnt) * sizeof(ArenaUiPendantInfo));
    }
    return static_cast<std::uint32_t>(list.size());
}

std::uint32_t QueryWeaponLayeredCatalog(std::uintptr_t exeBase, std::uint32_t wpType,
                                        ArenaUiWeaponLayeredInfo* outBuf, std::uint32_t capacity) {
    if (!exeBase || wpType >= 14U) return 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureWeaponLayeredCacheLocked(exeBase, wpType)) return 0U;

    const std::vector<ArenaUiWeaponLayeredInfo>& list = g_cache.wpLayered[wpType];
    if (outBuf && capacity > 0U) {
        const std::uint32_t copyCnt = (std::min)(capacity, static_cast<std::uint32_t>(list.size()));
        std::memcpy(outBuf, list.data(), static_cast<std::size_t>(copyCnt) * sizeof(ArenaUiWeaponLayeredInfo));
    }
    return static_cast<std::uint32_t>(list.size());
}

bool GetWeaponInfoById(std::uintptr_t exeBase, std::uint32_t wpType, std::uint32_t wpId,
                       ArenaUiWeaponInfo* outInfo) {
    if (!exeBase || wpType >= 14U || !outInfo || outInfo->structSize < sizeof(ArenaUiWeaponInfo)) return false;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureWeaponsCacheLocked(exeBase, wpType)) return false;

    const auto it = g_cache.weaponById[wpType].find(wpId);
    if (it == g_cache.weaponById[wpType].end()) return false;
    *outInfo = g_cache.weapons[wpType][it->second];
    return true;
}

bool GetArmorInfoById(std::uintptr_t exeBase, std::uint32_t equipSlot, std::uint32_t armorId,
                      ArenaUiArmorInfo* outInfo) {
    if (!exeBase || equipSlot >= 6U || !outInfo || outInfo->structSize < sizeof(ArenaUiArmorInfo)) return false;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureArmorsCacheLocked(exeBase, equipSlot)) return false;

    const auto it = g_cache.armorById[equipSlot].find(armorId);
    if (it == g_cache.armorById[equipSlot].end()) return false;
    *outInfo = g_cache.armors[equipSlot][it->second].info;
    return true;
}

bool GetItemInfoById(std::uintptr_t exeBase, std::uint32_t itemId, ArenaUiItemInfo* outInfo) {
    if (!exeBase || itemId == 0U || itemId > kMaxItemId || !outInfo || outInfo->structSize < sizeof(ArenaUiItemInfo)) {
        return false;
    }
    const std::uintptr_t mainPl = GetMainPlayer(exeBase);
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureItemsCacheLocked(exeBase)) return false;

    const std::int32_t idx = g_cache.itemIndexById[itemId];
    if (idx < 0 || static_cast<std::size_t>(idx) >= g_cache.allItems.size()) return false;
    const CachedItemEntry& e = g_cache.allItems[static_cast<std::size_t>(idx)];
    if (!e.isRealName) return false;
    *outInfo = e.info;
    outInfo->barUsable = CheckMushroomancerUsable(exeBase, mainPl, itemId, e.info.barUsable != 0U) ? 1U : 0U;
    return true;
}

bool GetDecoInfoById(std::uintptr_t exeBase, std::int32_t id, bool isJewelId, ArenaUiDecoInfo* outInfo) {
    if (!exeBase || id < 0 || !outInfo || outInfo->structSize < sizeof(ArenaUiDecoInfo)) return false;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureDecosCacheLocked(exeBase)) return false;

    if (isJewelId) {
        const auto it = g_cache.decoByJewelId.find(id);
        if (it == g_cache.decoByJewelId.end()) return false;
        *outInfo = g_cache.decos[it->second];
        return true;
    }
    const auto it = g_cache.decoByItemId.find(static_cast<std::uint32_t>(id));
    if (it == g_cache.decoByItemId.end()) return false;
    *outInfo = g_cache.decos[it->second];
    return true;
}

bool GetSkillInfoById(std::uintptr_t exeBase, std::uint32_t skillId, ArenaUiSkillInfo* outInfo) {
    if (!exeBase || skillId == 0U || !outInfo || outInfo->structSize < sizeof(ArenaUiSkillInfo)) return false;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    if (!EnsureSkillsCacheLocked(exeBase)) return false;

    const auto it = g_cache.skillById.find(skillId);
    if (it == g_cache.skillById.end()) return false;
    *outInfo = g_cache.skills[it->second];
    return true;
}

bool ValidateAndSanitizeEquip(std::uintptr_t exeBase, const ArenaUiCustomEquip* inEquip,
                              ArenaUiCustomEquip* outSanitized, std::uint32_t validateFlags,
                              std::uint32_t* outIssueMask) {
    if (outIssueMask) *outIssueMask = ARENA_UI_EQ_ISSUE_NONE;
    if (!exeBase || !inEquip || inEquip->structSize < sizeof(ArenaUiCustomEquip)) {
        if (outIssueMask) *outIssueMask = ARENA_UI_EQ_ISSUE_BAD_STRUCT;
        return false;
    }

    const bool sanitize = (validateFlags & ARENA_UI_VALIDATE_SANITIZE) != 0U;
    const bool checkGender = (validateFlags & ARENA_UI_VALIDATE_CHECK_GENDER) != 0U;
    const bool useRows = (inEquip->flags & ARENA_UI_EQUIP_USE_ROW_INDICES) != 0U;
    const bool decosAreJewels = (inEquip->flags & ARENA_UI_EQUIP_DECO_ARE_JEWEL_IDS) != 0U;

    ArenaUiCustomEquip clean = *inEquip;
    clean.structSize = sizeof(ArenaUiCustomEquip);
    std::uint32_t issues = ARENA_UI_EQ_ISSUE_NONE;

    std::uint32_t playerGender = 0U;
    const bool haveGender = checkGender && QueryPlayerGender(exeBase, &playerGender);

    std::lock_guard<std::mutex> lk(g_cache.mu);

    // 1. Validate weapon via cached weapon index
    const ArenaUiWeaponInfo* wpInfo = nullptr;
    if (clean.wpType < 14U && clean.wpId >= 0 && clean.wpId < 0x141 &&
        EnsureWeaponsCacheLocked(exeBase, clean.wpType)) {
        const auto& wpMap = useRows ? g_cache.weaponByRow[clean.wpType] : g_cache.weaponById[clean.wpType];
        const auto it = wpMap.find(static_cast<std::uint32_t>(clean.wpId));
        if (it != wpMap.end()) {
            wpInfo = &g_cache.weapons[clean.wpType][it->second];
        }
    }
    if (!wpInfo || wpInfo->rawAttack == 0U) {
        issues |= ARENA_UI_EQ_ISSUE_BAD_WEAPON;
        if (outSanitized) *outSanitized = clean;
        if (outIssueMask) *outIssueMask = issues;
        return false;
    }

    // 2. Validate augment bounds (open-ended synthesis stays permissive in OpenSession)
    auto checkClamp = [&](std::uint8_t& v, std::uint8_t maxV) {
        if (v > maxV) {
            issues |= ARENA_UI_EQ_ISSUE_BAD_AUGMENT;
            v = maxV;
        }
    };
    checkClamp(clean.augExtraSlots, 3U);
    checkClamp(clean.attackAug, 4U);
    checkClamp(clean.affinityAug, 4U);
    checkClamp(clean.defenseAug, 4U);
    checkClamp(clean.decoSlotAug, 4U);
    checkClamp(clean.healthAug, 4U);
    checkClamp(clean.elementAug, 4U);

    // 3. Validate Bowgun mods using cached mod costs
    if (clean.wpType != 12U && clean.wpType != 13U) {
        for (int m = 0; m < 5; ++m) {
            if (clean.bowgunMods[m] != 0xFFFFFFFFU) {
                issues |= ARENA_UI_EQ_ISSUE_BAD_BOWGUN_MOD;
                clean.bowgunMods[m] = 0xFFFFFFFFU;
            }
        }
    } else {
        EnsureBowgunModsCacheLocked(exeBase);
        const std::uint32_t maxModSlots = wpInfo->bowgunModSlots;
        const std::uint16_t wpEquipId = static_cast<std::uint16_t>(wpInfo->wpId);

        std::uint32_t compacted[5] = {0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU};
        std::uint32_t outIdx = 0U;
        std::uint32_t usedSlots = 0U;
        std::uint32_t modCounts[ARENA_UI_BOWGUN_MOD_COUNT] = {};
        bool needsCompact = false;
        for (int m = 0; m < 5; ++m) {
            const std::uint32_t mod = clean.bowgunMods[m];
            if (mod == 0xFFFFFFFFU) {
                needsCompact = true;
                continue;
            }
            const std::uint32_t cost = (mod < g_cache.bowgunMods.size()) ? g_cache.bowgunMods[mod].slotCost : 99U;
            if (!IsBowgunModAllowedOnWeapon(mod, clean.wpType, wpEquipId, wpInfo->specialAmmo, modCounts) ||
                usedSlots + cost > maxModSlots || outIdx >= 5U) {
                issues |= ARENA_UI_EQ_ISSUE_BAD_BOWGUN_MOD;
                continue;
            }
            if (needsCompact) {
                issues |= ARENA_UI_EQ_ISSUE_BAD_BOWGUN_MOD;
            }
            compacted[outIdx++] = mod;
            usedSlots += cost;
            ++modCounts[mod];
        }
        std::memcpy(clean.bowgunMods, compacted, sizeof(compacted));
    }

    // 4. Validate Kinsect via cache
    if (clean.wpType != 10U) {
        if (clean.kinsectId >= 0 || clean.kinsectLvl != 0U) {
            issues |= ARENA_UI_EQ_ISSUE_BAD_KINSECT;
            clean.kinsectId = -1;
            clean.kinsectLvl = 0U;
        }
    } else {
        EnsureKinsectsCacheLocked(exeBase);
        const auto& kMap = useRows ? g_cache.kinsectByRow : g_cache.kinsectById;
        if (clean.kinsectId < 0 || kMap.find(static_cast<std::uint32_t>(clean.kinsectId)) == kMap.end()) {
            issues |= ARENA_UI_EQ_ISSUE_BAD_KINSECT;
            clean.kinsectId = 0;
        }
        if (clean.kinsectLvl > 5U) {
            issues |= ARENA_UI_EQ_ISSUE_BAD_KINSECT;
            clean.kinsectLvl = 5U;
        }
    }

    // 5. Validate Armor [0..4] and Charm [5] via cache
    std::uint8_t armorSlots[6][3] = {};
    for (std::uint32_t s = 0U; s < 6U; ++s) {
        const std::int32_t rawId = (s < 5U) ? clean.armorIds[s] : clean.charmId;
        if (rawId < 0) {
            if (s < 5U && clean.armorLevels[s] != 0U) {
                issues |= ARENA_UI_EQ_ISSUE_BAD_ARMOR_LEVEL;
                clean.armorLevels[s] = 0U;
            }
            continue;
        }
        const ArenaUiArmorInfo* armInfo = nullptr;
        if (EnsureArmorsCacheLocked(exeBase, s)) {
            const auto& aMap = useRows ? g_cache.armorByRow[s] : g_cache.armorById[s];
            const auto it = aMap.find(static_cast<std::uint32_t>(rawId));
            if (it != aMap.end()) {
                armInfo = &g_cache.armors[s][it->second].info;
            }
        }
        if (!armInfo) {
            issues |= (s < 5U) ? ARENA_UI_EQ_ISSUE_BAD_ARMOR : ARENA_UI_EQ_ISSUE_BAD_CHARM;
            if (s < 5U) {
                clean.armorIds[s] = -1;
                clean.armorLevels[s] = 0U;
            } else {
                clean.charmId = -1;
            }
            continue;
        }
        if (s < 5U && haveGender && !IsGenderLegal(armInfo->genderMask, playerGender)) {
            issues |= ARENA_UI_EQ_ISSUE_GENDER_MISMATCH;
            clean.armorIds[s] = -1;
            clean.armorLevels[s] = 0U;
            continue;
        }
        if (s < 5U && clean.armorLevels[s] > 30U) {
            issues |= ARENA_UI_EQ_ISSUE_BAD_ARMOR_LEVEL;
            clean.armorLevels[s] = 30U;
        }
        std::memcpy(armorSlots[s], armInfo->slotLevels, 3U);
    }

    // 6. Validate Mantles [0..1] via cache
    EnsureMantlesCacheLocked(exeBase);
    const auto isMantleUpg = reinterpret_cast<bool(__fastcall*)(std::uint32_t)>(exeBase + kRvaFnIsMantleUpgraded);
    std::uint8_t mantleSlots[2][3] = {};
    for (int m = 0; m < 2; ++m) {
        const std::int32_t tid = clean.mantleIds[m];
        if (tid < 0) {
            if (clean.mantleUpgraded[m] > 1 || clean.mantleUpgraded[m] < -1) {
                issues |= ARENA_UI_EQ_ISSUE_BAD_MANTLE;
                clean.mantleUpgraded[m] = -1;
            }
            continue;
        }
        const auto itM = g_cache.mantleByToolId.find(static_cast<std::uint32_t>(tid));
        if (itM == g_cache.mantleByToolId.end() || (m == 1 && tid == clean.mantleIds[0])) {
            issues |= ARENA_UI_EQ_ISSUE_BAD_MANTLE;
            clean.mantleIds[m] = -1;
            clean.mantleUpgraded[m] = -1;
            continue;
        }
        if (clean.mantleUpgraded[m] < -1 || clean.mantleUpgraded[m] > 1) {
            issues |= ARENA_UI_EQ_ISSUE_BAD_MANTLE;
            clean.mantleUpgraded[m] = -1;
        }
        const bool upg = (clean.mantleUpgraded[m] >= 0)
            ? (clean.mantleUpgraded[m] != 0)
            : isMantleUpg(static_cast<std::uint32_t>(tid));
        if (upg) {
            std::memcpy(mantleSlots[m], g_cache.mantles[itM->second].upgradedSlots, 3U);
        }
    }

    // 7. Validate Decorations via O(1) cached hash lookups
    EnsureDecosCacheLocked(exeBase);
    std::uint8_t effWpSlots[3] = {};
    ComputeEffectiveWeaponSlotLevels(exeBase, clean, wpInfo->slotLevels, effWpSlots);

    auto checkDecoArray = [&](std::int32_t decos[3], const std::uint8_t effSlots[3], bool pieceEquipped) {
        for (int d = 0; d < 3; ++d) {
            const std::int32_t raw = decos[d];
            if (raw == 0 || raw == -1) {
                decos[d] = 0;
                continue;
            }
            if (!pieceEquipped) {
                issues |= ARENA_UI_EQ_ISSUE_DECO_SLOT_OVERFLOW;
                decos[d] = 0;
                continue;
            }
            std::uint32_t reqLv = 0U;
            if (!LookupDecoSlotLevelCachedLocked(raw, decosAreJewels, reqLv)) {
                issues |= ARENA_UI_EQ_ISSUE_BAD_DECO_ID;
                decos[d] = 0;
                continue;
            }
            if (reqLv > effSlots[d]) {
                issues |= ARENA_UI_EQ_ISSUE_DECO_SLOT_OVERFLOW;
                decos[d] = 0;
            }
        }
    };

    checkDecoArray(clean.weaponDecos, effWpSlots, true);
    for (int s = 0; s < 6; ++s) {
        const bool equipped = (s < 5) ? (clean.armorIds[s] >= 0) : (clean.charmId >= 0);
        checkDecoArray(clean.armorDecos[s], armorSlots[s], equipped);
    }
    for (int m = 0; m < 2; ++m) {
        checkDecoArray(clean.mantleDecos[m], mantleSlots[m], clean.mantleIds[m] >= 0);
    }

    if (outSanitized) {
        *outSanitized = sanitize ? clean : *inEquip;
        outSanitized->structSize = sizeof(ArenaUiCustomEquip);
    }
    if (outIssueMask) *outIssueMask = issues;
    return sanitize ? ((issues & (ARENA_UI_EQ_ISSUE_BAD_STRUCT | ARENA_UI_EQ_ISSUE_BAD_WEAPON)) == 0U)
                    : (issues == ARENA_UI_EQ_ISSUE_NONE);
}

bool ValidateAndSanitizeItems(std::uintptr_t exeBase, const ArenaUiCustomItems* inItems,
                              ArenaUiCustomItems* outSanitized, std::uint32_t validateFlags,
                              std::uint32_t* outIssueMask) {
    if (outIssueMask) *outIssueMask = ARENA_UI_IT_ISSUE_NONE;
    if (!exeBase || !inItems || inItems->structSize < sizeof(ArenaUiCustomItems)) {
        if (outIssueMask) *outIssueMask = ARENA_UI_IT_ISSUE_BAD_STRUCT;
        return false;
    }

    const bool sanitize = (validateFlags & ARENA_UI_VALIDATE_SANITIZE) != 0U;
    std::lock_guard<std::mutex> lk(g_cache.mu);
    EnsureItemsCacheLocked(exeBase);
    EnsureRecipesCacheLocked(exeBase);
    EnsureMantlesCacheLocked(exeBase);

    auto getCachedItem = [&](std::uint32_t itemId) -> const CachedItemEntry* {
        if (itemId == 0U || itemId > kMaxItemId) return nullptr;
        const std::int32_t idx = g_cache.itemIndexById[itemId];
        if (idx < 0 || static_cast<std::size_t>(idx) >= g_cache.allItems.size()) return nullptr;
        return &g_cache.allItems[static_cast<std::size_t>(idx)];
    };

    ArenaUiCustomItems clean = *inItems;
    clean.structSize = sizeof(ArenaUiCustomItems);
    std::uint32_t issues = ARENA_UI_IT_ISSUE_NONE;

    // 1. Validate pouch items[]
    {
        const std::uint32_t inCnt = (std::min)(clean.itemCount, ARENA_UI_MAX_POUCH_ITEMS);
        if (clean.itemCount > ARENA_UI_MAX_POUCH_ITEMS) issues |= ARENA_UI_IT_ISSUE_BAD_POUCH_ITEM;
        std::unordered_set<std::uint32_t> seen;
        ArenaUiItemEntry outList[ARENA_UI_MAX_POUCH_ITEMS] = {};
        std::uint32_t dst = 0U;
        for (std::uint32_t i = 0U; i < inCnt; ++i) {
            const std::uint32_t id = clean.items[i].itemId;
            std::uint32_t cnt = clean.items[i].count;
            if (id == 0U && cnt == 0U) continue;
            const CachedItemEntry* ce = getCachedItem(id);
            if (!ce || ce->info.pouchType != 0U || (ce->info.itemFlags & 0x02U) != 0U || ce->info.carryLimit == 0U) {
                issues |= ARENA_UI_IT_ISSUE_BAD_POUCH_ITEM;
                continue;
            }
            if (!seen.insert(id).second) {
                issues |= ARENA_UI_IT_ISSUE_DUPLICATE_ITEM;
                continue;
            }
            if (cnt == 0U) {
                issues |= ARENA_UI_IT_ISSUE_COUNT_CLAMPED;
                cnt = 1U;
            } else if (cnt > ce->info.carryLimit) {
                issues |= ARENA_UI_IT_ISSUE_COUNT_CLAMPED;
                cnt = ce->info.carryLimit;
            }
            outList[dst].itemId = id;
            outList[dst].count = cnt;
            ++dst;
        }
        std::memset(clean.items, 0, sizeof(clean.items));
        if (dst > 0U) std::memcpy(clean.items, outList, dst * sizeof(ArenaUiItemEntry));
        clean.itemCount = dst;
    }

    // 2. Validate pouch ammo[]
    {
        const std::uint32_t inCnt = (std::min)(clean.ammoCount, ARENA_UI_MAX_POUCH_AMMO);
        if (clean.ammoCount > ARENA_UI_MAX_POUCH_AMMO) issues |= ARENA_UI_IT_ISSUE_BAD_POUCH_AMMO;
        std::unordered_set<std::uint32_t> seen;
        ArenaUiItemEntry outList[ARENA_UI_MAX_POUCH_AMMO] = {};
        std::uint32_t dst = 0U;
        for (std::uint32_t i = 0U; i < inCnt; ++i) {
            const std::uint32_t id = clean.ammo[i].itemId;
            std::uint32_t cnt = clean.ammo[i].count;
            if (id == 0U && cnt == 0U) continue;
            const CachedItemEntry* ce = getCachedItem(id);
            if (!ce || ce->info.pouchType != 1U || ce->info.carryLimit == 0U) {
                issues |= ARENA_UI_IT_ISSUE_BAD_POUCH_AMMO;
                continue;
            }
            if (!seen.insert(id).second) {
                issues |= ARENA_UI_IT_ISSUE_DUPLICATE_ITEM;
                continue;
            }
            if (cnt == 0U) {
                issues |= ARENA_UI_IT_ISSUE_COUNT_CLAMPED;
                cnt = 1U;
            } else if (cnt > ce->info.carryLimit) {
                issues |= ARENA_UI_IT_ISSUE_COUNT_CLAMPED;
                cnt = ce->info.carryLimit;
            }
            outList[dst].itemId = id;
            outList[dst].count = cnt;
            ++dst;
        }
        std::memset(clean.ammo, 0, sizeof(clean.ammo));
        if (dst > 0U) std::memcpy(clean.ammo, outList, dst * sizeof(ArenaUiItemEntry));
        clean.ammoCount = dst;
    }

    // 3. Validate itemBarOrder[40]
    if ((clean.flags & ARENA_UI_ITEMS_HAS_ITEM_BAR) != 0U) {
        std::unordered_set<std::uint32_t> seen;
        std::uint32_t outBar[ARENA_UI_ITEM_BAR_SLOTS] = {};
        std::uint32_t dst = 0U;
        for (std::uint32_t i = 0U; i < ARENA_UI_ITEM_BAR_SLOTS; ++i) {
            const std::uint32_t v = clean.itemBarOrder[i];
            if (v == 0U) continue;
            bool valid = IsBarSpecialToken(v);
            if (!valid) {
                const CachedItemEntry* ce = getCachedItem(v);
                valid = (ce != nullptr && (ce->info.pouchType == 0U || ce->info.pouchType == 3U || ce->info.pouchType == 4U));
            }
            if (!valid || !seen.insert(v).second) {
                issues |= ARENA_UI_IT_ISSUE_BAD_ITEM_BAR;
                continue;
            }
            outBar[dst++] = v;
        }
        std::memcpy(clean.itemBarOrder, outBar, sizeof(outBar));
    }

    // 4. Validate ammoBarOrder[40]
    if ((clean.flags & ARENA_UI_ITEMS_HAS_AMMO_BAR) != 0U) {
        std::unordered_set<std::uint32_t> seen;
        std::uint32_t outBar[ARENA_UI_AMMO_BAR_SLOTS] = {};
        std::uint32_t dst = 0U;
        for (std::uint32_t i = 0U; i < ARENA_UI_AMMO_BAR_SLOTS; ++i) {
            const std::uint32_t v = clean.ammoBarOrder[i];
            if (v == 0U) continue;
            const CachedItemEntry* ce = getCachedItem(v);
            if (!ce || ce->info.pouchType != 1U || !seen.insert(v).second) {
                issues |= ARENA_UI_IT_ISSUE_BAD_AMMO_BAR;
                continue;
            }
            outBar[dst++] = v;
        }
        std::memcpy(clean.ammoBarOrder, outBar, sizeof(outBar));
    }

    // 5. Validate radialNames[4] & radialSlots[4][8]
    if ((clean.flags & ARENA_UI_ITEMS_HAS_RADIAL) != 0U) {
        for (std::uint32_t w = 0U; w < ARENA_UI_RADIAL_WHEELS; ++w) {
            clean.radialNames[w][31] = '\0';
            for (std::uint32_t s = 0U; s < ARENA_UI_RADIAL_SLOTS; ++s) {
                ArenaUiRadialSlot& sl = clean.radialSlots[w][s];
                bool valid = false;
                switch (sl.type) {
                case ARENA_UI_RADIAL_EMPTY:
                    sl.id = ARENA_UI_EMPTY_RADIAL_ID;
                    sl.b0 = 0U;
                    sl.b1 = 0U;
                    sl.param = 0U;
                    valid = true;
                    break;
                case ARENA_UI_RADIAL_USE_ITEM: {
                    const CachedItemEntry* ce = getCachedItem(sl.id);
                    valid = (ce != nullptr && (ce->info.pouchType == 0U || ce->info.pouchType == 3U));
                    break;
                }
                case ARENA_UI_RADIAL_EQUIP_AMMO: {
                    const CachedItemEntry* ce = getCachedItem(sl.id);
                    valid = (ce != nullptr && ce->info.pouchType == 1U);
                    break;
                }
                case ARENA_UI_RADIAL_USE_MANTLE:
                    valid = (g_cache.mantleByToolId.find(sl.id) != g_cache.mantleByToolId.end());
                    break;
                case ARENA_UI_RADIAL_SPECIAL_GADGET:
                case ARENA_UI_RADIAL_FIXED_ITEM:
                    valid = (getCachedItem(sl.id) != nullptr);
                    break;
                case ARENA_UI_RADIAL_CRAFT_ITEM:
                    valid = (g_cache.recipeById.find(sl.id) != g_cache.recipeById.end());
                    if (valid && sl.param > 1U) {
                        issues |= ARENA_UI_IT_ISSUE_BAD_RADIAL_SLOT;
                        sl.param = 1U;
                    }
                    break;
                case ARENA_UI_RADIAL_GESTURE:
                case ARENA_UI_RADIAL_SHOUTOUT:
                case ARENA_UI_RADIAL_STICKER:
                case ARENA_UI_RADIAL_SIGNAL:
                case ARENA_UI_RADIAL_SOS_FLARE:
                case ARENA_UI_RADIAL_IGNI:
                case ARENA_UI_RADIAL_RAIDER_RIDE:
                case ARENA_UI_RADIAL_POSE:
                    valid = true;
                    break;
                default:
                    valid = false;
                    break;
                }
                if (!valid) {
                    issues |= ARENA_UI_IT_ISSUE_BAD_RADIAL_SLOT;
                    sl.type = ARENA_UI_RADIAL_EMPTY;
                    sl.id = ARENA_UI_EMPTY_RADIAL_ID;
                    sl.b0 = 0U;
                    sl.b1 = 0U;
                    sl.param = 0U;
                }
            }
        }
    }

    // 6. Validate active wheels
    if ((clean.flags & ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS) != 0U) {
        if (clean.activePadWheel >= ARENA_UI_RADIAL_WHEELS) {
            issues |= ARENA_UI_IT_ISSUE_BAD_ACTIVE_WHEEL;
            clean.activePadWheel = 0U;
        }
        if (clean.activePcWheel >= ARENA_UI_RADIAL_WHEELS) {
            issues |= ARENA_UI_IT_ISSUE_BAD_ACTIVE_WHEEL;
            clean.activePcWheel = 0U;
        }
    }

    if (outSanitized) {
        *outSanitized = sanitize ? clean : *inItems;
        outSanitized->structSize = sizeof(ArenaUiCustomItems);
    }
    if (outIssueMask) *outIssueMask = issues;
    return sanitize ? ((issues & ARENA_UI_IT_ISSUE_BAD_STRUCT) == 0U)
                    : (issues == ARENA_UI_IT_ISSUE_NONE);
}

bool SynthesizeRandomLegalEquip(std::uintptr_t exeBase, std::uint32_t seed,
                                std::uint32_t wpTypeOrAny, std::uint32_t synthFlags,
                                ArenaUiCustomEquip* outEquip) {
    if (!exeBase || !outEquip || outEquip->structSize < sizeof(ArenaUiCustomEquip)) return false;

    std::uint64_t rng = (seed != 0U)
        ? static_cast<std::uint64_t>(seed)
        : (GetTickCount64() ^ (static_cast<std::uint64_t>(GetCurrentThreadId()) * 0x9E3779B97F4A7C15ULL));
    const bool mrOnly = (synthFlags & ARENA_UI_SYNTH_EQ_MASTER_RANK_ONLY) != 0U;
    const std::uint32_t wpType = (wpTypeOrAny < 14U) ? wpTypeOrAny : RngBounded(rng, 14U);

    // 1. Pick Weapon (cached)
    const std::uint32_t wpCountAll = QueryWeaponsCatalog(exeBase, wpType, nullptr, 0U);
    if (wpCountAll == 0U) return false;
    std::vector<ArenaUiWeaponInfo> weapons(wpCountAll);
    QueryWeaponsCatalog(exeBase, wpType, weapons.data(), wpCountAll);

    std::vector<const ArenaUiWeaponInfo*> wpPool;
    wpPool.reserve(wpCountAll);
    for (const ArenaUiWeaponInfo& w : weapons) {
        if (!mrOnly || w.rarity >= 8U) wpPool.push_back(&w);
    }
    if (wpPool.empty()) {
        for (const ArenaUiWeaponInfo& w : weapons) wpPool.push_back(&w);
    }
    const ArenaUiWeaponInfo& chosenWp = *wpPool[RngBounded(rng, static_cast<std::uint32_t>(wpPool.size()))];

    ArenaUiCustomEquip eq{};
    ArenaUi_InitCustomEquip(&eq, wpType, static_cast<std::int32_t>(chosenWp.wpId));

    // 2. Pick Armors [0..4] + Charm [5] matching player gender (cached)
    std::uint8_t armorSlotLv[6][3] = {};
    for (std::uint32_t slot = 0U; slot < 6U; ++slot) {
        const std::uint32_t nAll = QueryArmorsCatalog(exeBase, slot, ARENA_UI_ARMOR_FILTER_DEFAULT, nullptr, 0U);
        if (nAll == 0U) continue;
        std::vector<ArenaUiArmorInfo> armors(nAll);
        QueryArmorsCatalog(exeBase, slot, ARENA_UI_ARMOR_FILTER_DEFAULT, armors.data(), nAll);

        std::vector<const ArenaUiArmorInfo*> pool;
        pool.reserve(nAll);
        for (const ArenaUiArmorInfo& a : armors) {
            if (!mrOnly || slot == 5U || a.rarity >= 8U) pool.push_back(&a);
        }
        if (pool.empty()) {
            for (const ArenaUiArmorInfo& a : armors) pool.push_back(&a);
        }
        const ArenaUiArmorInfo& chosen = *pool[RngBounded(rng, static_cast<std::uint32_t>(pool.size()))];
        if (slot < 5U) {
            ArenaUi_EquipSetArmor(&eq, slot, static_cast<std::int32_t>(chosen.armorId),
                                  (chosen.rarity >= 8U) ? 10U : 4U);
        } else {
            ArenaUi_EquipSetCharm(&eq, static_cast<std::int32_t>(chosen.armorId));
        }
        armorSlotLv[slot][0] = chosen.slotLevels[0];
        armorSlotLv[slot][1] = chosen.slotLevels[1];
        armorSlotLv[slot][2] = chosen.slotLevels[2];
    }

    // 3. Pick Kinsect if Insect Glaive
    if (wpType == 10U) {
        const std::uint32_t kCnt = QueryKinsectsCatalog(exeBase, nullptr, 0U);
        if (kCnt > 0U) {
            std::vector<ArenaUiKinsectInfo> kinsects(kCnt);
            QueryKinsectsCatalog(exeBase, kinsects.data(), kCnt);
            const ArenaUiKinsectInfo& chosenKin = kinsects[RngBounded(rng, kCnt)];
            eq.kinsectId = static_cast<std::int32_t>(chosenKin.kinsectId);
            eq.kinsectLvl = RngBounded(rng, 6U);
        }
    }

    // 4. Fill Bowgun Mods if HBG/LBG
    if ((wpType == 12U || wpType == 13U) && (synthFlags & ARENA_UI_SYNTH_EQ_FILL_BOWGUN_MODS) != 0U) {
        const std::uint32_t modCap = QueryBowgunModsCatalog(exeBase, nullptr, 0U);
        std::vector<ArenaUiBowgunModInfo> mods(modCap);
        if (modCap > 0U) QueryBowgunModsCatalog(exeBase, mods.data(), modCap);

        std::uint32_t usedSlots = 0U;
        std::uint32_t modCounts[ARENA_UI_BOWGUN_MOD_COUNT] = {};
        for (std::uint32_t slotIdx = 0U; slotIdx < 5U && usedSlots < chosenWp.bowgunModSlots; ++slotIdx) {
            std::vector<const ArenaUiBowgunModInfo*> candidates;
            for (const ArenaUiBowgunModInfo& m : mods) {
                if (usedSlots + m.slotCost > chosenWp.bowgunModSlots) continue;
                if (IsBowgunModAllowedOnWeapon(m.modId, wpType, static_cast<std::uint16_t>(chosenWp.wpId),
                                               chosenWp.specialAmmo, modCounts)) {
                    candidates.push_back(&m);
                }
            }
            if (candidates.empty()) break;
            const ArenaUiBowgunModInfo& pick = *candidates[RngBounded(rng, static_cast<std::uint32_t>(candidates.size()))];
            ArenaUi_EquipSetBowgunMod(&eq, slotIdx, pick.modId);
            usedSlots += pick.slotCost;
            ++modCounts[pick.modId];
        }
    }

    // 5. Fill Mantles
    std::uint8_t mantleSlotLv[2][3] = {};
    if ((synthFlags & ARENA_UI_SYNTH_EQ_FILL_MANTLES) != 0U) {
        const std::uint32_t mCnt = QueryMantlesCatalog(exeBase, nullptr, 0U);
        if (mCnt >= 2U) {
            std::vector<ArenaUiMantleInfo> mantles(mCnt);
            QueryMantlesCatalog(exeBase, mantles.data(), mCnt);
            const std::uint32_t i0 = RngBounded(rng, mCnt);
            std::uint32_t i1 = RngBounded(rng, mCnt - 1U);
            if (i1 >= i0) ++i1;
            const int8_t upgFlag = (synthFlags & ARENA_UI_SYNTH_EQ_UPGRADED_MANTLES) != 0U ? 1 : -1;
            ArenaUi_EquipSetMantle(&eq, 0U, static_cast<std::int32_t>(mantles[i0].toolId), upgFlag);
            ArenaUi_EquipSetMantle(&eq, 1U, static_cast<std::int32_t>(mantles[i1].toolId), upgFlag);
            for (int d = 0; d < 3; ++d) {
                if (upgFlag == 1 || mantles[i0].isPlayerUpgraded) mantleSlotLv[0][d] = mantles[i0].upgradedSlots[d];
                if (upgFlag == 1 || mantles[i1].isPlayerUpgraded) mantleSlotLv[1][d] = mantles[i1].upgradedSlots[d];
            }
        }
    }

    // 6. Fill Decorations matched to slot levels
    if ((synthFlags & ARENA_UI_SYNTH_EQ_FILL_DECOS) != 0U) {
        const std::uint32_t dCnt = QueryDecorationsCatalog(exeBase, nullptr, 0U);
        if (dCnt > 0U) {
            std::vector<ArenaUiDecoInfo> decos(dCnt);
            QueryDecorationsCatalog(exeBase, decos.data(), dCnt);
            std::vector<std::uint32_t> byLevel[5];
            for (const ArenaUiDecoInfo& d : decos) {
                if (d.slotLevel >= 1U && d.slotLevel <= 4U) {
                    byLevel[d.slotLevel].push_back(d.itemId);
                }
            }
            auto pickDecoForSlot = [&](std::uint8_t slotLv) -> std::int32_t {
                if (slotLv == 0U || slotLv > 4U) return 0;
                std::vector<std::uint32_t> candidates;
                for (std::uint32_t lv = 1U; lv <= slotLv; ++lv) {
                    if (lv == slotLv || candidates.empty()) {
                        candidates.insert(candidates.end(), byLevel[lv].begin(), byLevel[lv].end());
                    }
                }
                if (candidates.empty()) return 0;
                return static_cast<std::int32_t>(candidates[RngBounded(rng, static_cast<std::uint32_t>(candidates.size()))]);
            };
            for (std::uint32_t d = 0U; d < 3U; ++d) {
                ArenaUi_EquipSetDeco(&eq, ARENA_UI_DECO_PIECE_WEAPON, d, pickDecoForSlot(chosenWp.slotLevels[d]));
            }
            for (std::uint32_t s = 0U; s < 5U; ++s) {
                for (std::uint32_t d = 0U; d < 3U; ++d) {
                    ArenaUi_EquipSetDeco(&eq, ARENA_UI_DECO_PIECE_HEAD + s, d, pickDecoForSlot(armorSlotLv[s][d]));
                }
            }
            for (std::uint32_t m = 0U; m < 2U; ++m) {
                for (std::uint32_t d = 0U; d < 3U; ++d) {
                    ArenaUi_EquipSetDeco(&eq, ARENA_UI_DECO_PIECE_MANTLE_1 + m, d, pickDecoForSlot(mantleSlotLv[m][d]));
                }
            }
        }
    }

    std::uint32_t issues = 0U;
    if (!ValidateAndSanitizeEquip(exeBase, &eq, outEquip, ARENA_UI_VALIDATE_DEFAULT, &issues)) {
        return false;
    }
    if (issues != ARENA_UI_EQ_ISSUE_NONE) {
        Logf("[SYNTH] SynthesizeRandomLegalEquip sanitized minor issues=0x%X (wpType=%u wpId=%d)",
             issues, outEquip->wpType, outEquip->wpId);
    }
    return true;
}

bool SynthesizeRandomLegalItems(std::uintptr_t exeBase, std::uint32_t seed,
                                const ArenaUiCustomEquip* optionalForEquip,
                                std::uint32_t synthFlags, ArenaUiCustomItems* outItems) {
    if (!exeBase || !outItems || outItems->structSize < sizeof(ArenaUiCustomItems)) return false;

    std::uint64_t rng = (seed != 0U)
        ? static_cast<std::uint64_t>(seed)
        : (GetTickCount64() ^ (static_cast<std::uint64_t>(GetCurrentThreadId()) * 0xBF58476D1CE4E5B9ULL));

    ArenaUiCustomItems ci{};
    ArenaUi_InitCustomItems(&ci, ARENA_UI_ITEMS_NONE);

    // Resolve optional weapon info in O(1) via GetWeaponInfoById (or scan if row index)
    ArenaUiWeaponInfo wpInfo{};
    wpInfo.structSize = sizeof(wpInfo);
    bool hasWpInfo = false;
    std::int32_t mantleIds[2] = {-1, -1};
    bool isMelee = true;
    if (optionalForEquip && optionalForEquip->wpType < 14U && optionalForEquip->wpId >= 0) {
        isMelee = (optionalForEquip->wpType < 11U);
        mantleIds[0] = optionalForEquip->mantleIds[0];
        mantleIds[1] = optionalForEquip->mantleIds[1];
        if ((optionalForEquip->flags & ARENA_UI_EQUIP_USE_ROW_INDICES) != 0U) {
            const std::uint32_t wpCnt = QueryWeaponsCatalog(exeBase, optionalForEquip->wpType, nullptr, 0U);
            if (wpCnt > 0U) {
                std::vector<ArenaUiWeaponInfo> wps(wpCnt);
                QueryWeaponsCatalog(exeBase, optionalForEquip->wpType, wps.data(), wpCnt);
                for (const ArenaUiWeaponInfo& w : wps) {
                    if (w.tableRow == static_cast<std::uint32_t>(optionalForEquip->wpId)) {
                        wpInfo = w;
                        hasWpInfo = true;
                        break;
                    }
                }
            }
        } else {
            hasWpInfo = GetWeaponInfoById(exeBase, optionalForEquip->wpType,
                                          static_cast<std::uint32_t>(optionalForEquip->wpId), &wpInfo);
        }
    }

    // 1. Synthesize Consumable Pouch (cached)
    std::vector<ArenaUiItemInfo> pickedConsumables;
    std::vector<ArenaUiRecipeInfo> pickedRecipes;
    if ((synthFlags & ARENA_UI_SYNTH_IT_INCLUDE_POUCH) != 0U) {
        const std::uint32_t cCnt = QueryItemsCatalog(
            exeBase, ARENA_UI_ITEM_FILTER_CONSUMABLES | ARENA_UI_ITEM_FILTER_BAR_USABLE_ONLY, nullptr, 0U);
        if (cCnt > 0U) {
            std::vector<ArenaUiItemInfo> cons(cCnt);
            QueryItemsCatalog(
                exeBase, ARENA_UI_ITEM_FILTER_CONSUMABLES | ARENA_UI_ITEM_FILTER_BAR_USABLE_ONLY, cons.data(), cCnt);
            const std::uint32_t targetCount = (std::min)(cCnt, 10U + RngBounded(rng, 5U));
            std::unordered_set<std::uint32_t> usedIds;
            for (std::uint32_t attempt = 0U;
                 attempt < targetCount * 4U && pickedConsumables.size() < targetCount;
                 ++attempt) {
                const ArenaUiItemInfo& item = cons[RngBounded(rng, cCnt)];
                if (!usedIds.insert(item.itemId).second) continue;
                ArenaUi_ItemsAddPouch(&ci, item.itemId, item.carryLimit);
                pickedConsumables.push_back(item);
            }
        }

        // Optional craft ingredients via O(1) GetItemInfoById
        if ((synthFlags & ARENA_UI_SYNTH_IT_INCLUDE_CRAFT_RECIPES) != 0U) {
            const std::uint32_t rCnt = QueryCraftRecipesCatalog(exeBase, nullptr, 0U);
            if (rCnt > 0U) {
                std::vector<ArenaUiRecipeInfo> recipes(rCnt);
                QueryCraftRecipesCatalog(exeBase, recipes.data(), rCnt);

                std::vector<const ArenaUiRecipeInfo*> validRecipes;
                for (const ArenaUiRecipeInfo& r : recipes) {
                    ArenaUiItemInfo it1{sizeof(ArenaUiItemInfo)};
                    if (!GetItemInfoById(exeBase, r.ingredient1ItemId, &it1) || it1.pouchType != 0U) continue;
                    if (r.ingredient2ItemId != 0U) {
                        ArenaUiItemInfo it2{sizeof(ArenaUiItemInfo)};
                        if (!GetItemInfoById(exeBase, r.ingredient2ItemId, &it2) || it2.pouchType != 0U) continue;
                    }
                    ArenaUiItemInfo itr{sizeof(ArenaUiItemInfo)};
                    if (GetItemInfoById(exeBase, r.resultItemId, &itr) && (itr.pouchType == 0U || itr.pouchType == 1U)) {
                        validRecipes.push_back(&r);
                    }
                }
                for (int k = 0; k < 3 && !validRecipes.empty() && ci.itemCount + 2U <= ARENA_UI_MAX_POUCH_ITEMS; ++k) {
                    const ArenaUiRecipeInfo& rec = *validRecipes[RngBounded(rng, static_cast<std::uint32_t>(validRecipes.size()))];
                    ArenaUiItemInfo it1{sizeof(ArenaUiItemInfo)};
                    GetItemInfoById(exeBase, rec.ingredient1ItemId, &it1);
                    ArenaUi_ItemsAddPouch(&ci, rec.ingredient1ItemId, (std::max)(static_cast<std::uint32_t>(it1.carryLimit), 1U));
                    if (rec.ingredient2ItemId != 0U) {
                        ArenaUiItemInfo it2{sizeof(ArenaUiItemInfo)};
                        GetItemInfoById(exeBase, rec.ingredient2ItemId, &it2);
                        ArenaUi_ItemsAddPouch(&ci, rec.ingredient2ItemId, (std::max)(static_cast<std::uint32_t>(it2.carryLimit), 1U));
                    }
                    pickedRecipes.push_back(rec);
                }
            }
        }
    }

    // 2. Synthesize Matched Ammo / Coatings
    std::vector<ArenaUiItemInfo> pickedAmmo;
    if (hasWpInfo && (wpInfo.wpType == 12U || wpInfo.wpType == 13U) && wpInfo.bowgunAmmoMask != 0ULL) {
        const std::uint32_t aCnt = QueryItemsCatalog(exeBase, ARENA_UI_ITEM_FILTER_BOWGUN_AMMO, nullptr, 0U);
        if (aCnt > 0U) {
            std::vector<ArenaUiItemInfo> ammos(aCnt);
            QueryItemsCatalog(exeBase, ARENA_UI_ITEM_FILTER_BOWGUN_AMMO, ammos.data(), aCnt);
            for (const ArenaUiItemInfo& a : ammos) {
                if (a.ammoTableIndex >= 0 && a.ammoTableIndex < static_cast<std::int32_t>(ARENA_UI_MAX_BOWGUN_AMMO) &&
                    ((wpInfo.bowgunAmmoMask >> static_cast<std::uint32_t>(a.ammoTableIndex)) & 1ULL) != 0ULL) {
                    if ((synthFlags & ARENA_UI_SYNTH_IT_INCLUDE_POUCH) != 0U && ci.ammoCount < ARENA_UI_MAX_POUCH_AMMO) {
                        ArenaUi_ItemsAddAmmo(&ci, a.itemId, a.carryLimit);
                    }
                    pickedAmmo.push_back(a);
                    if (pickedAmmo.size() >= 8U) break;
                }
            }
        }
    } else if (hasWpInfo && wpInfo.wpType == 11U && wpInfo.bowCoatingMask != 0U) {
        const std::uint32_t cCnt = QueryItemsCatalog(exeBase, ARENA_UI_ITEM_FILTER_BOW_COATINGS, nullptr, 0U);
        if (cCnt > 0U) {
            std::vector<ArenaUiItemInfo> coats(cCnt);
            QueryItemsCatalog(exeBase, ARENA_UI_ITEM_FILTER_BOW_COATINGS, coats.data(), cCnt);
            for (const ArenaUiItemInfo& c : coats) {
                if (c.ammoTableIndex >= 0 && c.ammoTableIndex < static_cast<std::int32_t>(ARENA_UI_MAX_BOW_COATINGS) &&
                    ((wpInfo.bowCoatingMask >> static_cast<std::uint32_t>(c.ammoTableIndex)) & 1U) != 0U) {
                    if ((synthFlags & ARENA_UI_SYNTH_IT_INCLUDE_POUCH) != 0U && ci.ammoCount < ARENA_UI_MAX_POUCH_AMMO) {
                        ArenaUi_ItemsAddAmmo(&ci, c.itemId, c.carryLimit);
                    }
                    pickedAmmo.push_back(c);
                }
            }
        }
    }

    // 3. Populate Item Bar & Ammo Bar
    if ((synthFlags & ARENA_UI_SYNTH_IT_INCLUDE_BAR) != 0U) {
        std::uint32_t barSlot = 0U;
        if (isMelee) {
            ArenaUi_ItemsSetBarSlot(&ci, barSlot++, 0x072U); // Whetstone
        }
        ArenaUi_ItemsSetBarSlot(&ci, barSlot++, ARENA_UI_BAR_TOKEN_MANTLE_1);
        ArenaUi_ItemsSetBarSlot(&ci, barSlot++, ARENA_UI_BAR_TOKEN_MANTLE_2);
        for (const ArenaUiItemInfo& it : pickedConsumables) {
            if (barSlot >= ARENA_UI_ITEM_BAR_SLOTS) break;
            ArenaUi_ItemsSetBarSlot(&ci, barSlot++, it.itemId);
        }
        for (std::uint32_t i = 0U; i < pickedAmmo.size() && i < ARENA_UI_AMMO_BAR_SLOTS; ++i) {
            ArenaUi_ItemsSetAmmoBarSlot(&ci, i, pickedAmmo[i].itemId);
        }
    }

    // 4. Populate 4x8 Radial Menu
    if ((synthFlags & ARENA_UI_SYNTH_IT_INCLUDE_RADIAL) != 0U) {
        ArenaUi_ItemsSetRadialName(&ci, 0U, "Synth Combat");
        ArenaUi_ItemsSetRadialName(&ci, 1U, "Synth Ammo/Craft");
        ArenaUi_ItemsSetRadialName(&ci, 2U, "Synth Tools");
        ArenaUi_ItemsSetRadialName(&ci, 3U, "Synth Extra");

        std::uint32_t s0 = 0U;
        for (const ArenaUiItemInfo& it : pickedConsumables) {
            if (s0 >= 6U) break;
            ArenaUi_ItemsSetRadialItem(&ci, 0U, s0++, it.itemId);
        }
        if (mantleIds[0] >= 0 && s0 < ARENA_UI_RADIAL_SLOTS) {
            ArenaUi_ItemsSetRadialMantle(&ci, 0U, s0++, static_cast<std::uint32_t>(mantleIds[0]));
        }
        if (mantleIds[1] >= 0 && s0 < ARENA_UI_RADIAL_SLOTS) {
            ArenaUi_ItemsSetRadialMantle(&ci, 0U, s0++, static_cast<std::uint32_t>(mantleIds[1]));
        }

        std::uint32_t s1 = 0U;
        for (const ArenaUiItemInfo& a : pickedAmmo) {
            if (s1 >= 4U) break;
            ArenaUi_ItemsSetRadialAmmo(&ci, 1U, s1++, a.itemId);
        }
        for (const ArenaUiRecipeInfo& rec : pickedRecipes) {
            if (s1 >= ARENA_UI_RADIAL_SLOTS) break;
            ArenaUi_ItemsSetRadialCraft(&ci, 1U, s1++, rec.recipeId, true);
        }

        if (isMelee) {
            ArenaUi_ItemsSetRadialSlot(&ci, 2U, 0U, ARENA_UI_RADIAL_FIXED_ITEM, 0x072U, 0U, 0U, 0U);
        }
        ArenaUi_ItemsSetRadialSlot(&ci, 2U, 1U, ARENA_UI_RADIAL_SIGNAL, 0U, 0U, 0U, 0U);
        ci.flags |= ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS;
        ci.activePadWheel = 0U;
        ci.activePcWheel = 0U;
    }

    std::uint32_t issues = 0U;
    if (!ValidateAndSanitizeItems(exeBase, &ci, outItems, ARENA_UI_VALIDATE_SANITIZE, &issues)) {
        return false;
    }
    if (issues != ARENA_UI_IT_ISSUE_NONE) {
        Logf("[SYNTH] SynthesizeRandomLegalItems sanitized minor issues=0x%X (items=%u ammo=%u)",
             issues, outItems->itemCount, outItems->ammoCount);
    }
    return true;
}

} // namespace arena_ui
