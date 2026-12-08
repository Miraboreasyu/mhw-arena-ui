#pragma once

#include "../include/arena_ui_api.h"

#include <cstdint>

namespace arena_ui {

bool          QueryPlayerGender(std::uintptr_t exeBase, std::uint32_t* outGender);
std::uint32_t QueryWeaponsCatalog(std::uintptr_t exeBase, std::uint32_t wpType,
                                  ArenaUiWeaponInfo* outBuf, std::uint32_t capacity);
std::uint32_t QueryArmorsCatalog(std::uintptr_t exeBase, std::uint32_t equipSlot,
                                 std::uint32_t filterFlags,
                                 ArenaUiArmorInfo* outBuf, std::uint32_t capacity);
std::uint32_t QueryKinsectsCatalog(std::uintptr_t exeBase, ArenaUiKinsectInfo* outBuf,
                                   std::uint32_t capacity);
std::uint32_t QueryMantlesCatalog(std::uintptr_t exeBase, ArenaUiMantleInfo* outBuf,
                                  std::uint32_t capacity);
std::uint32_t QueryDecorationsCatalog(std::uintptr_t exeBase, ArenaUiDecoInfo* outBuf,
                                      std::uint32_t capacity);
std::uint32_t QueryItemsCatalog(std::uintptr_t exeBase, std::uint32_t filterFlags,
                                ArenaUiItemInfo* outBuf, std::uint32_t capacity);
std::uint32_t QueryCraftRecipesCatalog(std::uintptr_t exeBase, ArenaUiRecipeInfo* outBuf,
                                       std::uint32_t capacity);
std::uint32_t QueryBowgunModsCatalog(std::uintptr_t exeBase, ArenaUiBowgunModInfo* outBuf,
                                     std::uint32_t capacity);

std::uint32_t QuerySkillsCatalog(std::uintptr_t exeBase, ArenaUiSkillInfo* outBuf,
                                 std::uint32_t capacity);
std::uint32_t QueryLayeredArmorsCatalog(std::uintptr_t exeBase, std::uint32_t filterFlags,
                                        ArenaUiLayeredArmorInfo* outBuf, std::uint32_t capacity);
std::uint32_t QueryPendantsCatalog(std::uintptr_t exeBase, ArenaUiPendantInfo* outBuf,
                                   std::uint32_t capacity);
std::uint32_t QueryWeaponLayeredCatalog(std::uintptr_t exeBase, std::uint32_t wpType,
                                        ArenaUiWeaponLayeredInfo* outBuf, std::uint32_t capacity);

bool GetWeaponInfoById(std::uintptr_t exeBase, std::uint32_t wpType, std::uint32_t wpId,
                       ArenaUiWeaponInfo* outInfo);
bool GetArmorInfoById(std::uintptr_t exeBase, std::uint32_t equipSlot, std::uint32_t armorId,
                      ArenaUiArmorInfo* outInfo);
bool GetItemInfoById(std::uintptr_t exeBase, std::uint32_t itemId, ArenaUiItemInfo* outInfo);
bool GetDecoInfoById(std::uintptr_t exeBase, std::int32_t id, bool isJewelId,
                     ArenaUiDecoInfo* outInfo);
bool GetSkillInfoById(std::uintptr_t exeBase, std::uint32_t skillId, ArenaUiSkillInfo* outInfo);

bool ValidateAndSanitizeEquip(std::uintptr_t exeBase, const ArenaUiCustomEquip* inEquip,
                              ArenaUiCustomEquip* outSanitized, std::uint32_t validateFlags,
                              std::uint32_t* outIssueMask);
bool ValidateAndSanitizeItems(std::uintptr_t exeBase, const ArenaUiCustomItems* inItems,
                              ArenaUiCustomItems* outSanitized, std::uint32_t validateFlags,
                              std::uint32_t* outIssueMask);

bool SynthesizeRandomLegalEquip(std::uintptr_t exeBase, std::uint32_t seed,
                                std::uint32_t wpTypeOrAny, std::uint32_t synthFlags,
                                ArenaUiCustomEquip* outEquip);
bool SynthesizeRandomLegalItems(std::uintptr_t exeBase, std::uint32_t seed,
                                const ArenaUiCustomEquip* optionalForEquip,
                                std::uint32_t synthFlags, ArenaUiCustomItems* outItems);

} // namespace arena_ui
