#include "preset_store.h"
#include "log.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace arena_ui {

namespace {

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &out[0], n);
    return out;
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &out[0], n, nullptr, nullptr);
    return out;
}

std::string TrimStr(const std::string& s) {
    const char* ws = " \t\r\n";
    const std::size_t a = s.find_first_not_of(ws);
    if (a == std::string::npos) return {};
    const std::size_t b = s.find_last_not_of(ws);
    return s.substr(a, b - a + 1U);
}

std::string SanitizeSingleLineUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c == '\r' || c == '\n' || c == '\0') {
            out.push_back(' ');
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return TrimStr(out);
}

std::string MakeTimestampSuffix() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[32] = {};
    std::snprintf(buf, sizeof(buf), "%04u%02u%02u_%02u%02u%02u",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return std::string(buf);
}

bool IsReservedWindowsDeviceName(const std::wstring& stem) {
    if (stem.empty()) return false;
    std::wstring up = stem;
    for (wchar_t& ch : up) {
        if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - L'a' + L'A');
    }
    if (up == L"CON" || up == L"PRN" || up == L"AUX" || up == L"NUL") return true;
    if (up.size() == 4U && (up.compare(0, 3, L"COM") == 0 || up.compare(0, 3, L"LPT") == 0)) {
        return up[3] >= L'1' && up[3] <= L'9';
    }
    return false;
}

std::wstring SanitizeFilenameStem(const std::string& displayName, const char* fallbackPrefix) {
    std::wstring w = Utf8ToWide(TrimStr(displayName));
    std::wstring out;
    out.reserve(w.size());
    for (wchar_t ch : w) {
        if (ch < 0x20 || ch == L'<' || ch == L'>' || ch == L':' || ch == L'"' ||
            ch == L'/' || ch == L'\\' || ch == L'|' || ch == L'?' || ch == L'*') {
            out.push_back(L'_');
        } else {
            out.push_back(ch);
        }
    }
    while (!out.empty() && (out.front() == L' ' || out.front() == L'.')) {
        out.erase(out.begin());
    }
    while (!out.empty() && (out.back() == L' ' || out.back() == L'.')) {
        out.pop_back();
    }
    if (out.size() > 80U) {
        out.resize(80U);
        while (!out.empty() && (out.back() == L' ' || out.back() == L'.')) {
            out.pop_back();
        }
    }
    if (out.empty()) {
        std::string fb = std::string(fallbackPrefix ? fallbackPrefix : "preset") + "_" + MakeTimestampSuffix();
        out = Utf8ToWide(fb);
    }
    if (IsReservedWindowsDeviceName(out)) {
        out.insert(out.begin(), L'_');
    }
    return out;
}

bool EnsureDirectoryExists(const std::wstring& dir) {
    if (dir.empty()) return false;
    const DWORD attrs = GetFileAttributesW(dir.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return true;
    }
    if (CreateDirectoryW(dir.c_str(), nullptr)) {
        return true;
    }
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

bool EnsurePresetsSubdir(const wchar_t* sub, std::wstring& outDir) {
    const std::wstring root = GetPresetsRootDir();
    if (!EnsureDirectoryExists(root)) return false;
    outDir = root + L"\\" + sub;
    return EnsureDirectoryExists(outDir);
}

std::string FileStemUtf8(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    const std::wstring file = (slash == std::wstring::npos) ? path : path.substr(slash + 1U);
    const std::size_t dot = file.find_last_of(L'.');
    const std::wstring stem = (dot == std::wstring::npos) ? file : file.substr(0U, dot);
    return WideToUtf8(stem);
}

void InitEmptyCustomEquip(ArenaUiCustomEquip& eq) {
    std::memset(&eq, 0, sizeof(eq));
    eq.structSize = sizeof(ArenaUiCustomEquip);
    for (int i = 0; i < 5; ++i) eq.bowgunMods[i] = 0xFFFFFFFFu;
    eq.kinsectId = -1;
    for (int i = 0; i < 5; ++i) eq.armorIds[i] = -1;
    eq.charmId = -1;
    for (int m = 0; m < 2; ++m) {
        eq.mantleIds[m] = -1;
        eq.mantleUpgraded[m] = -1;
    }
    eq.weaponLayeredBase = -1;
    eq.weaponLayeredParts = -1;
    eq.pendantId = -1;
    for (int i = 0; i < 12; ++i) eq.customParts[i] = 0xFFu;
    for (int i = 0; i < 6; ++i) eq.layeredIds[i] = -1;
}

void InitEmptyCustomItems(ArenaUiCustomItems& ci) {
    std::memset(&ci, 0, sizeof(ci));
    ci.structSize = sizeof(ArenaUiCustomItems);
}

bool ParseU32Token(const std::string& tok, std::uint32_t& outVal) {
    const std::string t = TrimStr(tok);
    if (t.empty()) return false;
    char* endp = nullptr;
    if (t[0] == '-') {
        const long val = std::strtol(t.c_str(), &endp, 0);
        if (endp == t.c_str() || *endp != '\0') return false;
        outVal = static_cast<std::uint32_t>(static_cast<std::int32_t>(val));
        return true;
    }
    const unsigned long val = std::strtoul(t.c_str(), &endp, 0);
    if (endp == t.c_str() || *endp != '\0') return false;
    outVal = static_cast<std::uint32_t>(val);
    return true;
}

bool ParseI32Token(const std::string& tok, std::int32_t& outVal) {
    const std::string t = TrimStr(tok);
    if (t.empty()) return false;
    char* endp = nullptr;
    const long long val = std::strtoll(t.c_str(), &endp, 0);
    if (endp == t.c_str() || *endp != '\0') return false;
    outVal = static_cast<std::int32_t>(val);
    return true;
}

std::vector<std::string> SplitCsv(const std::string& val) {
    std::vector<std::string> parts;
    std::size_t start = 0U;
    while (start <= val.size()) {
        const std::size_t comma = val.find(',', start);
        if (comma == std::string::npos) {
            parts.push_back(val.substr(start));
            break;
        }
        parts.push_back(val.substr(start, comma - start));
        start = comma + 1U;
    }
    return parts;
}

template <typename T>
void ParseU32Array(const std::string& val, T* dst, std::size_t count) {
    const std::vector<std::string> parts = SplitCsv(val);
    const std::size_t n = (std::min)(parts.size(), count);
    for (std::size_t i = 0U; i < n; ++i) {
        std::uint32_t v = 0U;
        if (ParseU32Token(parts[i], v)) {
            dst[i] = static_cast<T>(v);
        }
    }
}

template <typename T>
void ParseI32Array(const std::string& val, T* dst, std::size_t count) {
    const std::vector<std::string> parts = SplitCsv(val);
    const std::size_t n = (std::min)(parts.size(), count);
    for (std::size_t i = 0U; i < n; ++i) {
        std::int32_t v = 0;
        if (ParseI32Token(parts[i], v)) {
            dst[i] = static_cast<T>(v);
        }
    }
}

bool ReadTextFileLines(const std::wstring& filePath, std::vector<std::string>& outLines) {
    outLines.clear();
    FILE* fp = nullptr;
    if (_wfopen_s(&fp, filePath.c_str(), L"rb") != 0 || !fp) return false;

    std::string content;
    char buf[4096];
    std::size_t nread = 0U;
    while ((nread = std::fread(buf, 1U, sizeof(buf), fp)) > 0U) {
        content.append(buf, nread);
    }
    std::fclose(fp);

    if (content.size() >= 3U &&
        static_cast<unsigned char>(content[0]) == 0xEFU &&
        static_cast<unsigned char>(content[1]) == 0xBBU &&
        static_cast<unsigned char>(content[2]) == 0xBFU) {
        content.erase(0U, 3U);
    }

    std::size_t start = 0U;
    while (start <= content.size()) {
        const std::size_t nl = content.find('\n', start);
        std::string line = (nl == std::string::npos)
            ? content.substr(start)
            : content.substr(start, nl - start);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        outLines.push_back(std::move(line));
        if (nl == std::string::npos) break;
        start = nl + 1U;
    }
    return true;
}

bool AtomicWriteStringFile(const std::wstring& filePath, const std::string& content) {
    const std::wstring tmpPath = filePath + L".tmp";
    FILE* fp = nullptr;
    if (_wfopen_s(&fp, tmpPath.c_str(), L"wb") != 0 || !fp) {
        return false;
    }
    const bool writeOk = content.empty() ||
        (std::fwrite(content.data(), 1U, content.size(), fp) == content.size());
    const bool flushOk = (std::fflush(fp) == 0);
    std::fclose(fp);
    if (!writeOk || !flushOk) {
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    if (!MoveFileExW(tmpPath.c_str(), filePath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    return true;
}

int CompareAsciiCaseInsensitive(const std::string& a, const std::string& b) {
    const std::size_t n = (std::min)(a.size(), b.size());
    for (std::size_t i = 0U; i < n; ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        if (ca != cb) return (ca < cb) ? -1 : 1;
    }
    if (a.size() == b.size()) return 0;
    return (a.size() < b.size()) ? -1 : 1;
}

std::vector<std::wstring> ListIniFilesInDir(const std::wstring& dir) {
    std::vector<std::wstring> paths;
    const std::wstring pattern = dir + L"\\*.ini";
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) {
        return paths;
    }
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            paths.push_back(dir + L"\\" + fd.cFileName);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return paths;
}

} // namespace

std::wstring GetPresetsRootDir() {
    return GetPluginDir() + L"\\arena_ui_presets";
}

bool SaveEquipPresetToFile(const std::wstring& filePath, const std::string& displayName, const ArenaUiCustomEquip& eq) {
    const std::string cleanName = SanitizeSingleLineUtf8(displayName);
    const std::string finalName = cleanName.empty() ? FileStemUtf8(filePath) : cleanName;

    std::string out;
    out.reserve(2048U);
    char line[512] = {};

    out += "[meta]\nversion=1\nname=";
    out += finalName;
    out += "\n\n[equip]\n";

    std::snprintf(line, sizeof(line), "flags=0x%X\nwpType=%u\nwpId=%d\n",
                  eq.flags, eq.wpType, eq.wpId);
    out += line;

    std::snprintf(line, sizeof(line), "bowgunMods=0x%X,0x%X,0x%X,0x%X,0x%X\n",
                  eq.bowgunMods[0], eq.bowgunMods[1], eq.bowgunMods[2], eq.bowgunMods[3], eq.bowgunMods[4]);
    out += line;

    std::snprintf(line, sizeof(line), "kinsectId=%d\nkinsectLvl=%u\n", eq.kinsectId, eq.kinsectLvl);
    out += line;

    std::snprintf(line, sizeof(line), "specialUpgrades=%u,%u,%u\n",
                  eq.specialUpgrades[0], eq.specialUpgrades[1], eq.specialUpgrades[2]);
    out += line;

    std::snprintf(line, sizeof(line), "augments=%u,%u,%u,%u,%u,%u,%u\n",
                  eq.augExtraSlots, eq.attackAug, eq.affinityAug, eq.defenseAug,
                  eq.decoSlotAug, eq.healthAug, eq.elementAug);
    out += line;

    std::snprintf(line, sizeof(line), "armorIds=%d,%d,%d,%d,%d\n",
                  eq.armorIds[0], eq.armorIds[1], eq.armorIds[2], eq.armorIds[3], eq.armorIds[4]);
    out += line;

    std::snprintf(line, sizeof(line), "armorLevels=%u,%u,%u,%u,%u\n",
                  eq.armorLevels[0], eq.armorLevels[1], eq.armorLevels[2], eq.armorLevels[3], eq.armorLevels[4]);
    out += line;

    std::snprintf(line, sizeof(line), "charmId=%d\nmantleIds=%d,%d\nmantleUpgraded=%d,%d\n",
                  eq.charmId, eq.mantleIds[0], eq.mantleIds[1],
                  static_cast<int>(eq.mantleUpgraded[0]), static_cast<int>(eq.mantleUpgraded[1]));
    out += line;

    std::snprintf(line, sizeof(line), "weaponDecos=%d,%d,%d\n",
                  eq.weaponDecos[0], eq.weaponDecos[1], eq.weaponDecos[2]);
    out += line;

    for (int s = 0; s < 6; ++s) {
        std::snprintf(line, sizeof(line), "armorDecos%d=%d,%d,%d\n",
                      s, eq.armorDecos[s][0], eq.armorDecos[s][1], eq.armorDecos[s][2]);
        out += line;
    }
    for (int m = 0; m < 2; ++m) {
        std::snprintf(line, sizeof(line), "mantleDecos%d=%d,%d,%d\n",
                      m, eq.mantleDecos[m][0], eq.mantleDecos[m][1], eq.mantleDecos[m][2]);
        out += line;
    }

    std::snprintf(line, sizeof(line), "weaponLayered=%d,%d\npendantId=%d\n",
                  static_cast<int>(eq.weaponLayeredBase), static_cast<int>(eq.weaponLayeredParts), eq.pendantId);
    out += line;

    std::snprintf(line, sizeof(line), "customParts=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
                  eq.customParts[0], eq.customParts[1], eq.customParts[2], eq.customParts[3],
                  eq.customParts[4], eq.customParts[5], eq.customParts[6], eq.customParts[7],
                  eq.customParts[8], eq.customParts[9], eq.customParts[10], eq.customParts[11]);
    out += line;

    std::snprintf(line, sizeof(line), "safiAwaken=%u,%u,%u,%u,%u,%u\n",
                  eq.safiAwaken[0], eq.safiAwaken[1], eq.safiAwaken[2],
                  eq.safiAwaken[3], eq.safiAwaken[4], eq.safiAwaken[5]);
    out += line;

    std::snprintf(line, sizeof(line), "layeredIds=%d,%d,%d,%d,%d,%d\n",
                  eq.layeredIds[0], eq.layeredIds[1], eq.layeredIds[2],
                  eq.layeredIds[3], eq.layeredIds[4], eq.layeredIds[5]);
    out += line;

    std::snprintf(line, sizeof(line), "armorPigmentEnable=0x%X\narmorPigmentRainbow=0x%X\n",
                  eq.armorPigmentEnable, eq.armorPigmentRainbow);
    out += line;

    std::snprintf(line, sizeof(line), "armorPigmentRgba=0x%08X,0x%08X,0x%08X,0x%08X,0x%08X,0x%08X\n",
                  eq.armorPigmentRgba[0], eq.armorPigmentRgba[1], eq.armorPigmentRgba[2],
                  eq.armorPigmentRgba[3], eq.armorPigmentRgba[4], eq.armorPigmentRgba[5]);
    out += line;

    std::snprintf(line, sizeof(line), "layeredPigmentEnable=0x%X\nlayeredPigmentRainbow=0x%X\n",
                  eq.layeredPigmentEnable, eq.layeredPigmentRainbow);
    out += line;

    std::snprintf(line, sizeof(line), "layeredPigmentRgba=0x%08X,0x%08X,0x%08X,0x%08X,0x%08X,0x%08X\n",
                  eq.layeredPigmentRgba[0], eq.layeredPigmentRgba[1], eq.layeredPigmentRgba[2],
                  eq.layeredPigmentRgba[3], eq.layeredPigmentRgba[4], eq.layeredPigmentRgba[5]);
    out += line;

    return AtomicWriteStringFile(filePath, out);
}

bool LoadEquipPresetFromFile(const std::wstring& filePath, SavedEquipPreset& outPreset) {
    std::vector<std::string> lines;
    if (!ReadTextFileLines(filePath, lines)) {
        return false;
    }

    outPreset = SavedEquipPreset{};
    outPreset.filePath = filePath;
    outPreset.id = FileStemUtf8(filePath);
    outPreset.name = outPreset.id;
    InitEmptyCustomEquip(outPreset.equip);

    bool hasEquipSection = false;
    std::string section;
    for (const std::string& raw : lines) {
        const std::string line = TrimStr(raw);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1U, line.size() - 2U);
            if (section == "equip") hasEquipSection = true;
            continue;
        }
        const std::size_t eqPos = line.find('=');
        if (eqPos == std::string::npos) continue;
        const std::string key = TrimStr(line.substr(0U, eqPos));
        const std::string val = TrimStr(line.substr(eqPos + 1U));

        if (section == "meta") {
            if (key == "name" && !val.empty()) {
                outPreset.name = val;
            }
            continue;
        }
        if (section != "equip") continue;
        hasEquipSection = true;
        ArenaUiCustomEquip& e = outPreset.equip;

        if (key == "flags") {
            ParseU32Token(val, e.flags);
        } else if (key == "wpType") {
            ParseU32Token(val, e.wpType);
        } else if (key == "wpId") {
            ParseI32Token(val, e.wpId);
        } else if (key == "bowgunMods") {
            ParseU32Array(val, e.bowgunMods, 5U);
        } else if (key == "kinsectId") {
            ParseI32Token(val, e.kinsectId);
        } else if (key == "kinsectLvl") {
            ParseU32Token(val, e.kinsectLvl);
        } else if (key == "specialUpgrades") {
            ParseU32Array(val, e.specialUpgrades, 3U);
        } else if (key == "augments") {
            std::uint32_t tmp[7] = {};
            ParseU32Array(val, tmp, 7U);
            e.augExtraSlots = static_cast<std::uint8_t>(tmp[0]);
            e.attackAug     = static_cast<std::uint8_t>(tmp[1]);
            e.affinityAug   = static_cast<std::uint8_t>(tmp[2]);
            e.defenseAug    = static_cast<std::uint8_t>(tmp[3]);
            e.decoSlotAug   = static_cast<std::uint8_t>(tmp[4]);
            e.healthAug     = static_cast<std::uint8_t>(tmp[5]);
            e.elementAug    = static_cast<std::uint8_t>(tmp[6]);
        } else if (key == "armorIds") {
            ParseI32Array(val, e.armorIds, 5U);
        } else if (key == "armorLevels") {
            ParseU32Array(val, e.armorLevels, 5U);
        } else if (key == "charmId") {
            ParseI32Token(val, e.charmId);
        } else if (key == "mantleIds") {
            ParseI32Array(val, e.mantleIds, 2U);
        } else if (key == "mantleUpgraded") {
            ParseI32Array(val, e.mantleUpgraded, 2U);
        } else if (key == "weaponDecos") {
            ParseI32Array(val, e.weaponDecos, 3U);
        } else if (key.compare(0, 10, "armorDecos") == 0 && key.size() == 11U) {
            const int slot = key[10] - '0';
            if (slot >= 0 && slot < 6) {
                ParseI32Array(val, e.armorDecos[slot], 3U);
            }
        } else if (key.compare(0, 11, "mantleDecos") == 0 && key.size() == 12U) {
            const int m = key[11] - '0';
            if (m >= 0 && m < 2) {
                ParseI32Array(val, e.mantleDecos[m], 3U);
            }
        } else if (key == "weaponLayered") {
            std::int32_t tmp[2] = {-1, -1};
            ParseI32Array(val, tmp, 2U);
            e.weaponLayeredBase  = static_cast<std::int16_t>(tmp[0]);
            e.weaponLayeredParts = static_cast<std::int16_t>(tmp[1]);
        } else if (key == "pendantId") {
            ParseI32Token(val, e.pendantId);
        } else if (key == "customParts") {
            ParseU32Array(val, e.customParts, 12U);
        } else if (key == "safiAwaken") {
            ParseU32Array(val, e.safiAwaken, 6U);
        } else if (key == "layeredIds") {
            ParseI32Array(val, e.layeredIds, 6U);
        } else if (key == "armorPigmentEnable") {
            ParseU32Token(val, e.armorPigmentEnable);
        } else if (key == "armorPigmentRainbow") {
            ParseU32Token(val, e.armorPigmentRainbow);
        } else if (key == "armorPigmentRgba") {
            ParseU32Array(val, e.armorPigmentRgba, 6U);
        } else if (key == "layeredPigmentEnable") {
            ParseU32Token(val, e.layeredPigmentEnable);
        } else if (key == "layeredPigmentRainbow") {
            ParseU32Token(val, e.layeredPigmentRainbow);
        } else if (key == "layeredPigmentRgba") {
            ParseU32Array(val, e.layeredPigmentRgba, 6U);
        }
    }
    return hasEquipSection && outPreset.equip.wpType < 14U && outPreset.equip.wpId >= 0;
}

bool SaveItemsPresetToFile(const std::wstring& filePath, const std::string& displayName, const ArenaUiCustomItems& items) {
    const std::string cleanName = SanitizeSingleLineUtf8(displayName);
    const std::string finalName = cleanName.empty() ? FileStemUtf8(filePath) : cleanName;

    std::string out;
    out.reserve(4096U);
    char line[512] = {};

    out += "[meta]\nversion=1\nname=";
    out += finalName;
    out += "\n\n[items]\n";

    const std::uint32_t nItems = (std::min)(items.itemCount, static_cast<std::uint32_t>(ARENA_UI_MAX_POUCH_ITEMS));
    const std::uint32_t nAmmo  = (std::min)(items.ammoCount, static_cast<std::uint32_t>(ARENA_UI_MAX_POUCH_AMMO));
    std::snprintf(line, sizeof(line), "flags=0x%X\nitemCount=%u\nammoCount=%u\n",
                  items.flags, nItems, nAmmo);
    out += line;

    for (std::uint32_t i = 0U; i < nItems; ++i) {
        std::snprintf(line, sizeof(line), "item%u=%u,%u\n", i, items.items[i].itemId, items.items[i].count);
        out += line;
    }
    for (std::uint32_t i = 0U; i < nAmmo; ++i) {
        std::snprintf(line, sizeof(line), "ammo%u=%u,%u\n", i, items.ammo[i].itemId, items.ammo[i].count);
        out += line;
    }

    out += "itemBarOrder=";
    for (std::uint32_t i = 0U; i < ARENA_UI_ITEM_BAR_SLOTS; ++i) {
        std::snprintf(line, sizeof(line), "%s0x%X", (i > 0U) ? "," : "", items.itemBarOrder[i]);
        out += line;
    }
    out += "\nammoBarOrder=";
    for (std::uint32_t i = 0U; i < ARENA_UI_AMMO_BAR_SLOTS; ++i) {
        std::snprintf(line, sizeof(line), "%s%u", (i > 0U) ? "," : "", items.ammoBarOrder[i]);
        out += line;
    }
    out += "\n";

    std::snprintf(line, sizeof(line), "activePadWheel=%u\nactivePcWheel=%u\n",
                  items.activePadWheel, items.activePcWheel);
    out += line;

    for (std::uint32_t w = 0U; w < ARENA_UI_RADIAL_WHEELS; ++w) {
        char wname[32] = {};
        std::memcpy(wname, items.radialNames[w], 31U);
        const std::string cleanWName = SanitizeSingleLineUtf8(wname);
        std::snprintf(line, sizeof(line), "radialName%u=", w);
        out += line;
        out += cleanWName;
        out += "\n";
    }

    for (std::uint32_t w = 0U; w < ARENA_UI_RADIAL_WHEELS; ++w) {
        for (std::uint32_t s = 0U; s < ARENA_UI_RADIAL_SLOTS; ++s) {
            const ArenaUiRadialSlot& rs = items.radialSlots[w][s];
            if (rs.type == 0U && rs.id == 0U && rs.b0 == 0U && rs.b1 == 0U && rs.param == 0U) {
                continue;
            }
            std::snprintf(line, sizeof(line), "radialW%uS%u=%u,0x%X,%u,%u,%u\n",
                          w, s, rs.type, rs.id,
                          static_cast<unsigned>(rs.b0), static_cast<unsigned>(rs.b1), rs.param);
            out += line;
        }
    }

    return AtomicWriteStringFile(filePath, out);
}

bool LoadItemsPresetFromFile(const std::wstring& filePath, SavedItemsPreset& outPreset) {
    std::vector<std::string> lines;
    if (!ReadTextFileLines(filePath, lines)) {
        return false;
    }

    outPreset = SavedItemsPreset{};
    outPreset.filePath = filePath;
    outPreset.id = FileStemUtf8(filePath);
    outPreset.name = outPreset.id;
    InitEmptyCustomItems(outPreset.items);

    bool hasItemsSection = false;
    std::string section;
    for (const std::string& raw : lines) {
        const std::string line = TrimStr(raw);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1U, line.size() - 2U);
            if (section == "items") hasItemsSection = true;
            continue;
        }
        const std::size_t eqPos = line.find('=');
        if (eqPos == std::string::npos) continue;
        const std::string key = TrimStr(line.substr(0U, eqPos));
        const std::string val = TrimStr(line.substr(eqPos + 1U));

        if (section == "meta") {
            if (key == "name" && !val.empty()) {
                outPreset.name = val;
            }
            continue;
        }
        if (section != "items") continue;
        hasItemsSection = true;
        ArenaUiCustomItems& ci = outPreset.items;

        if (key == "flags") {
            ParseU32Token(val, ci.flags);
        } else if (key == "itemCount") {
            ParseU32Token(val, ci.itemCount);
            ci.itemCount = (std::min)(ci.itemCount, static_cast<std::uint32_t>(ARENA_UI_MAX_POUCH_ITEMS));
        } else if (key == "ammoCount") {
            ParseU32Token(val, ci.ammoCount);
            ci.ammoCount = (std::min)(ci.ammoCount, static_cast<std::uint32_t>(ARENA_UI_MAX_POUCH_AMMO));
        } else if (key.compare(0, 4, "item") == 0 && key.size() >= 5U && key.size() <= 6U &&
                   key[4] >= '0' && key[4] <= '9') {
            std::uint32_t idx = 0U;
            if (ParseU32Token(key.substr(4U), idx) && idx < ARENA_UI_MAX_POUCH_ITEMS) {
                std::uint32_t pair[2] = {};
                ParseU32Array(val, pair, 2U);
                ci.items[idx].itemId = pair[0];
                ci.items[idx].count  = pair[1];
                if (idx + 1U > ci.itemCount) ci.itemCount = idx + 1U;
            }
        } else if (key.compare(0, 4, "ammo") == 0 && key.size() >= 5U && key.size() <= 6U &&
                   key[4] >= '0' && key[4] <= '9') {
            std::uint32_t idx = 0U;
            if (ParseU32Token(key.substr(4U), idx) && idx < ARENA_UI_MAX_POUCH_AMMO) {
                std::uint32_t pair[2] = {};
                ParseU32Array(val, pair, 2U);
                ci.ammo[idx].itemId = pair[0];
                ci.ammo[idx].count  = pair[1];
                if (idx + 1U > ci.ammoCount) ci.ammoCount = idx + 1U;
            }
        } else if (key == "itemBarOrder") {
            ParseU32Array(val, ci.itemBarOrder, ARENA_UI_ITEM_BAR_SLOTS);
        } else if (key == "ammoBarOrder") {
            ParseU32Array(val, ci.ammoBarOrder, ARENA_UI_AMMO_BAR_SLOTS);
        } else if (key == "activePadWheel") {
            ParseU32Token(val, ci.activePadWheel);
        } else if (key == "activePcWheel") {
            ParseU32Token(val, ci.activePcWheel);
        } else if (key.compare(0, 10, "radialName") == 0 && key.size() == 11U) {
            const int w = key[10] - '0';
            if (w >= 0 && w < static_cast<int>(ARENA_UI_RADIAL_WHEELS)) {
                std::memset(ci.radialNames[w], 0, 32U);
                const std::size_t n = (std::min)(val.size(), static_cast<std::size_t>(31U));
                if (n > 0U) std::memcpy(ci.radialNames[w], val.data(), n);
            }
        } else if (key.size() == 10U && key.compare(0, 7, "radialW") == 0 && key[8] == 'S') {
            const int w = key[7] - '0';
            const int s = key[9] - '0';
            if (w >= 0 && w < static_cast<int>(ARENA_UI_RADIAL_WHEELS) &&
                s >= 0 && s < static_cast<int>(ARENA_UI_RADIAL_SLOTS)) {
                std::uint32_t tmp[5] = {};
                ParseU32Array(val, tmp, 5U);
                ci.radialSlots[w][s].type  = tmp[0];
                ci.radialSlots[w][s].id    = tmp[1];
                ci.radialSlots[w][s].b0    = static_cast<std::uint8_t>(tmp[2]);
                ci.radialSlots[w][s].b1    = static_cast<std::uint8_t>(tmp[3]);
                ci.radialSlots[w][s].param = tmp[4];
            }
        }
    }
    return hasItemsSection;
}

bool SaveEquipPreset(const std::string& displayName, const ArenaUiCustomEquip& eq, std::string* outSavedName) {
    std::wstring dir;
    if (!EnsurePresetsSubdir(L"equip", dir)) return false;
    const std::string clean = SanitizeSingleLineUtf8(displayName);
    const std::wstring stem = SanitizeFilenameStem(clean, "equip");
    const std::string finalName = clean.empty() ? WideToUtf8(stem) : clean;
    const std::wstring path = dir + L"\\" + stem + L".ini";
    if (!SaveEquipPresetToFile(path, finalName, eq)) return false;
    if (outSavedName) *outSavedName = finalName;
    return true;
}

bool SaveItemsPreset(const std::string& displayName, const ArenaUiCustomItems& items, std::string* outSavedName) {
    std::wstring dir;
    if (!EnsurePresetsSubdir(L"items", dir)) return false;
    const std::string clean = SanitizeSingleLineUtf8(displayName);
    const std::wstring stem = SanitizeFilenameStem(clean, "items");
    const std::string finalName = clean.empty() ? WideToUtf8(stem) : clean;
    const std::wstring path = dir + L"\\" + stem + L".ini";
    if (!SaveItemsPresetToFile(path, finalName, items)) return false;
    if (outSavedName) *outSavedName = finalName;
    return true;
}

std::vector<SavedEquipPreset> ListEquipPresets() {
    std::vector<SavedEquipPreset> out;
    const std::wstring dir = GetPresetsRootDir() + L"\\equip";
    for (const std::wstring& path : ListIniFilesInDir(dir)) {
        SavedEquipPreset p;
        if (LoadEquipPresetFromFile(path, p)) {
            out.push_back(std::move(p));
        }
    }
    std::sort(out.begin(), out.end(), [](const SavedEquipPreset& a, const SavedEquipPreset& b) {
        return CompareAsciiCaseInsensitive(a.name, b.name) < 0;
    });
    return out;
}

std::vector<SavedItemsPreset> ListItemsPresets() {
    std::vector<SavedItemsPreset> out;
    const std::wstring dir = GetPresetsRootDir() + L"\\items";
    for (const std::wstring& path : ListIniFilesInDir(dir)) {
        SavedItemsPreset p;
        if (LoadItemsPresetFromFile(path, p)) {
            out.push_back(std::move(p));
        }
    }
    std::sort(out.begin(), out.end(), [](const SavedItemsPreset& a, const SavedItemsPreset& b) {
        return CompareAsciiCaseInsensitive(a.name, b.name) < 0;
    });
    return out;
}

bool DeletePresetFile(const std::wstring& filePath) {
    if (filePath.empty()) return false;
    return DeleteFileW(filePath.c_str()) != FALSE;
}

} // namespace arena_ui
