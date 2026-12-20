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

enum class Animation { off, bag, full };

struct Style {
    int model{3}; // The player rucksack has a matching set of carry clips.
    Animation animation{Animation::full};
    static constexpr int automatic = 24818; // Legacy preset, retained for A and B.
    int bone{automatic};
    using Axes = std::array<int, 6>;
    static constexpr Axes casual{0, -18, 2, 0, 0, 0};
    static constexpr Axes shoulder{0, -12, 0, 0, 0, 0};
    Axes axes{shoulder}; // Right, forward, up (cm), pitch, roll, yaw (degrees)
    static constexpr int limit(size_t i) { return i < 3 ? 100 : 360; }
    bool rucksack() const { return model == 3; }
    void choose(int choice) {
        const bool standard = axes == (rucksack() ? shoulder : casual);
        model = choice;
        if (standard) axes = rucksack() ? shoulder : casual;
    }
    uint64_t modelKey() const {
        switch (model) {
        case 2: return 0xDD8AE069395A9438ull;
        case 3: return 0x57147A01FDD70491ull;
        default: return 0x73CF13E2CFB27510ull;
        }
    }
    bool operator==(const Style& other) const {
        return model == other.model && animation == other.animation && bone == other.bone && axes == other.axes;
    }
};

struct Mount {
    Vector3 position{}, angles{};
};

class Wearable {
    Object object{};
    uint64_t model{};
    Ped target{};
    int activeBone{};
    bool measured{};
    bool ownsObject() const;
    bool attachTo(const Player& player, const Style& style);
public:
    bool attached(const Player& player) const;
    bool matches(const Style& style) const { return model == style.modelKey(); }
    const char* status() const;
    Object verifiedObject() const { return ownsObject() ? object : Object{}; }
    bool alignForPlayback(const Player& player, const Style& style, Mount& worn);
    bool move(const Mount& pose);
    bool restore(const Player& player, const Style& style);
    void remove();
    bool update(const Player& player, Style style);
};

} // namespace dp
