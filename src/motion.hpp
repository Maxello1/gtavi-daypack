#pragma once

#include "game.hpp"

namespace dp {

// One cosmetic interaction owns the prop trajectory and any clips it submitted.
// The inventory can open, move an item or close without waiting for either.
class Motion {
    enum class Gesture { none, open, search, reach, close };
    Ped actor{};
    Vector3 home{}, correction{};
    float progress{};
    uint64_t started{}, previous{}, nextPose{}, reachUntil{}, submitted{};
    bool streaming{}, verified{}, checked{}, moved{}, wasOpen{};
    Gesture current{};
    void stopClip();
    void release();
    void gesture(Gesture wanted, uint64_t now);
public:
    bool active() const { return actor.valid(); }
    void begin(const Player& player, Wearable& bag, const Style& style, uint64_t now);
    void reach(uint64_t now);
    void tick(const Player& player, Wearable& bag, const Style& style, uint64_t now, bool open);
    void finish(const Player& player, Wearable& bag, const Style& style);
    void cancel();
};

} // namespace dp
