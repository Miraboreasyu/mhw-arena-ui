#pragma once

#include "../include/arena_ui_api.h"

#include <string>
#include <vector>

namespace arena_ui {

struct SavedEquipPreset {
    std::string        id;       // Filename stem (UTF-8)
    std::wstring       filePath; // Full .ini path
    std::string        name;     // Display name (UTF-8)
    ArenaUiCustomEquip equip{};
};

struct SavedItemsPreset {
    std::string        id;       // Filename stem (UTF-8)
    std::wstring       filePath; // Full .ini path
    std::string        name;     // Display name (UTF-8)
    ArenaUiCustomItems items{};
};

std::wstring GetPresetsRootDir(); // <plugin_dir>\arena_ui_presets

bool SaveEquipPresetToFile(const std::wstring& filePath, const std::string& displayName, const ArenaUiCustomEquip& eq);
bool LoadEquipPresetFromFile(const std::wstring& filePath, SavedEquipPreset& outPreset);
bool SaveItemsPresetToFile(const std::wstring& filePath, const std::string& displayName, const ArenaUiCustomItems& items);
bool LoadItemsPresetFromFile(const std::wstring& filePath, SavedItemsPreset& outPreset);

bool SaveEquipPreset(const std::string& displayName, const ArenaUiCustomEquip& eq, std::string* outSavedName = nullptr);
bool SaveItemsPreset(const std::string& displayName, const ArenaUiCustomItems& items, std::string* outSavedName = nullptr);
std::vector<SavedEquipPreset> ListEquipPresets();
std::vector<SavedItemsPreset> ListItemsPresets();
bool DeletePresetFile(const std::wstring& filePath);

} // namespace arena_ui
