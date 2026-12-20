#include "store.hpp"
#include <algorithm>
#include <cwchar>
#include <type_traits>

namespace dp {
namespace {
constexpr const wchar_t* axisKeys[] = {L"Right", L"Forward", L"Up", L"Pitch", L"Roll", L"Yaw"};

Style readStyle(const wchar_t* file) {
    Style style{};
    auto read = [file](const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(L"Daypack", key, fallback, file));
    };
    const int model = read(L"Model", style.model);
    if (model >= 1 && model <= 3) style.choose(model);
    style.animation = static_cast<Animation>(std::clamp(read(L"Animations", static_cast<int>(style.animation)), 0, 4));
    style.straps = static_cast<Straps>(std::clamp(read(L"Straps", static_cast<int>(style.straps)), 0, 3));
    style.bone = std::clamp(read(L"Bone", style.bone), 0, 65535);
    if (style.rucksack() && !style.bone) style.axes = Style::onRoot;
    for (size_t i = 0; i < style.axes.size(); ++i)
        style.axes[i] = std::clamp(read(axisKeys[i], style.axes[i]), -Style::limit(i), Style::limit(i));
    const int version = read(L"FitVersion", 1);
    if (style.bone == 24818 && style.rucksack()) {
        style.bone = Style::topSpine;
        if (version == 1) {
            // Unspecified axes in the original sample INI used the casual defaults.
            auto legacy = Style::casual;
            for (size_t i = 0; i < legacy.size(); ++i)
                legacy[i] = read(axisKeys[i],legacy[i]);
            if (legacy == Style::casual) style.axes = Style::shoulder;
        }
    }
    if (version < 3 && style.rucksack() && style.bone == Style::topSpine &&
        style.axes == Style::Axes{0,-12,0,0,0,0}) style.axes = Style::shoulder;
    return style;
}

struct File {
    uint32_t magic{0x314B5044}; // DPK1
    uint32_t version{1};
    Pack pack{};
    uint32_t check{};
};
static_assert(std::is_trivially_copyable_v<File> && sizeof(File) == 240);

uint32_t checksum(const File& file) {
    // Accidental corruption check, including the transfer intent.
    const auto* bytes = reinterpret_cast<const uint8_t*>(&file);
    uint32_t sum = 2166136261u;
    for (size_t i = 0; i < offsetof(File, check); ++i) sum = (sum ^ bytes[i]) * 16777619u;
    return sum;
}
}

bool Store::open(HMODULE module, Config& config) {
    wchar_t file[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(module, file, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    dir.assign(file, n);
    const auto sep = dir.find_last_of(L"\\/");
    if (sep == std::wstring::npos) return false;
    dir.resize(sep + 1);
    ini = dir + L"Daypack.ini";
    auto number = [&](const wchar_t* name, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(L"Daypack", name, fallback, ini.c_str()));
    };
    config.visible = number(L"ShowBackpack", 1) != 0;
    config.key = static_cast<UINT>(std::clamp(number(L"OpenKey", VK_F10), 0, 254));
    config.pad = static_cast<WORD>(number(L"PadButtons", 33));
    config.style = readStyle(ini.c_str());
    const auto profile = std::clamp(number(L"Profile", 1), 1, 99);
    dir += L"Daypack";
    if (dir.size() + 62 >= MAX_PATH || (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS))
        return false;
    const DWORD attrs = GetFileAttributesW(dir.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY) || (attrs & FILE_ATTRIBUTE_REPARSE_POINT))
        return false;
    dir += L"\\" + std::to_wstring(profile) + L"-";
    return true;
}

bool Store::saveStyle(const Style& style) const {
    // Work on a private copy. Preserve hotkeys, profiles, comments and other sections.
    if (ini.empty()) return false;
    const auto folder = ini.substr(0, ini.find_last_of(L"\\/") + 1);
    const DWORD attrs = GetFileAttributesW(ini.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES && GetLastError() != ERROR_FILE_NOT_FOUND) return false;
    if (attrs != INVALID_FILE_ATTRIBUTES &&
        (attrs & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) return false;
    wchar_t tmp[MAX_PATH]{};
    if (!GetTempFileNameW(folder.c_str(), L"dpf", 0, tmp)) return false;
    auto write = [&](const wchar_t* key, int value) {
        return WritePrivateProfileStringW(L"Daypack", key, std::to_wstring(value).c_str(), tmp) != FALSE;
    };
    bool ok = attrs == INVALID_FILE_ATTRIBUTES || CopyFileW(ini.c_str(), tmp, FALSE);
    ok = ok && write(L"FitVersion", 4) && write(L"Model", style.model) && write(L"Bone", style.bone) &&
         write(L"Straps", static_cast<int>(style.straps)) &&
         write(L"Animations", static_cast<int>(style.animation));
    for (size_t i = 0; ok && i < style.axes.size(); ++i) ok = write(axisKeys[i], style.axes[i]);
    if (ok && readStyle(tmp) == style &&
        MoveFileExW(tmp, ini.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(tmp);
    return false;
}

std::wstring Store::path(const Owner& owner) const {
    wchar_t name[48]{};
    const auto& g = owner.guid.words;
    swprintf_s(name, L"%ls-%08X%08X%08X%08X.dpk", owner.actor == jason ? L"Jason" : L"Lucia",
               g[0], g[1], g[2], g[3]);
    return dir + name;
}

bool Store::load(const Owner& owner, Pack& result) const {
    if (!owner.valid() || dir.empty()) return false;
    const auto name = path(owner);
    HANDLE in = CreateFileW(name.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (in == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) return false;
        result = Pack{owner};
        return true;
    }
    File file{};
    LARGE_INTEGER size{};
    DWORD got{};
    const bool ok = GetFileSizeEx(in, &size) && size.QuadPart == sizeof file &&
        ReadFile(in, &file, sizeof file, &got, nullptr) && got == sizeof file;
    CloseHandle(in);
    if (!ok || file.magic != File{}.magic || file.version != 1 || file.check != checksum(file) ||
        !(file.pack.owner == owner) || !file.pack.valid()) return false;
    result = file.pack;
    return true;
}

bool Store::save(const Pack& pack) const {
    if (!pack.valid() || dir.empty()) return false;
    const auto name = path(pack.owner);
    const auto tmp = name + L".tmp";
    HANDLE out = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (out == INVALID_HANDLE_VALUE) return false;
    File file{};
    file.pack = pack;
    file.check = checksum(file);
    DWORD written{};
    const bool ok = WriteFile(out, &file, sizeof file, &written, nullptr) && written == sizeof file && FlushFileBuffers(out);
    CloseHandle(out);
    if (ok && MoveFileExW(tmp.c_str(), name.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(tmp.c_str());
    return false;
}

} // namespace dp
