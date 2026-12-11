#pragma once

#include <cstddef>
#include <cstdint>

namespace arena_ui {

// ============================================================================
//  MHW:I 15.23 (Steam Build 15539686, ImageBase = 0x140000000) RVAs & Offsets
// ============================================================================

// Singletons
constexpr std::uintptr_t kRvaPQuest         = 0x500ED30U; // sQuest::Instance
constexpr std::uintptr_t kRvaPMhArea        = 0x51C42B8U; // sMhArea::Instance
constexpr std::uintptr_t kRvaPMhGUI         = 0x51C4640U; // sMhGUI::Instance
constexpr std::uintptr_t kRvaPPlayer        = 0x500ECA0U; // sPlayer::Instance
constexpr std::uintptr_t kRvaPEventDemo     = 0x500DE70U; // sEventDemo::Instance
constexpr std::uintptr_t kRvaPUserData      = 0x5013950U; // sUserData::Instance
constexpr std::uintptr_t kRvaPFade          = 0x500DED0U; // fade manager singleton
constexpr std::uintptr_t kRvaPPad           = 0x51C4558U; // sPad::Instance
constexpr std::uintptr_t kRvaPWindow        = 0x51C5320U; // window manager (+0x148 = HWND)
constexpr std::uintptr_t kRvaPResidentData  = 0x5011F00U; // sResidentData::Instance (+0x58 = mWeaponData)
constexpr std::uintptr_t kRvaPRecipeDataList     = 0x5012008U; // rItemMake
constexpr std::uintptr_t kRvaPJewelDataList      = 0x5012028U; // rSkillJewel
constexpr std::uintptr_t kRvaPSkillLevelDataList = 0x5012048U; // rSkillLevelData (+0x08 u16 skillId, +0x0A u8 level)
constexpr std::uintptr_t kRvaPSkillDataList      = 0x5012050U; // rSkillData (+0x08 u8 isSetBonus, +0x09 u8 iconColor)
constexpr std::uintptr_t kRvaPMantleDataList     = 0x5012060U; // rHunterTool (mantles/boosters)
constexpr std::uintptr_t kRvaPShellTable         = 0x50120F8U; // rShellTable (bowgun clip sizes: row+8+ammoIdx)
constexpr std::uintptr_t kRvaPBowCoatingTable    = 0x5012100U; // rBowCoating (bow coatings: row+8+0..5)
constexpr std::uintptr_t kRvaPArmorDataList      = 0x5012128U; // am_dat GenericListResource* (+0x70 = count)
constexpr std::uintptr_t kRvaPPendantDataList    = 0x5012140U; // rCharmData (pendants)
constexpr std::uintptr_t kRvaPSafiAwakeType      = 0x5012AC0U; // Safi awakening type table (+0x0C == 5 -> slot awaken)
constexpr std::uintptr_t kRvaPSafiAwakeVal       = 0x5012AC8U; // Safi awakening value table (+0x0A + wpType*2 -> u16 slot lv)
constexpr std::uintptr_t kRvaPSkillNameGmd       = 0x5012E78U; // skill name GMD guard
constexpr std::uintptr_t kRvaPLayeredNameGmd     = 0x5012FC8U; // layered armor set name GMD guard
constexpr std::uintptr_t kRvaPPendantNameGmd     = 0x5013010U; // pendant name GMD guard
constexpr std::uintptr_t kRvaAmmoItemIdTable     = 0x33D8340U; // static uint32_t[41] Bowgun Ammo ItemIDs
constexpr std::uintptr_t kRvaPKeybindA      = 0x51C53B0U; // radial/keybind manager A
constexpr std::uintptr_t kRvaPKeybindB      = 0x51C53F0U; // radial/keybind manager B
constexpr std::uintptr_t kRvaDtiCrcPrepare  = 0x4F9EA0CU; // uGUIQuestPrepare DTI CRC
constexpr std::uintptr_t kRvaStrMatIconUv   = 0x2F20240U; // "Material_icon_UV"
constexpr std::uintptr_t kRvaStrSndBoxEquip = 0x2FA6CE0U; // "snd_box_equip"
constexpr std::uintptr_t kRvaStrSndCancel   = 0x2FA8240U; // "snd_cancel_light_soft"

// Hooked sites (all verified against text_1523.bin)
constexpr std::uintptr_t kRvaHkAreaUpdate        = 0x0255E00U; // aArea::update
constexpr std::uintptr_t kRvaHkArenaOnOpen       = 0x1033610U; // uGUIArenaCounter::onOpen
constexpr std::uintptr_t kRvaHkOnOpenHasActiveQ  = 0x1033671U; // call sQuest::hasActiveQuest inside onOpen
constexpr std::uintptr_t kRvaHkBackupItemBarOpen   = 0x134AE90U; // FUN_14134ae90 (item bar wipe on arena open)
constexpr std::uintptr_t kRvaHkStartCommonTimer  = 0x1AE0C70U; // FUN_141ae0c70 (60s arena timer start)
constexpr std::uintptr_t kRvaHkIsTimerExpired    = 0x1ADFEA0U; // FUN_141adfea0 (60s arena timer expired check)
constexpr std::uintptr_t kRvaHkApplyAcEquipSave  = 0x1367150U; // FUN_141367150 (apply cAcEquip to scratch/mainPl)
constexpr std::uintptr_t kRvaHkArenaOnCancel     = 0x1032C30U; // uGUIArenaCounter::onCancel
constexpr std::uintptr_t kRvaHkArenaOnConfirm    = 0x1033180U; // uGUIArenaCounter::onConfirm
constexpr std::uintptr_t kRvaHkArenaOnClose      = 0x10332D0U; // uGUIArenaCounter::onClose
constexpr std::uintptr_t kRvaHkArenaGetEquip     = 0x1035200U; // FUN_141035200 (lookup cAcEquip)
constexpr std::uintptr_t kRvaHkArenaOnUpdate     = 0x1036EE0U; // uGUIArenaCounter::onUpdate
constexpr std::uintptr_t kRvaHkArenaMemberList   = 0x1036350U; // FUN_141036350 (session member status rows)
constexpr std::uintptr_t kRvaHkArenaSetHeader    = 0x1036830U; // FUN_141036830 (header/stars/targets)
constexpr std::uintptr_t kRvaHkAllocPreviewSlot  = 0x1B454F0U; // sPlayer::AllocPreviewSlot
constexpr std::uintptr_t kRvaHkSpawnPreview      = 0x1B467A0U; // sPlayer::spawnPreview
constexpr std::uintptr_t kRvaHkGetExistingPlayer = 0x1B423D0U; // sPlayer::GetExistingPlayer
constexpr std::uintptr_t kRvaHkFreePreviewSlot   = 0x1B48C20U; // sPlayer::FreePreviewSlot
constexpr std::uintptr_t kRvaHkIsPreviewReady    = 0x1B42E40U; // sPlayer::IsPreviewReady
constexpr std::uintptr_t kRvaHkRestoreArenaEquip = 0x134FEE0U; // FUN_14134fee0 (stage/exit arena restore)
constexpr std::uintptr_t kRvaHkEnemyTargetFilter = 0x13438F0U; // FUN_1413438f0 (uEnemy nearby-unit list filter)
constexpr std::uintptr_t kRvaHkGetMemberIndex    = 0x1B41760U; // sPlayer::getMemberIndex
constexpr std::uintptr_t kRvaHkRestorePreQuestItems = 0x1B5B470U; // FUN_141b5b470 (sQuest restore pre-quest items/bar on reset)
constexpr std::uintptr_t kRvaHkBackupPreQuestItems  = 0x1B6CE80U; // FUN_141b6ce80 (sQuest snapshot pre-quest items/bar on enterQuest)
constexpr std::uintptr_t kRvaHkEquipBoxSetCategory  = 0x1DE1D20U; // FUN_141de1d20 (uGUIEquipBox category filter & equipped cursor locator)
constexpr std::uintptr_t kRvaHkEquipBoxGetEqSlot    = 0x1DE1E64U; // call FUN_141354930 inside FUN_141de1d20 (guard >= 0x9C4 scratch slots)
constexpr std::uintptr_t kRvaHkEquipBoxOnPick       = 0x1DDEF80U; // uGUIEquipBox::onPickEquipment (auto-exit scratch on mode=1 equip)
constexpr std::uintptr_t kRvaHkEquipMySetApply      = 0x1E032B0U; // FUN_141e032b0 (uGUIEquipMySet apply loadout -> auto-exit scratch)
constexpr std::uintptr_t kRvaHkEquipMySetRegister   = 0x1E044B0U; // FUN_141e044b0 (uGUIEquipMySet register loadout -> block scratch 0x9C4..)
constexpr std::uintptr_t kRvaHkSaveEquipWeapon      = 0x1367FA0U; // FUN_141367fa0 (cUserData::equipWeapon fallback scratch exit)
constexpr std::uintptr_t kRvaHkSaveEquipArmorCharm  = 0x1D6CD40U; // FUN_141d6cd40 (cUserData::equipArmorOrCharm fallback scratch exit)
constexpr std::uintptr_t kRvaHkSaveEquipFullSet     = 0x16B66A0U; // FUN_1416b66a0 (cUserData::equipFullArmorSet deferred scratch exit)
constexpr std::uintptr_t kRvaHkEquipBoxRefreshBadges= 0x1DEA2A0U; // FUN_141dea2a0 (uGUIEquipBox::refreshPageBadges scope for mode=1)
constexpr std::uintptr_t kRvaHkEquipBoxBadgeIsEq    = 0x1DEA3A7U; // call FUN_14135c030 inside FUN_141dea2a0 (hide pre-scratch 'E' badge)
constexpr std::uintptr_t kRvaHkEquipMySetRegPrompt  = 0x1DFCF60U; // FUN_141dfcf60 (uGUIEquipMySet overwrite confirm -> cancel in scratch)

// Expected prologues / callsite bytes (verified in text_1523.bin)
constexpr std::uint8_t kProlAreaUpdate[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30
};
constexpr std::uint8_t kProlArenaOnOpen[10] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x55, 0x41, 0x55
};
constexpr std::uint8_t kCallOnOpenHasActiveQ[5] = {
    0xE8, 0x8A, 0x53, 0xB2, 0x00
};
constexpr std::uint8_t kProlBackupItemBarOpen[13] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF1
};
constexpr std::uint8_t kProlStartCommonTimer[14] = {
    0x48, 0x83, 0xEC, 0x38, 0x48, 0x8B, 0x81, 0x58, 0x3F, 0x01, 0x00, 0x48, 0x85, 0xC0
};
constexpr std::uint8_t kProlIsTimerExpired[10] = {
    0x48, 0x8B, 0x89, 0x58, 0x3F, 0x01, 0x00, 0x48, 0x85, 0xC9
};
constexpr std::uint8_t kProlApplyAcEquipSave[15] = {
    0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x56, 0x41, 0x54, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x48
};
constexpr std::uint8_t kProlArenaOnCancel[18] = {
    0x48, 0x8B, 0xC4, 0x55, 0x48, 0x81, 0xEC, 0xE0, 0x00, 0x00, 0x00, 0x83, 0xB9, 0xF0, 0x28, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kProlArenaOnConfirm[13] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x30, 0x83, 0xB9, 0xF0, 0x28, 0x00, 0x00, 0x01
};
constexpr std::uint8_t kProlArenaOnClose[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18
};
constexpr std::uint8_t kProlArenaGetEquip[10] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10
};
constexpr std::uint8_t kProlArenaOnUpdate[13] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x57, 0x48, 0x8D, 0x68, 0xA1, 0x48, 0x81, 0xEC
};
constexpr std::uint8_t kProlArenaMemberList[10] = {
    0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x57, 0x41, 0x57
};
constexpr std::uint8_t kProlArenaSetHeader[11] = {
    0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50
};
constexpr std::uint8_t kProlAllocPreviewSlot[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kProlSpawnPreview[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kProlGetExistingPlayer[16] = {
    0x45, 0x33, 0xC9, 0x4C, 0x8D, 0x41, 0x50, 0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kProlFreePreviewSlot[13] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kProlIsPreviewReady[12] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x33, 0xFF
};
constexpr std::uint8_t kProlRestoreArenaEquip[16] = {
    0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x55, 0x41, 0x55, 0x48, 0x81, 0xEC, 0xC0, 0x02, 0x00, 0x00
};
constexpr std::uint8_t kProlEnemyTargetFilter[15] = {
    0x40, 0x55, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF2, 0x4C, 0x8B, 0xF9
};
constexpr std::uint8_t kProlGetMemberIndex[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kProlRestorePreQuestItems[14] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x55, 0x41, 0x55, 0x48, 0x8D, 0x68, 0xA1
};
constexpr std::uint8_t kProlBackupPreQuestItems[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kProlEquipBoxSetCategory[18] = {
    0x40, 0x53, 0x56, 0x41, 0x56, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xF1, 0x44, 0x8B, 0xF2
};
constexpr std::uint8_t kCallEquipBoxGetEqSlot[5] = {
    0xE8, 0xC7, 0x2A, 0x57, 0xFF
};
constexpr std::uint8_t kProlEquipBoxOnPick[15] = {
    0x40, 0x55, 0x56, 0x41, 0x54, 0x41, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0x78, 0xFF, 0xFF, 0xFF
};
constexpr std::uint8_t kProlEquipMySetApply[15] = {
    0x88, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54
};
constexpr std::uint8_t kProlEquipMySetRegister[15] = {
    0x88, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54
};
constexpr std::uint8_t kProlSaveEquipWeapon[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProlSaveEquipArmorCharm[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kProlSaveEquipFullSet[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54
};
constexpr std::uint8_t kProlEquipBoxRefreshBadges[15] = {
    0x40, 0x53, 0x41, 0x55, 0x48, 0x83, 0xEC, 0x38, 0x4C, 0x8B, 0x89, 0x50, 0x29, 0x00, 0x00
};
constexpr std::uint8_t kCallEquipBoxBadgeIsEq[5] = {
    0xE8, 0x84, 0x1C, 0x57, 0xFF
};
constexpr std::uint8_t kProlEquipMySetRegPrompt[12] = {
    0x48, 0x8B, 0xC4, 0x55, 0x56, 0x48, 0x8D, 0xA8, 0x28, 0xFD, 0xFF, 0xFF
};

// Native functions called directly
constexpr std::uintptr_t kRvaFnArenaSelectSlot      = 0x1033000U;
constexpr std::uintptr_t kRvaFnArenaOpenFromPrepare = 0x11373F0U;
constexpr std::uintptr_t kRvaFnFindArenaCounter     = 0x11372F0U;
constexpr std::uintptr_t kRvaFnGuiRequestClose      = 0x1FB7CC0U;
constexpr std::uintptr_t kRvaFnGuiCloseMsgWindow    = 0x1ADB2F0U;
constexpr std::uintptr_t kRvaFnRegisterQuest        = 0x1B5A8A0U;
constexpr std::uintptr_t kRvaFnQuestDataGet         = 0x030F150U;
constexpr std::uintptr_t kRvaFnGetMainPlayer        = 0x1B42010U;
constexpr std::uintptr_t kRvaFnIsInQuest            = 0x1B5A100U;
constexpr std::uintptr_t kRvaFnUnitKill             = 0x2228F10U;
constexpr std::uintptr_t kRvaFnGetSelectedSave      = 0x1B8DBB0U;
constexpr std::uintptr_t kRvaFnApplyArenaEquipPouch = 0x13510B0U;
constexpr std::uintptr_t kRvaFnGetSafiSetSkill      = 0x0B1BF70U;
constexpr std::uintptr_t kRvaFnJewelToItemId        = 0x1896CB0U;
constexpr std::uintptr_t kRvaFnItemIdToJewelId      = 0x1897830U; // int32(int32 itemId), -1 if invalid
constexpr std::uintptr_t kRvaFnGetMeleeWpById       = 0x1374820U;
constexpr std::uintptr_t kRvaFnGetMeleeWpByRow      = 0x197E860U;
constexpr std::uintptr_t kRvaFnGetRangedWpById      = 0x1374A90U;
constexpr std::uintptr_t kRvaFnGetRangedWpByRow     = 0x197E8A0U;
constexpr std::uintptr_t kRvaFnGetKinsectById       = 0x197E690U;
constexpr std::uintptr_t kRvaFnGetKinsectByRow      = 0x197E6B0U;
constexpr std::uintptr_t kRvaFnGetArmorBySlotId     = 0x1671510U;
constexpr std::uintptr_t kRvaFnGetArmorByRow        = 0x1671540U;
constexpr std::uintptr_t kRvaFnGetLayeredSet        = 0x1672160U;
constexpr std::uintptr_t kRvaFnMantleToolToItemId   = 0x1672A50U;
constexpr std::uintptr_t kRvaFnIsMantleUpgraded     = 0x1672C20U;
constexpr std::uintptr_t kRvaFnCreateInfoCtor       = 0x199FA20U;
constexpr std::uintptr_t kRvaFnFillCreateInfo       = 0x19A63A0U;
constexpr std::uintptr_t kRvaFnFillCreateInfoExtras = 0x19A81E0U;
constexpr std::uintptr_t kRvaFnWriteBackCreateInfo  = 0x2044960U;
constexpr std::uintptr_t kRvaFnReloadPlayerVisuals  = 0x2041700U;
constexpr std::uintptr_t kRvaFnItemIdToBarToken     = 0x1354C40U;
constexpr std::uintptr_t kRvaFnBarTokenToItemId     = 0x1354D40U;
constexpr std::uintptr_t kRvaFnSanitizeItemBar      = 0x134FA30U;
constexpr std::uintptr_t kRvaFnAppendItemBar        = 0x13687F0U;
constexpr std::uintptr_t kRvaFnLoadItemSetBar       = 0x135D110U;
constexpr std::uintptr_t kRvaFnLoadItemSetRadial    = 0x135D210U;
constexpr std::uintptr_t kRvaFnItemWorkCtor         = 0x11CE980U;
constexpr std::uintptr_t kRvaFnApplyItemLoadoutCat  = 0x1D3BD00U;
constexpr std::uintptr_t kRvaFnMtArrayClear         = 0x02495F0U;
constexpr std::uintptr_t kRvaFnMtArrayReserve       = 0x0249B70U;
constexpr std::uintptr_t kRvaFnAllocAcEquip         = 0x0268CC0U;
constexpr std::uintptr_t kRvaFnAcEquipCtor          = 0x0268C30U;
constexpr std::uintptr_t kRvaFnCreateRAcEquip       = 0x0F51300U;
constexpr std::uintptr_t kRvaFnResourceAddRef       = 0x2216E40U;
constexpr std::uintptr_t kRvaFnGuiSetPlay           = 0x18BAEA0U;
constexpr std::uintptr_t kRvaFnGuiObjSetVisible     = 0x2345940U;
constexpr std::uintptr_t kRvaFnGuiBtnEnable         = 0x0B732A0U;
constexpr std::uintptr_t kRvaFnGuiGridSelect        = 0x0B76190U;
constexpr std::uintptr_t kRvaFnGuiRootGetObj        = 0x2340E20U;
constexpr std::uintptr_t kRvaFnGuiSetWeaponIcon     = 0x18C7870U;
constexpr std::uintptr_t kRvaFnGuiFormatText        = 0x18C48A0U;
constexpr std::uintptr_t kRvaFnGetGameMessage       = 0x18BBDB0U;
constexpr std::uintptr_t kRvaFnGuiIsSkillInfoOpen   = 0x1ADFBD0U; // uint8(sMhGUI*), non-zero when Skill Info sub-panel +0x73E8 is open
constexpr std::uintptr_t kRvaFnGuiIsSideBarInput    = 0x1ADFE60U; // uint8(sMhGUI*), non-zero when sidebar +0x7640 captures input
constexpr std::uintptr_t kRvaFnAddItemToPouch       = 0x18951E0U; // int32(u32 itemId, i32 cnt, i32 mode=0, u64 p4=0)
constexpr std::uintptr_t kRvaFnRebuildArenaItemBar  = 0x1350D30U; // void(uintptr_t save)
constexpr std::uintptr_t kRvaFnEquipBoxGetFromIdx   = 0x1DE56A0U; // cEquipWork*(void* box, u32 flatIdx)
constexpr std::uintptr_t kRvaFnEquipBoxSetCurHeader = 0x1DEA9F0U; // void(uintptr_t box, uintptr_t equipWork)
constexpr std::uintptr_t kRvaFnEquipBoxRefreshBadges= 0x1DEA2A0U; // void(uintptr_t box, uintptr_t equipWork, u8 fullRefresh)
constexpr std::uintptr_t kRvaFnGuiRequestSound      = 0x1AE47E0U; // void(uintptr_t guiMgr, const char* snd, uintptr_t unit, u32 a4, u32 a5)

// Read-only catalog native query functions
constexpr std::uintptr_t kRvaFnGetWeaponName     = 0x197E4C0U; // const char*(u32 wpType, u32 wpId)
constexpr std::uintptr_t kRvaFnGetArmorName      = 0x1671EB0U; // const char*(u32 slot, i32 armorId)
constexpr std::uintptr_t kRvaFnGetKinsectName    = 0x197E4A0U; // const char*(uintptr_t kinDataPtr)
constexpr std::uintptr_t kRvaFnGetMantleData     = 0x16729F0U; // uintptr_t(u32 toolId)
constexpr std::uintptr_t kRvaFnGetMantleName     = 0x1672BB0U; // const char*(i32 toolId)
constexpr std::uintptr_t kRvaFnGetBowgunModSlots = 0x197D5B0U; // u32(u32 rarity, i32 wpType)
constexpr std::uintptr_t kRvaFnGetBowgunModCost  = 0x19807E0U; // u32(u32 modId)
constexpr std::uintptr_t kRvaFnGetBowgunModName  = 0x1980830U; // const char*(i32 modId)
constexpr std::uintptr_t kRvaFnGetItemData       = 0x18969D0U; // uintptr_t(u32 itemId)
constexpr std::uintptr_t kRvaFnGetItemName       = 0x1897500U; // const char*(u32 itemId)
constexpr std::uintptr_t kRvaFnGetPouchType      = 0x1897610U; // i32(i32 itemId)
constexpr std::uintptr_t kRvaFnGetItemUseAction  = 0x17A9DC0U; // u32(uintptr_t mainPl, i32 itemId), 0xFFFFFFFF = unusable
constexpr std::uintptr_t kRvaFnGetRecipeCount       = 0x1897400U; // u32()
constexpr std::uintptr_t kRvaFnGetRecipeData        = 0x18973E0U; // uintptr_t(u32 recipeId)
constexpr std::uintptr_t kRvaFnGetSkillName         = 0x1979850U; // const char*(i32 skillId)
constexpr std::uintptr_t kRvaFnGetLayeredSetName    = 0x1672180U; // const char*(u32 layeredId)
constexpr std::uintptr_t kRvaFnGetPendantName       = 0x0435C20U; // const char*(u32 pendantId)
constexpr std::uintptr_t kRvaFnGetWeaponLayeredCount= 0x0436220U; // u32(u32 wpType)
constexpr std::uintptr_t kRvaFnGetWeaponLayeredName = 0x0436020U; // const char*(u32 wpType, u32 id)
constexpr std::uintptr_t kRvaFnGetWeaponLayeredBase = 0x0436120U; // i32(u32 wpType, u32 id)
constexpr std::uintptr_t kRvaFnGetWeaponLayeredParts= 0x0436870U; // i32(u32 wpType, u32 id)

// Commit-mode & mid-quest stat/skill/mantle recalc functions
constexpr std::uintptr_t kRvaFnSaveEquipWeapon      = 0x1367FA0U; // void(save, u32 boxIdx)
constexpr std::uintptr_t kRvaFnSaveSetMantle        = 0x13670D0U; // void(save, i32 slot01, i32 toolId)
constexpr std::uintptr_t kRvaFnSaveGetMantle        = 0x1353360U; // i32(save, i32 slot01)
constexpr std::uintptr_t kRvaFnEquipWorkSetDeco     = 0x0B1C8B0U; // void(cEquipWork*, u32 slot012, i32 jewelId)
constexpr std::uintptr_t kRvaFnGetItemBoxCount      = 0x1896DF0U; // u64(i32 itemId, i32 mode=2)
constexpr std::uintptr_t kRvaFnRemoveItemFromBox    = 0x18991C0U; // void(u32 itemId, i32 cnt, u64 p3=0, u32 p4=1)
constexpr std::uintptr_t kRvaFnReturnJewelToBox     = 0x1895D30U; // void(i32 jewelId, i32 cnt, u64 p3=1, u8 suppressPopup=1)
constexpr std::uintptr_t kRvaFnRefreshKeybindsA     = 0x0486290U; // void(void*)
constexpr std::uintptr_t kRvaFnRefreshKeybindsB     = 0x0489E70U; // void(void*)
constexpr std::uintptr_t kRvaFnSkillEquipSlotCtor   = 0x13A0120U; // void*(void* slot0x54)
constexpr std::uintptr_t kRvaFnUPlayerBuildSkillEq  = 0x19A7450U; // void(const void* pl, void* outBuf0x2F4)
constexpr std::uintptr_t kRvaFnPlSkillCtrlRebuild   = 0x12F82B0U; // void(void* skillCtrl, const void* buf0x2F4)
constexpr std::uintptr_t kRvaFnStatusMgrDirty       = 0x11BFD40U; // void(void* mHumStatusManager)
constexpr std::uintptr_t kRvaFnPlMasterActiveMantle = 0x118F7D0U; // i32(void* plMaster)
constexpr std::uintptr_t kRvaFnPlMasterRemoveMantle = 0x118F3D0U; // void(void* plMaster, i32 mantleId)

// Return-address scope for uGUIArenaCounter callers
constexpr std::uintptr_t kRvaArenaCodeStart       = 0x1032000U;
constexpr std::uintptr_t kRvaArenaCodeEnd         = 0x1037600U;
constexpr std::uintptr_t kRvaPreviewPoseCtrlStart = 0x0ADC1A0U; // FUN_140adc1a0 (preview player pose controller init)
constexpr std::uintptr_t kRvaPreviewPoseCtrlEnd   = 0x0ADC3B0U;
constexpr std::uintptr_t kRvaQuestResetRestoreStart = 0x1B614F0U; // call FUN_14134fee0 inside Reset Quest (0x141B61502)
constexpr std::uintptr_t kRvaQuestResetRestoreEnd   = 0x1B61510U;

// cUserData (save) offsets
constexpr std::uintptr_t kSaveOffCritSec          = 0x08U;
constexpr std::uintptr_t kSaveOffCurEquipSlots    = 0xA8U;      // int32[7]
constexpr std::uintptr_t kSaveOffCurMantles       = 0xC4U;      // int32[2]
constexpr std::uintptr_t kSaveOffPlayerGender     = 0x16CU;     // u32: 0 = Male, 1 = Female
constexpr std::uintptr_t kSaveOffItemSets         = 0x738U;     // cItemMySet[120], stride 0x768
constexpr std::uintptr_t kItemSetStride           = 0x768U;
constexpr std::uint32_t  kItemSetCount            = 120U;
constexpr std::uint32_t  kItemSetUiCount          = 80U;
constexpr std::uintptr_t kSaveOffItemSetIndices   = 0x37FF8U;
constexpr std::uintptr_t kSaveOffItemSetPopBits   = 0x38070U;
constexpr std::uintptr_t kSaveOffItemPouch        = 0x38080U;
constexpr std::uintptr_t kSaveOffAmmoPouch        = 0x38200U;
constexpr std::uintptr_t kSaveOffMaterialPouch    = 0x38380U;   // cItemWork[24], stride 0x10
constexpr std::uintptr_t kSaveOffSpecialPouch     = 0x38500U;
constexpr std::uintptr_t kSaveOffLayeredBak       = 0x38550U;   // int32[6]
constexpr std::uintptr_t kSaveOffItemPouchBak     = 0x38568U;   // cItemWork[24], stride 0x10
constexpr std::uintptr_t kSaveOffAmmoPouchBak     = 0x386E8U;   // cItemWork[24], stride 0x10
constexpr std::uintptr_t kSaveOffMaterialPouchBak = 0x38868U;   // cItemWork[24], stride 0x10
constexpr std::uintptr_t kSaveOffEquipBox         = 0x41068U;   // cEquipWork[0x9C4], stride 0x98
constexpr std::uintptr_t kEquipWorkStride         = 0x98U;
constexpr std::uint32_t  kEquipBoxCount           = 0x9C4U;
constexpr std::uintptr_t kSaveOffArenaWeapon      = 0x9DCC8U;   // mEquipment[0x9C4..0x9CD] (10 * 0x98 = 1520 B)
constexpr std::size_t    kArenaScratchWorkCount   = 10U;
constexpr std::uintptr_t kSaveOffArenaMantle1Id   = 0x9E114U;
constexpr std::uintptr_t kSaveOffArenaMantle2Id   = 0x9E1ACU;
constexpr std::uintptr_t kSaveOffLayeredIds       = 0xE7434U;   // int32[6]
constexpr std::uintptr_t kSaveOffArmorPigments    = 0xE9280U;   // 0x20 B
constexpr std::uintptr_t kSaveOffLayeredPigments  = 0xE92A0U;   // 0x20 B
constexpr std::uintptr_t kSaveOffMantleWorks      = 0xE92E8U;   // cEquipWork[128], stride 0x98
constexpr std::uint32_t  kMantleWorkCount         = 0x80U;
constexpr std::uintptr_t kSaveOffItemBarOrder     = 0xEDF38U;
constexpr std::uintptr_t kSaveOffAmmoBarOrder     = 0xEDFD8U;
constexpr std::uintptr_t kSaveOffItemBarPrev      = 0xEE078U;
constexpr std::uintptr_t kSaveOffItemBarBak       = 0xF1278U;
constexpr std::uintptr_t kSaveOffAmmoBarBak       = 0xF1318U;
constexpr std::uintptr_t kSaveOffItemPrevBak      = 0xF13B8U;
constexpr std::uintptr_t kSaveOffRadialNames      = 0xF45B8U;
constexpr std::uintptr_t kSaveOffRadialSlots      = 0xF4638U;
constexpr std::uintptr_t kSaveOffRadialWheelPad   = 0xF4938U;
constexpr std::uintptr_t kUserOffRadialWheelPc    = 0x17CA8U;
constexpr std::uintptr_t kSaveOffEquipLoadouts    = 0x10CBE8U;  // cEquipMySetParam[224], stride 0x2B0
constexpr std::uintptr_t kEquipLoadoutStride      = 0x2B0U;
constexpr std::uint32_t  kEquipLoadoutCount       = 224U;
constexpr std::uintptr_t kSaveOffIsArenaEquip     = 0x2691A0U;
constexpr std::uintptr_t kSaveOffHasBarBackup     = 0x2691A1U;

// cEquipWork offsets
constexpr std::uintptr_t kEquipOffIndex           = 0x08U;
constexpr std::uintptr_t kEquipOffEquipType       = 0x18U;
constexpr std::uintptr_t kEquipOffKind            = 0x20U;
constexpr std::uintptr_t kEquipOffId              = 0x24U;
constexpr std::uintptr_t kEquipOffLevel           = 0x28U;
constexpr std::uintptr_t kEquipOffDecos           = 0x30U;      // int32[3]
constexpr std::uintptr_t kEquipOffBowgunMods      = 0x3CU;      // uint32[5]
constexpr std::uintptr_t kEquipOffPendant         = 0x64U;
constexpr std::uintptr_t kEquipOffCustomParts     = 0x7AU;      // uint8[12]
constexpr std::uintptr_t kEquipOffLayeredBase     = 0x86U;      // int16
constexpr std::uintptr_t kEquipOffLayeredParts    = 0x88U;      // int16
constexpr std::uintptr_t kEquipOffSafiAwaken      = 0x8AU;      // uint16[6]

// uPlayer & cHumanControllerPlMaster offsets
constexpr std::uintptr_t kUnitOffTagBit           = 0x60U;      // cUnit::mTagBit (bit 0 = uPlayer)
constexpr std::uintptr_t kPlayerOffHmCtrl         = 0x14F8U;
constexpr std::uintptr_t kPlayerOffStatusMgr      = 0x7D20U;
constexpr std::uintptr_t kPlayerOffIsPreview      = 0x8934U;    // uHuman::mIsPreview (1 on studio preview uPlayer)
constexpr std::uintptr_t kPlayerOffMemberId       = 0x12600U;   // uPlayer::mPlayerIndex (sPlayer memberId)
constexpr std::uintptr_t kPlayerOffSkillCtrl      = 0x126D8U;
constexpr std::uintptr_t kPlayerOffCreateInfo     = 0x13690U;
constexpr std::uintptr_t kCreateInfoOffLayered    = 0xC4U;
constexpr std::uintptr_t kCreateInfoOffWpBlock    = 0x1D8U;
constexpr std::size_t    kCreateInfoWpBlockSize   = 0x94U;
constexpr std::uintptr_t kCreateInfoOffPendant    = 0x22CU;
constexpr std::uintptr_t kCreateInfoOffSafiSkill  = 0x230U;
constexpr std::uintptr_t kCreateInfoOffWpLayBase  = 0x244U;
constexpr std::uintptr_t kCreateInfoOffWpLayParts = 0x248U;
constexpr std::uintptr_t kCreateInfoOffCustomPts  = 0x24CU;
constexpr std::uintptr_t kCreateInfoOffSafiAwaken = 0x260U;

constexpr std::uintptr_t kPlMasterOffMantleCds    = 0xE0CU;     // float[20]
constexpr std::size_t    kSkillSlotSize           = 0x54U;
constexpr std::size_t    kSkillSlotCount          = 9U;
constexpr std::size_t    kSkillEquipBufSize       = kSkillSlotSize * kSkillSlotCount; // 0x2F4
constexpr std::uint32_t  kMaxJewelIndex           = 0x194U;

constexpr std::uint32_t  kVirtualAnchorQuestId    = 3001U;
constexpr std::int64_t   kPreviewSlotOffset       = 0x100;
constexpr std::uintptr_t kQuestOffHasItemBackup   = 0x173A1U;   // sQuest + 0x173A1 (1 while pre-quest item/bar backup is armed)

} // namespace arena_ui
