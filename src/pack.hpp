#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dp {

constexpr uint32_t build = 0x6AF783D4, jason = 0x072B3FF4, lucia = 0xD058819F;
constexpr uint32_t pockets = 0xDFB35A06, capacity = 8;

struct Guid {
    std::array<uint32_t, 4> words{};
    bool operator==(const Guid& other) const { return words == other.words; }
    bool valid() const { return !(*this == Guid{}); }
};

struct Owner {
    uint32_t actor{};
    Guid guid{};
    bool operator==(const Owner& other) const { return actor == other.actor && guid == other.guid; }
    bool valid() const { return (actor == jason || actor == lucia) && guid.valid(); }
};

struct Item {
    uint32_t id;
    const char* name;
    uint32_t cost;
    uint32_t limit; // zero for firearms
};
inline constexpr Item items[] = {
    {0x2D06662E, "Zombix", 1, 5},
    {0x11B52F05, "Adrenaline", 1, 3},
    {0x3C9C3511, "Cigarettes", 1, 40},
    {0x2C9435B6, "Macizo Cigar", 1, 3},
    {0xDBECA8C0, "Driip Vape", 1, 3},
#include "guns.inc"
};

inline const Item* findItem(uint32_t id) {
    for (const auto& item : items) if (item.id == id) return &item;
    return nullptr;
}

struct Stack {
    uint32_t id{};
    Guid guid{};
    uint32_t count{}; // carry flag (0/1) for a firearm
};

struct Inventory {
    std::vector<Stack> stacks;
    const Stack* entry(uint32_t id, const Guid& guid) const;
    uint32_t total(uint32_t id) const;
    uint32_t copies(uint32_t id) const;
    uint32_t equipped(uint32_t cost) const;
};

struct Slot {
    uint32_t id{};
    Guid gun{}; // supplies are fungible, guns retain their exact locker GUID
    bool operator==(const Slot& rhs) const { return id == rhs.id && gun == rhs.gun; }
};

enum class Direction : uint32_t { none, put, take };
struct Intent {
    Direction direction{};
    Slot slot{};
    Guid source{};
    uint32_t before{};
    uint32_t stackBefore{};
};

struct Pack {
    Owner owner{};
    std::array<Slot, capacity> slots{};
    Intent pending{};
    uint32_t used() const;
    uint32_t count(uint32_t id) const;
    bool valid() const;
    const char* prepare(const Inventory& inv, const Slot& slot, Direction dir);
    bool apply();
};

enum class Observation { unchanged, moved, uncertain };
Observation observe(const Intent& intent, const Inventory& inv);

} // namespace dp
