#include "feature_config.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <stdio.h>
#include <string>

namespace {

struct KeyBinding {
    const char* name;
    Feature feature;
};

// Names written in the ini. Anything else is ignored so a stray number cannot retune a mechanic.
const KeyBinding kKeys[] = {
    { "dark_time", Feature::DarkTime },
    { "dark_rest", Feature::DarkRest },
    { "vampire_lifesteal", Feature::VampireLifesteal },
    { "vampire_bloodlust", Feature::VampireBloodlust },
    { "elf_mana_on_hit", Feature::ElfManaOnHit },
    { "dwarf_lamp", Feature::DwarfLamp },
    { "dwarf_gold", Feature::DwarfGold },
    { "swim_speed", Feature::SwimSpeed },
    { "appearance_scale", Feature::AppearanceScale },
    { "ork_stamina_cost", Feature::OrkStaminaCost },
};

// Address inside this DLL so the ini is resolved next to the mod, not the host executable.
int moduleAnchor = 0;

std::string Trim(const std::string& text) {
    std::size_t start = 0;
    while (start < text.size()) {
        const char c = text[start];
        if (c != ' ' && c != '\t' && c != '\r') {
            break;
        }
        ++start;
    }
    std::size_t end = text.size();
    while (end > start) {
        const char c = text[end - 1];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            break;
        }
        --end;
    }
    return text.substr(start, end - start);
}

std::string Lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return text;
}

// The ini sits next to this DLL (the Mods folder), not next to the game executable.
std::wstring IniPathNextToThisDll() {
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&moduleAnchor),
            &module)) {
        return std::wstring();
    }

    std::wstring path(4096, L'\0');
    const DWORD length = GetModuleFileNameW(module, &path[0], static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size()) {
        return std::wstring();
    }
    path.resize(length);

    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return std::wstring();
    }
    path.resize(slash + 1);
    path += L"RaceModificationMod.ini";
    return path;
}

bool ParseBool(const std::string& value, bool* out) {
    if (value == "on" || value == "true" || value == "1") {
        *out = true;
        return true;
    }
    if (value == "off" || value == "false" || value == "0") {
        *out = false;
        return true;
    }
    // "0.15" and other tunings are not flags. Leave the mechanic at its default.
    return false;
}

} // namespace

FeatureConfig::FeatureConfig() {
    for (int i = 0; i < static_cast<int>(Feature::Count); ++i) {
        enabled_[i] = true;
    }
}

FeatureConfig& FeatureConfig::Instance() {
    static FeatureConfig config;
    return config;
}

bool FeatureConfig::Enabled(Feature feature) const {
    const int index = static_cast<int>(feature);
    if (index < 0 || index >= static_cast<int>(Feature::Count)) {
        return true;
    }
    return enabled_[index];
}

void FeatureConfig::ApplyLine(const std::string& rawLine) {
    std::string line = rawLine;
    const std::size_t comment = line.find_first_of(";#");
    if (comment != std::string::npos) {
        line.erase(comment);
    }
    line = Trim(line);
    if (line.empty()) {
        return;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
        return;
    }

    const std::string key = Lower(Trim(line.substr(0, eq)));
    const std::string value = Lower(Trim(line.substr(eq + 1)));
    if (key.empty()) {
        return;
    }

    bool enabled = true;
    if (!ParseBool(value, &enabled)) {
        return;
    }

    for (const KeyBinding& binding : kKeys) {
        if (key == binding.name) {
            enabled_[static_cast<int>(binding.feature)] = enabled;
            return;
        }
    }
}

void FeatureConfig::Load() {
    for (int i = 0; i < static_cast<int>(Feature::Count); ++i) {
        enabled_[i] = true;
    }

    const std::wstring path = IniPathNextToThisDll();
    if (path.empty()) {
        return;
    }

    FILE* file = nullptr;
    if (_wfopen_s(&file, path.c_str(), L"rb") != 0 || file == nullptr) {
        return;
    }

    std::string data;
    char buffer[1024];
    while (data.size() <= 65536) {
        const std::size_t n = fread(buffer, 1, sizeof(buffer), file);
        if (n > 0) {
            data.append(buffer, n);
        }
        if (n < sizeof(buffer)) {
            break;
        }
    }
    fclose(file);

    std::size_t lineStart = 0;
    bool firstLine = true;
    while (lineStart <= data.size()) {
        std::size_t lineEnd = data.find('\n', lineStart);
        if (lineEnd == std::string::npos) {
            lineEnd = data.size();
        }
        std::string line = data.substr(lineStart, lineEnd - lineStart);
        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3
                && static_cast<unsigned char>(line[0]) == 0xEF
                && static_cast<unsigned char>(line[1]) == 0xBB
                && static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        ApplyLine(line);
        if (lineEnd >= data.size()) {
            break;
        }
        lineStart = lineEnd + 1;
    }
}
