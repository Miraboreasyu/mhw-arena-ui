#include "../src/preset_store.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

int main() {
    ArenaUiCustomEquip eq{};
    eq.structSize = sizeof(ArenaUiCustomEquip);
    eq.flags = ARENA_UI_EQUIP_HAS_WEAPON_LAYERED |
               ARENA_UI_EQUIP_HAS_PENDANT |
               ARENA_UI_EQUIP_HAS_CUSTOM_PARTS |
               ARENA_UI_EQUIP_HAS_SAFI_AWAKEN |
               ARENA_UI_EQUIP_HAS_LAYERED |
               ARENA_UI_EQUIP_HAS_PIGMENTS;
    eq.wpType = 12U;
    eq.wpId = 42;
    eq.bowgunMods[0] = 0U;
    eq.bowgunMods[1] = 1U;
    eq.bowgunMods[2] = 3U;
    eq.bowgunMods[3] = 0xFFFFFFFFu;
    eq.bowgunMods[4] = 0xFFFFFFFFu;
    eq.kinsectId = -1;
    eq.kinsectLvl = 0U;
    eq.specialUpgrades[0] = 1U;
    eq.specialUpgrades[1] = 2U;
    eq.specialUpgrades[2] = 4U;
    eq.augExtraSlots = 2U;
    eq.attackAug = 1U;
    eq.affinityAug = 1U;
    eq.defenseAug = 0U;
    eq.decoSlotAug = 1U;
    eq.healthAug = 1U;
    eq.elementAug = 0U;
    for (int i = 0; i < 5; ++i) {
        eq.armorIds[i] = 100 + i * 7;
        eq.armorLevels[i] = static_cast<uint32_t>(5 + i);
    }
    eq.charmId = 88;
    eq.mantleIds[0] = 0;
    eq.mantleIds[1] = 12;
    eq.mantleUpgraded[0] = 1;
    eq.mantleUpgraded[1] = 0;
    for (int d = 0; d < 3; ++d) {
        eq.weaponDecos[d] = 700 + d;
        for (int s = 0; s < 6; ++s) {
            eq.armorDecos[s][d] = (s < 5) ? (710 + s * 3 + d) : 0;
        }
        eq.mantleDecos[0][d] = 740 + d;
        eq.mantleDecos[1][d] = 750 + d;
    }
    eq.weaponLayeredBase = 17;
    eq.weaponLayeredParts = 33;
    eq.pendantId = 19;
    for (int i = 0; i < 12; ++i) {
        eq.customParts[i] = (i < 6) ? static_cast<uint8_t>(i + 1) : 0xFFu;
    }
    for (int i = 0; i < 6; ++i) {
        eq.safiAwaken[i] = static_cast<uint16_t>(100 + i * 11);
        eq.layeredIds[i] = (i % 2 == 0) ? (50 + i) : -1;
        eq.armorPigmentRgba[i] = 0xFF000000U | static_cast<uint32_t>(0x112233U + i * 0x050505U);
        eq.layeredPigmentRgba[i] = 0xFF000000U | static_cast<uint32_t>(0x665544U + i * 0x030303U);
    }
    eq.armorPigmentEnable = 0x1FU;
    eq.armorPigmentRainbow = 0x05U;
    eq.layeredPigmentEnable = 0x0AU;
    eq.layeredPigmentRainbow = 0x02U;

    ArenaUiCustomItems ci{};
    ci.structSize = sizeof(ArenaUiCustomItems);
    ci.flags = ARENA_UI_ITEMS_HAS_POUCH |
               ARENA_UI_ITEMS_HAS_ITEM_BAR |
               ARENA_UI_ITEMS_HAS_AMMO_BAR |
               ARENA_UI_ITEMS_HAS_RADIAL |
               ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS |
               ARENA_UI_ITEMS_PULL_FROM_BOX;
    ci.itemCount = 4U;
    ci.items[0] = {1U, 10U};
    ci.items[1] = {2U, 10U};
    ci.items[2] = {3U, 2U};
    ci.items[3] = {54U, 99U};
    ci.ammoCount = 2U;
    ci.ammo[0] = {115U, 99U};
    ci.ammo[1] = {120U, 60U};
    ci.itemBarOrder[0] = 2U;
    ci.itemBarOrder[1] = ARENA_UI_BAR_TOKEN_MANTLE_1;
    ci.itemBarOrder[2] = 1U;
    ci.itemBarOrder[3] = ARENA_UI_BAR_TOKEN_MANTLE_2;
    ci.itemBarOrder[4] = 54U;
    ci.ammoBarOrder[0] = 120U;
    ci.ammoBarOrder[1] = 115U;
    std::snprintf(ci.radialNames[0], sizeof(ci.radialNames[0]), "%s", "黑龙常用");
    std::snprintf(ci.radialNames[1], sizeof(ci.radialNames[1]), "%s", "调和弹药");
    std::snprintf(ci.radialNames[2], sizeof(ci.radialNames[2]), "%s", "Wheel3");
    std::snprintf(ci.radialNames[3], sizeof(ci.radialNames[3]), "%s", "Wheel4");
    ci.radialSlots[0][0] = {1U, 2U, 0U, 0U, {0U, 0U}, 0U};
    ci.radialSlots[0][1] = {3U, ARENA_UI_BAR_TOKEN_MANTLE_1, 0U, 0U, {0U, 0U}, 0U};
    ci.radialSlots[1][4] = {5U, 118U, 1U, 0U, {0U, 0U}, 77U};
    ci.radialSlots[3][7] = {2U, 115U, 0U, 1U, {0U, 0U}, 9U};
    ci.activePadWheel = 2U;
    ci.activePcWheel = 1U;

    wchar_t tmpDir[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, tmpDir)) {
        std::printf("FAIL: GetTempPathW\n");
        return 1;
    }
    const std::wstring eqPath = std::wstring(tmpDir) + L"arena_ui_test_equip.ini";
    const std::wstring itPath = std::wstring(tmpDir) + L"arena_ui_test_items.ini";

    const std::string eqName = "黑龙重弩-自定义测试";
    const std::string itName = "重弩道具与轮盘测试";

    if (!arena_ui::SaveEquipPresetToFile(eqPath, eqName, eq)) {
        std::printf("FAIL: SaveEquipPresetToFile\n");
        return 1;
    }
    arena_ui::SavedEquipPreset eqLoaded{};
    if (!arena_ui::LoadEquipPresetFromFile(eqPath, eqLoaded)) {
        std::printf("FAIL: LoadEquipPresetFromFile\n");
        DeleteFileW(eqPath.c_str());
        return 1;
    }
    DeleteFileW(eqPath.c_str());

    if (eqLoaded.name != eqName) {
        std::printf("FAIL: eqLoaded.name mismatch\n");
        return 1;
    }
    if (std::memcmp(&eq, &eqLoaded.equip, sizeof(eq)) != 0) {
        std::printf("FAIL: ArenaUiCustomEquip round-trip memcmp mismatch\n");
        return 1;
    }

    if (!arena_ui::SaveItemsPresetToFile(itPath, itName, ci)) {
        std::printf("FAIL: SaveItemsPresetToFile\n");
        return 1;
    }
    arena_ui::SavedItemsPreset itLoaded{};
    if (!arena_ui::LoadItemsPresetFromFile(itPath, itLoaded)) {
        std::printf("FAIL: LoadItemsPresetFromFile\n");
        DeleteFileW(itPath.c_str());
        return 1;
    }
    DeleteFileW(itPath.c_str());

    if (itLoaded.name != itName) {
        std::printf("FAIL: itLoaded.name mismatch\n");
        return 1;
    }
    if (std::memcmp(&ci, &itLoaded.items, sizeof(ci)) != 0) {
        std::printf("FAIL: ArenaUiCustomItems round-trip memcmp mismatch\n");
        return 1;
    }

    std::printf("ALL PASS (preset round-trip: CustomEquip=%zuB CustomItems=%zuB)\n",
                sizeof(eq), sizeof(ci));
    return 0;
}
