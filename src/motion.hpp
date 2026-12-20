#pragma once

#include "game.hpp"

namespace dp {

// The menu never waits for a clip. The object and character advance together.
class Motion {
    enum class Stage { loading, opening, holding, returning };
    Ped actor{};
    Object prop{};
    Stage stage{};
    bool full{}, paired{}, hand{}, aligned{}, confirmed{};
    uint64_t since{}, checkAt{};
    uint32_t clipStart{};
    float closest{10.f};
    Mount worn{};
    bool position(Wearable& bag, uint32_t elapsed);
    void stopPair(const Wearable& bag);
    bool startPair(Stage next, uint64_t now, uint32_t gameTime);
public:
    bool active() const { return actor.valid(); }
    bool onBack() const { return !active() || (hand && !aligned); }
    void begin(const Player& player, Wearable& bag, const Style& style, uint64_t now);
    void tick(const Player& player, Wearable& bag, const Style& style, uint64_t now, bool open);
    void finish(const Player& player, Wearable& bag, const Style& style);
    void cancel(const Wearable& bag);
};

} // namespace dp
