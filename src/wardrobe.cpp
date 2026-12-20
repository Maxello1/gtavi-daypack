// One live accessory on game 1.0.2.1, following Kerosene v0.14.0-alpha
// src/metaped.cpp (nvianin's loader). See notices/Kerosene-LICENSE.txt.
#include "straps.hpp"
#include <cstring>

namespace dp::wardrobe {
namespace {
constexpr uintptr_t resolve = 0x0526E340, meta = 0x00FE83B0, makeKey = 0x01A67930,
                    resident = 0x019E4DD0, requestAsset = 0x007A0E80;
constexpr uint32_t strapCategory = 0x36F78B53, backCategory = 0xA0D27180, carryCategory = 0x9EE0C21A;
bool faulted{};

template<typename T> T field(uintptr_t object, size_t offset) {
    return *reinterpret_cast<const T*>(object+offset);
}

uintptr_t supportedBase() {
    if (faulted || getGameVersion() != build) return 0;
    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!base) return 0;
    const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 0x1000) return 0;
    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != build ||
        nt->OptionalHeader.SizeOfImage != 0x0B06D000) return 0;
    struct Check { uintptr_t rva; size_t length; uint8_t bytes[14]; };
    static constexpr Check checks[] = {
        {resolve,6,{0x56,0x48,0x83,0xEC,0x20,0xE8}},
        {meta,12,{0x89,0xC8,0x25,0x00,0x00,0x3E,0x00,0x3D,0x00,0x00,0x06,0x00}},
        {makeKey,14,{0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x28,0x44,0x89,0xC0,0x44,0x89,0xC5}},
        {resident,14,{0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x89,0xCE,0x48,0x8D,0x7C,0x24,0x20}},
        {requestAsset,14,{0x56,0x57,0x48,0x83,0xEC,0x78,0x4C,0x89,0xC8,0x4C,0x8B,0x8C,0x24,0xB8}}
    };
    for (const auto& test : checks)
        if (std::memcmp(reinterpret_cast<const void*>(base+test.rva),test.bytes,test.length)) return 0;
    return base;
}

uintptr_t resolvePed(uintptr_t base, Ped target) {
    alignas(16) Ped ref = target;
    using Fn = uintptr_t(__fastcall*)(const void*);
    return reinterpret_cast<Fn>(base+resolve)(&ref);
}

struct Delegate { uint64_t value[4]; };
using Lookup = uintptr_t(__fastcall*)(uint32_t);
using BuildKey = uint8_t*(__fastcall*)(void*,uint32_t,uint32_t,uint32_t);
using Loaded = uint8_t(__fastcall*)(const void*);
using Request = void*(__fastcall*)(void*,const void*,uint32_t,const float*,const Delegate*,const Delegate*);
} // namespace

bool read(Ped target, Slot& worn) {
    worn = {};
    __try {
        const auto base = supportedBase();
        if (!base || !target.valid()) return false;
        const auto ped = resolvePed(base,target);
        if (!ped) return false;
        const auto ecs = field<uint32_t>(ped,0x9C);
        if (!ecs) return false;
        const auto look = reinterpret_cast<Lookup>(base+meta)(ecs);
        if (!look) return false;
        const auto count = field<uint32_t>(look,0x160);
        if (!count || count > 512) return false;
        for (uint32_t i = 0; i < count; ++i) {
            const auto group = field<uintptr_t>(look,0x168 + (i/3)*8);
            if (!group) return false;
            const auto entry = group + (i%3)*0x28;
            const auto def = field<uintptr_t>(entry,0);
            if (!def) return false;
            const auto cat = field<uint32_t>(def,0x54);
            if (cat == backCategory || cat == carryCategory) worn.another = true;
            if (cat != strapCategory) continue;
            if (worn.item) worn.another = true;
            worn.item = field<uint32_t>(def,0x50);
            worn.record = field<uintptr_t>(entry,8);
            if (!worn.item || !worn.record) return false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}

Load stream(Ped target, uint32_t item, Piece& saved, bool request) {
    alignas(16) Piece key = saved;
    __try {
        const auto base = supportedBase();
        if (!base || !target.valid() || !item) return Load::unavailable;
        if (request) {
            const auto ped = resolvePed(base,target);
            if (!ped) return Load::unavailable;
            const auto model = field<uintptr_t>(ped,0x20);
            if (!model) return Load::unavailable;
            const auto type = field<uint32_t>(model,0x264);
            const uint32_t gender = type && type != 0xF6A70676 ? 1u : 0u;
            const auto create = reinterpret_cast<BuildKey>(base+makeKey);
            create(&key,item,gender,0x44E21C90);
            if (key.item != item) {
                key = {};
                create(&key,item,gender,0);
            }
            reinterpret_cast<uint8_t*>(&key)[10] = 0x0F;
            saved = key;
        }
        if (key.item != item || key.pack != 0x44E21C90 || (key.flags >> 24) != 0xFF)
            return Load::unavailable;
        if (reinterpret_cast<Loaded>(base+resident)(&key)) return Load::ready;
        if (request) {
            alignas(16) Piece response{};
            alignas(16) float origin[4]{};
            alignas(16) Delegate empty[2]{};
            reinterpret_cast<Request>(base+requestAsset)(&response,&key,0,origin,empty,empty+1);
            if (std::memcmp(&response,&key,12)) return Load::unavailable;
        }
        return Load::streaming;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return Load::unavailable;
    }
}
} // namespace dp::wardrobe
