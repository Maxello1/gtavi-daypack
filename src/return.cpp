// Adapted from Maxello1/kerosene-stash-bag. Only the current character's
// ordinary pocket slot is a destination. No inventory address is retained.
#include "game.hpp"
#include <cstring>

namespace dp {

// The build's add-item request takes a parent GUID and slot. The engine builds and submits
// its own inventory transaction, including its usual item and destination checks.
struct AddRequestFields {
    uint32_t reason{0xE4DF46D5};  // default
    uint32_t reserved[6]{};
    uint32_t item{};
    int32_t quantity{};
    Guid parent;
    uint32_t slot{pockets};
    uint32_t flags{};
    uint32_t options{};
    uintptr_t additionalData{};
};
static_assert(offsetof(AddRequestFields, quantity) == 0x20);
static_assert(offsetof(AddRequestFields, parent) == 0x24);
static_assert(offsetof(AddRequestFields, additionalData) == 0x40);

SubmitResult returnSupply(const Player& player, uint32_t item, bool checkOnly) {
    const auto* supply = findItem(item);
    if (!supply || !supply->limit || !player.owner.valid() || !hasInventory(player.inventory) ||
        getGameVersion() != build) return SubmitResult::Unavailable;
    constexpr uint32_t kImageSize = 0x0B06D000;
    constexpr uintptr_t kManager = 0x0A922BD8;
    constexpr uintptr_t kNone = 0x0AB3CD80;
    constexpr uintptr_t kMutex = 0x0AAD44E0;
    constexpr uintptr_t kLock = 0x00004B40;
    constexpr uintptr_t kUnlock = 0x04D9DAB0;
    constexpr uintptr_t kFindInventory = 0x00B44D50;
    constexpr uintptr_t kConstruct = 0x05A76220;
    constexpr uintptr_t kFill = 0x03EA46A0;
    constexpr uintptr_t kValidateReason = 0x03EA4B70;
    constexpr uintptr_t kInitializeThread = 0x055DB994;
    constexpr uintptr_t kSubmit = 0x0583D700;
    constexpr uintptr_t kSubmitImpl = 0x01B111B0;
    constexpr uintptr_t kDestroy = 0x00BFE920;
    struct Signature { uintptr_t rva; uint8_t bytes[12]; };
    constexpr Signature signatures[] = {
        {kFindInventory, {0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x8D,0xB1,0x00,0x78}},
        {kConstruct, {0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xEC}},
        {kFill, {0x56,0x57,0x53,0x48,0x83,0xEC,0x50,0x8B,0x01,0x48,0x8D,0x5C}},
        {kValidateReason, {0x48,0x83,0xEC,0x28,0x89,0xCA,0xB1,0x01,0xE8,0xA3,0x13,0x01}},
        {kInitializeThread, {0x45,0x33,0xC0,0x33,0xC9,0x41,0x8D,0x50,0x02,0xE9,0x52,0x1B}},
        {kSubmit, {0xE9,0xAB,0x3A,0x2D,0xFC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC}},
        {kSubmitImpl, {0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xEC,0x18,0x02,0x00,0x00}},
        {kDestroy, {0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48}},
        {kLock, {0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x28}},
        {kUnlock, {0x48,0x8B,0x01,0xFF,0x49,0x10,0x75,0x2A,0x49,0xB8,0x00,0x00}},
    };

    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!base) return SubmitResult::Unavailable;
    __try {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 0x1000) {
            return SubmitResult::Unavailable;
        }
        const auto* image = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (image->Signature != IMAGE_NT_SIGNATURE || image->FileHeader.TimeDateStamp != build
            || image->OptionalHeader.SizeOfImage != kImageSize) return SubmitResult::Unavailable;
        for (const auto& signature : signatures) {
            if (std::memcmp(reinterpret_cast<const void*>(base + signature.rva), signature.bytes,
                            sizeof(signature.bytes)) != 0) return SubmitResult::Unavailable;
        }

        auto* const mutex = reinterpret_cast<void*>(base + kMutex);
        reinterpret_cast<void(*)(void*)>(base + kLock)(mutex);
        __try {
            auto* const manager = *reinterpret_cast<void* const*>(base + kManager);
            if (!manager) return SubmitResult::Unavailable;
            auto* const inventory = reinterpret_cast<void*(*)(void*, int)>(base + kFindInventory)(manager, player.inventory);
            if (!inventory) return SubmitResult::Unavailable;

            AddRequestFields fields{};
            fields.parent = player.owner.guid;
            fields.item = item;
            fields.quantity = 1;
            if (!reinterpret_cast<bool(*)(uint32_t)>(base + kValidateReason)(fields.reason)) return SubmitResult::Refused;

            if (checkOnly) return SubmitResult::Ready;
            alignas(16) uint8_t request[0x200]{};
            reinterpret_cast<void(*)(void*)>(base + kConstruct)(request);
            __try {
                reinterpret_cast<void(*)(const AddRequestFields*, void*)>(base + kFill)(&fields, request);
                // The idempotent initializer uses the compatibility layer's title thread-local context.
                reinterpret_cast<void(*)()>(base + kInitializeThread)();
                const auto none = *reinterpret_cast<const uint32_t*>(base + kNone);
                uint32_t id = none;
                reinterpret_cast<void(*)(void*, uint32_t*, const void*, bool)>(base + kSubmit)(inventory, &id, request, false);
                return id == none ? SubmitResult::Refused : SubmitResult::Queued;
            } __finally {
                reinterpret_cast<void(*)(void*)>(base + kDestroy)(request);
            }
        } __finally {
            reinterpret_cast<void(*)(void*)>(base + kUnlock)(mutex);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return SubmitResult::Fault;
    }
}

} // namespace dp
