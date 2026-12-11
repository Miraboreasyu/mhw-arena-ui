/*
 * Pure C11 compile & ABI validation test for arena_ui_api.h
 */
#if defined(TEST_WIN_BEFORE)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "../include/arena_ui_api.h"

#if defined(TEST_WIN_AFTER)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

static bool ARENA_UI_CALL dummy_is_ready(void) { return true; }
static bool ARENA_UI_CALL dummy_can_open(uint32_t f, uint32_t* r) { (void)f; if (r) *r = 0; return true; }
static bool ARENA_UI_CALL dummy_open(const ArenaUiSessionDesc* d, uint64_t* id) { (void)d; if (id) *id = 1; return true; }
static bool ARENA_UI_CALL dummy_close(uint64_t id) { (void)id; return true; }
static bool ARENA_UI_CALL dummy_res(uint64_t id, ArenaUiResult* r) { (void)id; (void)r; return false; }
static uint32_t ARENA_UI_CALL dummy_query(ArenaUiLoadoutInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static bool ARENA_UI_CALL dummy_scratch_active(void) { return false; }
static bool ARENA_UI_CALL dummy_restore(void) { return false; }
static uint32_t ARENA_UI_CALL dummy_query_items(ArenaUiItemLoadoutInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static bool ARENA_UI_CALL dummy_capture_equip(ArenaUiCustomEquip* e) { (void)e; return false; }
static bool ARENA_UI_CALL dummy_capture_items(ArenaUiCustomItems* it) { (void)it; return false; }
static bool ARENA_UI_CALL dummy_query_gender(uint32_t* g) { (void)g; return false; }
static uint32_t ARENA_UI_CALL dummy_query_weapons(uint32_t t, ArenaUiWeaponInfo* b, uint32_t c) { (void)t; (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_armors(uint32_t s, uint32_t f, ArenaUiArmorInfo* b, uint32_t c) { (void)s; (void)f; (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_kinsects(ArenaUiKinsectInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_mantles(ArenaUiMantleInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_decos(ArenaUiDecoInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_catalog_items(uint32_t f, ArenaUiItemInfo* b, uint32_t c) { (void)f; (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_recipes(ArenaUiRecipeInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_bg_mods(ArenaUiBowgunModInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static bool ARENA_UI_CALL dummy_validate_equip(const ArenaUiCustomEquip* inE, ArenaUiCustomEquip* outE, uint32_t f, uint32_t* m) { (void)inE; (void)outE; (void)f; (void)m; return false; }
static bool ARENA_UI_CALL dummy_validate_items(const ArenaUiCustomItems* inI, ArenaUiCustomItems* outI, uint32_t f, uint32_t* m) { (void)inI; (void)outI; (void)f; (void)m; return false; }
static bool ARENA_UI_CALL dummy_synth_equip(uint32_t s, uint32_t wt, uint32_t f, ArenaUiCustomEquip* outE) { (void)s; (void)wt; (void)f; (void)outE; return false; }
static bool ARENA_UI_CALL dummy_synth_items(uint32_t s, const ArenaUiCustomEquip* eq, uint32_t f, ArenaUiCustomItems* outI) { (void)s; (void)eq; (void)f; (void)outI; return false; }
static uint32_t ARENA_UI_CALL dummy_query_skills(ArenaUiSkillInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_layered(uint32_t f, ArenaUiLayeredArmorInfo* b, uint32_t c) { (void)f; (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_pendants(ArenaUiPendantInfo* b, uint32_t c) { (void)b; (void)c; return 0; }
static uint32_t ARENA_UI_CALL dummy_query_wp_layered(uint32_t t, ArenaUiWeaponLayeredInfo* b, uint32_t c) { (void)t; (void)b; (void)c; return 0; }
static bool ARENA_UI_CALL dummy_get_weapon(uint32_t t, uint32_t id, ArenaUiWeaponInfo* o) { (void)t; (void)id; (void)o; return false; }
static bool ARENA_UI_CALL dummy_get_armor(uint32_t s, uint32_t id, ArenaUiArmorInfo* o) { (void)s; (void)id; (void)o; return false; }
static bool ARENA_UI_CALL dummy_get_item(uint32_t id, ArenaUiItemInfo* o) { (void)id; (void)o; return false; }
static bool ARENA_UI_CALL dummy_get_deco(int32_t id, bool j, ArenaUiDecoInfo* o) { (void)id; (void)j; (void)o; return false; }
static bool ARENA_UI_CALL dummy_get_skill(uint32_t id, ArenaUiSkillInfo* o) { (void)id; (void)o; return false; }

static const ArenaUiApi g_dummyApi = {
    ARENA_UI_MAGIC,
    ARENA_UI_API_VERSION,
    (uint32_t)sizeof(ArenaUiApi),
    ARENA_UI_RUNTIME_BUILD,
    dummy_is_ready,
    dummy_can_open,
    dummy_open,
    dummy_close,
    dummy_res,
    dummy_query,
    dummy_scratch_active,
    dummy_restore,
    dummy_query_items,
    dummy_capture_equip,
    dummy_capture_items,
    dummy_query_gender,
    dummy_query_weapons,
    dummy_query_armors,
    dummy_query_kinsects,
    dummy_query_mantles,
    dummy_query_decos,
    dummy_query_catalog_items,
    dummy_query_recipes,
    dummy_query_bg_mods,
    dummy_validate_equip,
    dummy_validate_items,
    dummy_synth_equip,
    dummy_synth_items,
    dummy_query_skills,
    dummy_query_layered,
    dummy_query_pendants,
    dummy_query_wp_layered,
    dummy_get_weapon,
    dummy_get_armor,
    dummy_get_item,
    dummy_get_deco,
    dummy_get_skill
};

static const ArenaUiApi* ARENA_UI_CALL dummy_get_api(void) {
    return &g_dummyApi;
}

int main(void) {
    ArenaUiApi bad;
    const ArenaUiApi* acquired;
    ArenaUiCustomEquip ce;
    ArenaUiCustomItems ci;
    ArenaUiSetDesc sdesc;
    ArenaUiSessionDesc sess;
    (void)sess;

    if (!ArenaUi_ValidateApi(&g_dummyApi)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi rejected valid API\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.magic = 0;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted bad magic\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.abiVersion = 999U;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted bad version\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.OpenSession = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL OpenSession\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.QuerySavedItemLoadouts = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL QuerySavedItemLoadouts\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.CaptureCurrentEquip = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL CaptureCurrentEquip\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.CaptureCurrentItems = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL CaptureCurrentItems\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.QueryWeapons = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL QueryWeapons\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.ValidateCustomEquip = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL ValidateCustomEquip\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.SynthesizeRandomItems = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL SynthesizeRandomItems\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.QuerySkills = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL QuerySkills\n");
        return 1;
    }

    bad = g_dummyApi;
    bad.GetSkillInfo = NULL;
    if (ArenaUi_ValidateApi(&bad)) {
        fprintf(stderr, "FAIL: ArenaUi_ValidateApi accepted NULL GetSkillInfo\n");
        return 1;
    }

    _Static_assert(ARENA_UI_RUNTIME_BUILD == 10U, "ARENA_UI_RUNTIME_BUILD must be 10");
    _Static_assert(ARENA_UI_MAX_ITEM_LOADOUTS == 80U, "ARENA_UI_MAX_ITEM_LOADOUTS must be 80");
    _Static_assert(ARENA_UI_MAX_POUCH_ITEMS == 24U, "ARENA_UI_MAX_POUCH_ITEMS must be 24");
    _Static_assert(ARENA_UI_MAX_POUCH_AMMO == 16U, "ARENA_UI_MAX_POUCH_AMMO must be 16");
    _Static_assert(ARENA_UI_ITEM_BAR_SLOTS == 40U, "ARENA_UI_ITEM_BAR_SLOTS must be 40");
    _Static_assert(ARENA_UI_RADIAL_WHEELS == 4U, "ARENA_UI_RADIAL_WHEELS must be 4");
    _Static_assert(ARENA_UI_RADIAL_SLOTS == 8U, "ARENA_UI_RADIAL_SLOTS must be 8");
    _Static_assert(ARENA_UI_MAX_BOWGUN_AMMO == 41U, "ARENA_UI_MAX_BOWGUN_AMMO must be 41");
    _Static_assert(ARENA_UI_MAX_BOW_COATINGS == 6U, "ARENA_UI_MAX_BOW_COATINGS must be 6");
    _Static_assert(sizeof(ArenaUiItemEntry) == 8U, "ArenaUiItemEntry must be 8 bytes");
    _Static_assert(sizeof(ArenaUiRadialSlot) == 16U, "ArenaUiRadialSlot must be 16 bytes");
    _Static_assert(sizeof(ArenaUiWeaponInfo) == 168U, "ArenaUiWeaponInfo size mismatch");
    _Static_assert(sizeof(ArenaUiArmorInfo) == 168U, "ArenaUiArmorInfo size mismatch");
    _Static_assert(sizeof(ArenaUiKinsectInfo) == 144U, "ArenaUiKinsectInfo size mismatch");
    _Static_assert(sizeof(ArenaUiMantleInfo) == 144U, "ArenaUiMantleInfo size mismatch");
    _Static_assert(sizeof(ArenaUiDecoInfo) == 160U, "ArenaUiDecoInfo size mismatch");
    _Static_assert(sizeof(ArenaUiItemInfo) == 152U, "ArenaUiItemInfo size mismatch");
    _Static_assert(sizeof(ArenaUiRecipeInfo) == 152U, "ArenaUiRecipeInfo size mismatch");
    _Static_assert(sizeof(ArenaUiBowgunModInfo) == 144U, "ArenaUiBowgunModInfo size mismatch");
    _Static_assert(sizeof(ArenaUiSkillInfo) == 144U, "ArenaUiSkillInfo size mismatch");
    _Static_assert(sizeof(ArenaUiLayeredArmorInfo) == 144U, "ArenaUiLayeredArmorInfo size mismatch");
    _Static_assert(sizeof(ArenaUiPendantInfo) == 136U, "ArenaUiPendantInfo size mismatch");
    _Static_assert(sizeof(ArenaUiWeaponLayeredInfo) == 152U, "ArenaUiWeaponLayeredInfo size mismatch");
    _Static_assert(offsetof(ArenaUiSetDesc, rawAcEquipPtr) == 152U, "v1 SetDesc ABI offset preserved");
    _Static_assert(offsetof(ArenaUiApi, QuerySavedItemLoadouts) == 80U, "v1 Api table offset preserved");
    _Static_assert(offsetof(ArenaUiApi, QueryPlayerGender) == 104U, "Build 7 Api table offset preserved");
    _Static_assert(offsetof(ArenaUiApi, QuerySkills) == 208U, "Build 8 Api table offset");

    ArenaUi_InitCustomEquip(&ce, 12U, 42);
    if (ce.structSize != sizeof(ce) || ce.wpType != 12U || ce.wpId != 42 ||
        ce.bowgunMods[0] != 0xFFFFFFFFU || ce.armorIds[0] != -1 || ce.charmId != -1 ||
        ce.mantleIds[0] != -1 || ce.pendantId != -1 || ce.customParts[0] != 0xFFU ||
        ce.layeredIds[0] != -1) {
        fprintf(stderr, "FAIL: ArenaUi_InitCustomEquip bad defaults\n");
        return 1;
    }
    ArenaUi_EquipSetArmor(&ce, 0U, 100, 10U);
    ArenaUi_EquipSetCharm(&ce, 25);
    ArenaUi_EquipSetMantle(&ce, 0U, 17, 1);
    ArenaUi_EquipSetBowgunMod(&ce, 0U, 0U);
    ArenaUi_EquipSetDeco(&ce, ARENA_UI_DECO_PIECE_WEAPON, 0U, 123);
    ArenaUi_EquipSetDeco(&ce, ARENA_UI_DECO_PIECE_HEAD, 1U, 456);
    ArenaUi_EquipSetDeco(&ce, ARENA_UI_DECO_PIECE_MANTLE_1, 0U, 789);
    if (ce.armorIds[0] != 100 || ce.armorLevels[0] != 10U || ce.charmId != 25 ||
        ce.mantleIds[0] != 17 || ce.mantleUpgraded[0] != 1 || ce.bowgunMods[0] != 0U ||
        ce.weaponDecos[0] != 123 || ce.armorDecos[0][1] != 456 || ce.mantleDecos[0][0] != 789) {
        fprintf(stderr, "FAIL: ArenaUi_EquipSet* helpers failed\n");
        return 1;
    }

    ArenaUi_InitCustomItems(&ci, ARENA_UI_ITEMS_NONE);
    if (ci.radialSlots[0][0].type != ARENA_UI_RADIAL_EMPTY ||
        ci.radialSlots[3][7].id != ARENA_UI_EMPTY_RADIAL_ID) {
        fprintf(stderr, "FAIL: ArenaUi_InitCustomItems radial defaults invalid\n");
        return 1;
    }
    if (!ArenaUi_ItemsAddPouch(&ci, 1U, 10U) || !ArenaUi_ItemsAddPouch(&ci, 1U, 5U) ||
        ci.itemCount != 1U || ci.items[0].count != 5U) {
        fprintf(stderr, "FAIL: ArenaUi_ItemsAddPouch deduplication failed\n");
        return 1;
    }
    if (!ArenaUi_ItemsAddAmmo(&ci, 0x70U, 99U) || ci.ammoCount != 1U) {
        fprintf(stderr, "FAIL: ArenaUi_ItemsAddAmmo failed\n");
        return 1;
    }
    ArenaUi_ItemsSetBarSlot(&ci, 0U, 1U);
    ArenaUi_ItemsSetBarSlot(&ci, 1U, ARENA_UI_BAR_TOKEN_MANTLE_1);
    ArenaUi_ItemsSetAmmoBarSlot(&ci, 0U, 0x70U);
    ArenaUi_ItemsSetRadialName(&ci, 0U, "TestWheel");
    ArenaUi_ItemsSetRadialItem(&ci, 0U, 0U, 1U);
    ArenaUi_ItemsSetRadialAmmo(&ci, 0U, 1U, 0x70U);
    ArenaUi_ItemsSetRadialMantle(&ci, 0U, 2U, 17U);
    ArenaUi_ItemsSetRadialCraft(&ci, 0U, 3U, 5U, true);
    if (ci.radialSlots[0][0].type != ARENA_UI_RADIAL_USE_ITEM ||
        ci.radialSlots[0][1].type != ARENA_UI_RADIAL_EQUIP_AMMO ||
        ci.radialSlots[0][2].type != ARENA_UI_RADIAL_USE_MANTLE || ci.radialSlots[0][2].id != 17U ||
        ci.radialSlots[0][3].type != ARENA_UI_RADIAL_CRAFT_ITEM || ci.radialSlots[0][3].param != 1U) {
        fprintf(stderr, "FAIL: ArenaUi_ItemsSetRadial* helpers failed\n");
        return 1;
    }

    memset(&sdesc, 0, sizeof(sdesc));
    sdesc.structSize = (uint32_t)sizeof(sdesc);
    sdesc.kind = kArenaUiSetCustomEquip;
    sdesc.customEquipPtr = &ce;
    sdesc.customItemsPtr = &ci;

    memset(&sess, 0, sizeof(sess));
    sess.structSize = (uint32_t)sizeof(sess);
    sess.applyMode = kArenaUiApplyAuto;
    sess.openFlags = ARENA_UI_OPEN_DEFAULT_FLAGS;
    sess.setCount = 1U;
    sess.sets = &sdesc;

    acquired = ArenaUi_TryAcquireFromProc(dummy_get_api);
    if (!acquired) {
        fprintf(stderr, "FAIL: ArenaUi_TryAcquireFromProc returned NULL\n");
        return 1;
    }

    printf("ALL PASS (ArenaUiApi=%zuB SetDesc=%zuB CustomEquip=%zuB CustomItems=%zuB SessionDesc=%zuB Result=%zuB)\n",
           sizeof(ArenaUiApi), sizeof(ArenaUiSetDesc), sizeof(ArenaUiCustomEquip),
           sizeof(ArenaUiCustomItems), sizeof(ArenaUiSessionDesc), sizeof(ArenaUiResult));
    return 0;
}
