#pragma once

#include "game.hpp"

namespace dp::wardrobe {

struct Piece {
    uint32_t item{}, pack{}, flags{}, padding{};
};
struct Slot {
    uint32_t item{};
    uintptr_t record{}; // Identity only. Never dereference a cached record.
    bool another{};
};
enum class Load { unavailable, streaming, ready };

// Isolated build-specific calls. No inventory requests or outfit rebuilds.
bool read(Ped target, Slot& worn);
Load stream(Ped target, uint32_t item, Piece& key, bool request);

class Layer {
    enum class State { off, loading, checking, on, blocked, failed };
    State state{};
    Ped target{};
    Piece key{};
    uintptr_t ours{};
    uint32_t wanted{};
    uint64_t since{}, checkAt{}, retryAfter{};
    unsigned missedReads{};
    bool submitted{};
public:
    void clear();
    void update(const Player& player, Straps mode, uint64_t now);
    const char* status() const;
};

} // namespace dp::wardrobe
