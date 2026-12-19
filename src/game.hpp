#pragma once

#include "pack.hpp"
#include "main.h"

namespace dp {

// Inventory handles are opaque 32-bit values. Jason's can be 0xC0000003.
// Only 0xFFFFFFFF means "no inventory".
constexpr bool hasInventory(int id) { return id != -1; }

struct Player {
    Ped ped{};
    Owner owner{};
    int inventory{-1};
    bool operator==(const Player& rhs) const {
        return ped == rhs.ped && owner == rhs.owner && inventory == rhs.inventory;
    }
};

enum class SubmitResult { Ready, Queued, Refused, Unavailable, Fault };
SubmitResult returnSupply(const Player& player, uint32_t item, bool checkOnly);
SubmitResult submit(const Player& player, const Intent& intent);
bool supported();
const char* inspect(Player& player);
bool standing(const Player& player);
bool inventory(const Player& player, Inventory& out);

struct Style {
    uint64_t model{0x73CF13E2CFB27510ull};
    int bone{24818};
    Vector3 offset{0.0f, -0.18f, 0.02f};
    Vector3 rotation{};
};

class Wearable {
    Object object{};
    uint64_t model{};
    Ped target{};
    bool ownsObject() const;
public:
    bool attached(const Player& player) const;
    void remove();
    bool create(const Player& player, const Style& style);
};

} // namespace dp
