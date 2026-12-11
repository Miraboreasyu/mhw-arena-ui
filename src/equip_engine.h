#pragma once

#include "../include/arena_ui_api.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace arena_ui {

#pragma pack(push, 1)
struct CAcEquip {
    std::uint64_t vft;               // +0x000
    std::uint32_t mId;               // +0x008
    std::uint32_t mWpType;           // +0x00C
    std::uint32_t mWpId;             // +0x010 (table row index)
    std::uint32_t mBowgunMods[5];    // +0x014
    std::int32_t  mArmors[5];        // +0x028 (head..legs am_dat row index, -1 = none)
    std::int32_t  mCharm;            // +0x03C
    std::uint32_t mMantles[2];       // +0x040 (tool ID, 0xFFFFFFFF = none)
    std::uint32_t mArmorLevels[5];   // +0x048
    std::uint8_t  mMantle1Upgraded;  // +0x05C
    std::uint8_t  mMantle2Upgraded;  // +0x05D
    std::uint8_t  pad_05E[2];        // +0x05E
    std::uint32_t mWeaponDecos[3];   // +0x060 (ItemID)
    std::uint32_t mArmorDecoSlot1[6];// +0x06C (ItemID)
    std::uint32_t mArmorDecoSlot2[6];// +0x084 (ItemID)
    std::uint32_t mArmorDecoSlot3[6];// +0x09C (ItemID)
    std::uint32_t mMantleDecoSlot1[2];// +0x0B4 (ItemID)
    std::uint32_t mMantleDecoSlot2[2];// +0x0BC (ItemID)
    std::uint32_t mMantleDecoSlot3[2];// +0x0C4 (ItemID)
    std::uint32_t mKinsectId;        // +0x0CC
    std::uint32_t mKinsectLvl;       // +0x0D0
    std::uint32_t mSpecialUpgrades[3];// +0x0D4
    std::uint8_t  mAugExtraSlots;    // +0x0E0
    std::uint8_t  mAttackAug;        // +0x0E1
    std::uint8_t  mAffinityAug;      // +0x0E2
    std::uint8_t  mDefenseAug;       // +0x0E3
    std::uint8_t  mDecoSlotAug;      // +0x0E4
    std::uint8_t  mHealthAug;        // +0x0E5
    std::uint8_t  mElementAug;       // +0x0E6
    std::uint8_t  pad_0E7;           // +0x0E7
    std::uint32_t mItemIds[24];      // +0x0E8
    std::uint32_t mItemCounts[24];   // +0x148
    std::uint32_t mAmmoIds[16];      // +0x1A8
    std::uint32_t mAmmoCounts[16];   // +0x1E8
};
#pragma pack(pop)
static_assert(sizeof(CAcEquip) == 0x228, "CAcEquip size mismatch");

struct PigmentData {
    std::uint32_t armorEnable = 0U;
    std::uint32_t armorRainbow = 0U;
    std::uint32_t armorRgba[6] = {};
    std::uint32_t layeredEnable = 0U;
    std::uint32_t layeredRainbow = 0U;
    std::uint32_t layeredRgba[6] = {};
};

struct RadialSlotPayload {
    std::uint32_t type = 0U;
    std::uint32_t id = 0U;
    std::uint8_t  b0 = 0U;
    std::uint8_t  b1 = 0U;
    std::uint32_t param = 0U;
};

struct CustomSetMeta {
    bool          hasLayered = false;
    std::int32_t  layered[6] = {-1, -1, -1, -1, -1, -1};
    bool          hasPigments = false;
    PigmentData   pigments{};
    bool          hasWeaponLayered = false;
    std::int16_t  weaponLayeredBase = -1;
    std::int16_t  weaponLayeredParts = -1;
    bool          hasPendant = false;
    std::int32_t  pendantId = -1;
    bool          hasCustomParts = false;
    std::uint8_t  customParts[12] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                                     0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    bool          hasSafiAwaken = false;
    std::uint16_t safiAwaken[6] = {};
    bool          keepItemBar = false;
    bool          keepRadial = false;
    std::int32_t  itemBarLoadoutStorageIdx = -1;
    std::int32_t  radialLoadoutStorageIdx = -1;

    bool HasWeaponExtras() const {
        return hasWeaponLayered || hasPendant || hasCustomParts || hasSafiAwaken;
    }
};

struct ResolvedSet {
    CAcEquip           equip{};
    CustomSetMeta      meta{};
    bool               hasCustomItems = false;
    ArenaUiCustomItems customItems{};
    std::uint32_t      kind = 0U;
    std::uint32_t      loadoutSlot = 0U;
    std::uint32_t      itemLoadoutSlot = 0U;
    std::int32_t       itemLoadoutStorageIdx = -1;
    std::uint64_t      userTag = 0U;
    std::string        displayName;
    std::string        itemLoadoutName;
    bool               valid = false;
};

struct PreArenaSnapshot {
    bool              valid = false;
    bool              pouchReplaced = false;
    bool              barReplaced = false;
    bool              radialReplaced = false;
    std::int32_t      layeredIds[6] = {-1, -1, -1, -1, -1, -1};
    std::uint32_t     itemBarRaw[40] = {};
    std::uint32_t     itemBarTokens[40] = {};
    std::uint32_t     ammoBarRaw[40] = {};
    std::uint32_t     itemPrevRaw[0xC80] = {};
    PigmentData       pigments{};
    char              radialNames[4][32] = {};
    RadialSlotPayload radialSlots[4][8] = {};
    std::uint32_t     radialWheelPad = 0U;
    std::uint32_t     radialWheelPc = 0U;
};

bool Readable(std::uintptr_t a, std::size_t n);
std::uintptr_t RdPtr(std::uintptr_t a);
std::uint32_t  Rd32(std::uintptr_t a);
std::uint16_t  Rd16(std::uintptr_t a);
std::uint8_t   Rd8(std::uintptr_t a);

inline std::uintptr_t FastRdPtr(std::uintptr_t a) {
    std::uintptr_t v = 0U;
    std::memcpy(&v, reinterpret_cast<const void*>(a), sizeof(v));
    return v;
}
inline std::uint32_t FastRd32(std::uintptr_t a) {
    std::uint32_t v = 0U;
    std::memcpy(&v, reinterpret_cast<const void*>(a), sizeof(v));
    return v;
}
inline std::uint16_t FastRd16(std::uintptr_t a) {
    std::uint16_t v = 0U;
    std::memcpy(&v, reinterpret_cast<const void*>(a), sizeof(v));
    return v;
}
inline std::uint8_t FastRd8(std::uintptr_t a) {
    std::uint8_t v = 0U;
    std::memcpy(&v, reinterpret_cast<const void*>(a), sizeof(v));
    return v;
}

const char*    WeaponTypeName(std::uint32_t wpType);
bool           IsInQuestField(std::uintptr_t exeBase);
bool           IsInActiveQuest(std::uintptr_t exeBase);

std::uintptr_t GetActiveSave(std::uintptr_t exeBase);
std::uintptr_t GetMainPlayer(std::uintptr_t exeBase);
int            FindQuestEntryIndex(std::uintptr_t exeBase, std::uintptr_t questMgr, std::uint32_t questId);
std::uintptr_t GetQuestRAcEquip(std::uintptr_t exeBase, std::uintptr_t questMgr, std::uint32_t questId, int* outIdx = nullptr);
std::uint32_t  GetRAcEquipCount(std::uintptr_t rAcEquip);
CAcEquip*      GetRAcEquipAt(std::uintptr_t rAcEquip, std::uint32_t idx);
std::uintptr_t CreateOwnedRAcEquip(std::uintptr_t exeBase);
bool           PopulateRAcEquip(std::uintptr_t exeBase, std::uintptr_t rAcEquip, const std::vector<ResolvedSet>& sets);

std::uint32_t  EnumerateSavedLoadouts(std::uintptr_t exeBase, ArenaUiLoadoutInfo* outBuf, std::uint32_t capacity);
std::uint32_t  EnumerateSavedItemLoadouts(std::uintptr_t exeBase, ArenaUiItemLoadoutInfo* outBuf, std::uint32_t capacity);
std::int32_t   QueryItemLoadoutStorageSlot(std::uintptr_t exeBase, std::uint32_t oneBasedDisplaySlot);
bool           BuildResolvedSet(std::uintptr_t exeBase, std::uintptr_t save, const ArenaUiSetDesc& desc,
                                std::uint32_t index, ResolvedSet& outSet);

void           WriteWeaponExtrasToWork(std::uintptr_t wpWork, const CustomSetMeta& meta);
void           SyncCreateInfoWeaponExtrasFromWork(std::uintptr_t exeBase, std::uintptr_t createInfo, std::uintptr_t wpWork);
void           SyncCreateInfoLayeredAndPigments(std::uintptr_t exeBase, std::uintptr_t createInfo,
                                                std::uintptr_t save, const CustomSetMeta& meta);

void           RebuildPlayerSkillsAndStatus(std::uintptr_t exeBase, std::uintptr_t mainPl);

bool           CommitItemLoadout(std::uintptr_t exeBase, std::uintptr_t save, std::uint32_t oneBasedDisplaySlot);
bool           ApplyCustomItemsToSave(std::uintptr_t exeBase, std::uintptr_t save,
                                      const ArenaUiCustomItems& customItems, bool clearMaterialPouch);

bool           CaptureCurrentEquipSnapshot(std::uintptr_t exeBase, ArenaUiCustomEquip& outEquip);
bool           CaptureCurrentItemsSnapshot(std::uintptr_t exeBase, ArenaUiCustomItems& outItems);

bool           CommitEquipmentLoadout(std::uintptr_t exeBase, std::uintptr_t save, std::uintptr_t mainPl,
                                      std::uint32_t oneBasedSlot, std::uint32_t itemLoadoutSlot,
                                      bool applyLayered, bool preserveMantleCd);

bool           ApplyScratchEquip(std::uintptr_t exeBase, std::uintptr_t save, std::uintptr_t mainPl,
                                 const ResolvedSet& set, bool applyLayered, bool keepPouch,
                                 bool preserveMantleCd, PreArenaSnapshot& scratchBackup);

bool           RestoreScratchSaveStateOnly(std::uintptr_t exeBase, std::uintptr_t save,
                                           const PreArenaSnapshot& scratchBackup, bool hadOverrides);

void           ReloadMainPlayerAfterScratchExit(std::uintptr_t exeBase, std::uintptr_t save,
                                                std::uintptr_t mainPl, bool preserveMantleCd = true);

void           SyncLivePouchToArenaBackupIfUnreplaced(std::uintptr_t save,
                                                      const PreArenaSnapshot& scratchBackup);

bool           RestoreScratchEquip(std::uintptr_t exeBase, std::uintptr_t save, std::uintptr_t mainPl,
                                   const PreArenaSnapshot& scratchBackup, bool hadOverrides);

void           RestoreScratchSaveOverridesOnly(std::uintptr_t exeBase, std::uintptr_t save,
                                               const PreArenaSnapshot& scratchBackup);

} // namespace arena_ui
