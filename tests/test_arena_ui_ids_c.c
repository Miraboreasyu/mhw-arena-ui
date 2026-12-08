/*
 * Pure C11 / C++17 compile & constant validation test for
 * arena_ui_ids_core.h and arena_ui_ids_1523.h.
 */
#if defined(TEST_BOTH_WIN_BEFORE)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#if defined(TEST_FULL_ONLY)
#include "../include/arena_ui_api.h"
#include "../include/arena_ui_ids_1523.h"
#elif defined(TEST_BOTH_WIN_AFTER)
#include "../include/arena_ui_ids_1523.h"
#include "../include/arena_ui_ids_core.h"
#include "../include/arena_ui_api.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(TEST_BOTH_WIN_BEFORE)
#include "../include/arena_ui_api.h"
#include "../include/arena_ui_ids_core.h"
#include "../include/arena_ui_ids_1523.h"
#else /* TEST_CORE_ONLY (default) */
#include "../include/arena_ui_api.h"
#include "../include/arena_ui_ids_core.h"
#endif

#include <stdio.h>

#ifdef __cplusplus
#define AUI_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
#else
#define AUI_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#endif

AUI_STATIC_ASSERT(ARENA_UI_WP_GS == 0, "ARENA_UI_WP_GS must be 0");
AUI_STATIC_ASSERT(ARENA_UI_WP_LBG == 13, "ARENA_UI_WP_LBG must be 13");
AUI_STATIC_ASSERT(ARENA_UI_SLOT_HEAD == 0, "ARENA_UI_SLOT_HEAD must be 0");
AUI_STATIC_ASSERT(ARENA_UI_SLOT_CHARM == 5, "ARENA_UI_SLOT_CHARM must be 5");
AUI_STATIC_ASSERT(ARENA_UI_MANTLE_GHILLIE_MANTLE == 0, "Ghillie Mantle must be 0");
AUI_STATIC_ASSERT(ARENA_UI_MANTLE_TEMPORAL_MANTLE == 1, "Temporal Mantle must be 1");
AUI_STATIC_ASSERT(ARENA_UI_BGMOD_RECOIL_SUPPRESSOR == 0, "Recoil Suppressor must be 0");
AUI_STATIC_ASSERT(ARENA_UI_COATING_BIT_CLOSE_RANGE == 0, "Close-range bit must be 0");
AUI_STATIC_ASSERT(ARENA_UI_COATING_CLOSE_RANGE == 173, "Close-range coating item must be 173");
AUI_STATIC_ASSERT(ARENA_UI_COATING_POWER == 175, "Power coating item must be 175");
AUI_STATIC_ASSERT(ARENA_UI_SKILL_ATTACK_BOOST == 19, "Attack Boost must be 19");
AUI_STATIC_ASSERT(ARENA_UI_ITEM_POTION == 1, "Potion must be 1");
AUI_STATIC_ASSERT(ARENA_UI_ITEM_MEGA_POTION == 2, "Mega Potion must be 2");
AUI_STATIC_ASSERT(ARENA_UI_ITEM_WHETSTONE == 114, "Whetstone must be 114 (0x072)");
AUI_STATIC_ASSERT(ARENA_UI_KINSECT_ELEM_ICE == 3, "Kinsect ICE must be 3");
AUI_STATIC_ASSERT(ARENA_UI_KINSECT_ELEM_THUNDER == 4, "Kinsect THUNDER must be 4");

#if defined(TEST_FULL_ONLY) || defined(TEST_BOTH_WIN_BEFORE) || defined(TEST_BOTH_WIN_AFTER)
AUI_STATIC_ASSERT(ARENA_UI_WP_GS_BLACK_FATALIS_BLADE == 239, "Black Fatalis Blade must be 239");
AUI_STATIC_ASSERT(ARENA_UI_KINSECT_CULLDRONE_I == 0, "Culldrone I must be 0");
AUI_STATIC_ASSERT(ARENA_UI_KINSECT_VEZIRSTAG_I_VELOX == 60, "Vezirstag I Velox must be 60");
AUI_STATIC_ASSERT(ARENA_UI_KINSECT_DRAGON_SOUL == 190, "Dragon Soul must be 190");
AUI_STATIC_ASSERT(ARENA_UI_KINSECT_TRUE_DRAGON_SOUL == 191, "True Dragon Soul must be 191");
AUI_STATIC_ASSERT(ARENA_UI_KINSECT_NEXUS_DRAGON_SOUL == 192, "Nexus Dragon Soul must be 192");
AUI_STATIC_ASSERT(ARENA_UI_DECO_ANTIDOTE_JEWEL_1 == 727, "Antidote Jewel 1 item must be 727");
AUI_STATIC_ASSERT(ARENA_UI_JEWEL_ANTIDOTE_JEWEL_1 == 0, "Antidote Jewel 1 jewelId must be 0");
AUI_STATIC_ASSERT(ARENA_UI_DECO_SURVIVAL_JEWEL_1 == 819, "Survival Jewel 1 item must be 819");
AUI_STATIC_ASSERT(ARENA_UI_JEWEL_SURVIVAL_JEWEL_1 == 78, "Survival Jewel 1 jewelId must be 78");
AUI_STATIC_ASSERT(ARENA_UI_RECIPE_POTION == 0, "Potion recipe must be 0");
AUI_STATIC_ASSERT(ARENA_UI_PENDANT_BRONZE_GUILD_MEDAL_0 == 0, "Bronze Guild Medal must be 0");
AUI_STATIC_ASSERT(ARENA_UI_PENDANT_SILVER_GUILD_MEDAL == 1, "Silver Guild Medal must be 1");
#endif

int main(void) {
    ArenaUiCustomEquip eq;
    ArenaUiCustomItems ci;

#if defined(TEST_FULL_ONLY) || defined(TEST_BOTH_WIN_BEFORE) || defined(TEST_BOTH_WIN_AFTER)
    ArenaUi_InitCustomEquip(&eq, ARENA_UI_WP_GS, ARENA_UI_WP_GS_BLACK_FATALIS_BLADE);
    ArenaUi_EquipSetArmor(&eq, ARENA_UI_SLOT_HEAD, ARENA_UI_HEAD_ESCADORA_WISDOM_BETA_PLUS, 10U);
    ArenaUi_EquipSetMantle(&eq, 0U, ARENA_UI_MANTLE_TEMPORAL_MANTLE, 1);
    ArenaUi_EquipSetDeco(&eq, ARENA_UI_DECO_PIECE_WEAPON, 0U, ARENA_UI_DECO_ANTIDOTE_JEWEL_1);
    if (eq.wpType != 0U || eq.wpId != 239 || eq.mantleIds[0] != 1 || eq.weaponDecos[0] != 727) {
        fprintf(stderr, "FAIL: full ID builder check\n");
        return 1;
    }
#else
    ArenaUi_InitCustomEquip(&eq, ARENA_UI_WP_GS, 239);
    ArenaUi_EquipSetMantle(&eq, 0U, ARENA_UI_MANTLE_TEMPORAL_MANTLE, 1);
    if (eq.wpType != 0U || eq.mantleIds[0] != 1) {
        fprintf(stderr, "FAIL: core ID builder check\n");
        return 1;
    }
#endif

    ArenaUi_InitCustomItems(&ci, ARENA_UI_ITEMS_NONE);
    ArenaUi_ItemsAddPouch(&ci, ARENA_UI_ITEM_MEGA_POTION, 10U);
    ArenaUi_ItemsAddPouch(&ci, ARENA_UI_ITEM_MAX_POTION, 2U);
    ArenaUi_ItemsAddAmmo(&ci, ARENA_UI_COATING_POWER, 50U);
    ArenaUi_ItemsSetBarSlot(&ci, 0U, ARENA_UI_ITEM_WHETSTONE);
    ArenaUi_ItemsSetBarSlot(&ci, 1U, ARENA_UI_ITEM_MEGA_POTION);
    ArenaUi_ItemsSetRadialItem(&ci, 0U, 0U, ARENA_UI_ITEM_MAX_POTION);
    ArenaUi_ItemsSetRadialMantle(&ci, 0U, 1U, ARENA_UI_MANTLE_TEMPORAL_MANTLE);

    if (ci.itemCount != 2U || ci.items[0].itemId != 2U || ci.itemBarOrder[0] != 114U ||
        ci.ammo[0].itemId != 175U || ci.radialSlots[0][1].id != 1U) {
        fprintf(stderr, "FAIL: custom items ID builder check\n");
        return 1;
    }

    printf("ID TEST PASS\n");
    return 0;
}
