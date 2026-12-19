#include "store.hpp"
#include <algorithm>
#include <cwchar>
#include <type_traits>

namespace dp {
namespace {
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
    const auto ini = dir + L"Daypack.ini";
    auto number = [&](const wchar_t* name, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(L"Daypack", name, fallback, ini.c_str()));
    };
    auto distance = [&](const wchar_t* name, int fallback) {
        return static_cast<float>(std::clamp(number(name, fallback), -100, 100)) / 100.0f;
    };
    auto angle = [&](const wchar_t* name) {
        return static_cast<float>(std::clamp(number(name, 0), -360, 360));
    };
    config.visible = number(L"ShowBackpack", 1) != 0;
    config.key = static_cast<UINT>(std::clamp(number(L"OpenKey", VK_F10), 0, 254));
    config.pad = static_cast<WORD>(number(L"PadButtons", 33));
    const auto model = number(L"Model", 1);
    if (model == 2) config.style.model = 0xDD8AE069395A9438ull;
    if (model == 3) config.style.model = 0x57147A01FDD70491ull;
    config.style.bone = std::clamp(number(L"Bone", 24818), 0, 65535);
    config.style.offset = {distance(L"Right", 0), distance(L"Forward", -18), distance(L"Up", 2)};
    config.style.rotation = {angle(L"Pitch"), angle(L"Roll"), angle(L"Yaw")};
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
