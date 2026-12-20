#pragma once

#include "store.hpp"
#include "motion.hpp"
#include "straps.hpp"
#include <string>

namespace dp {

enum Key : unsigned { toggle = 1, close = 2, up = 4, down = 8, tab = 16, select = 32 };

class Menu {
    Config config{};
    Store store{};
    Wearable bag{};
    wardrobe::Layer straps{};
    Motion motion{};
    Style savedStyle{};
    std::array<Style, 3> fittings{};
    bool configured{}, fitDirty{}, fitFailed{};
    uint64_t swapAt{};
    bool ready{}, storageReady{}, visible{}, opened{}, waiting{}, previousPad{}, settled{}, opening{};
    uint64_t nextCheck{}, clearSince{}, nextSpawn{}, nextScan{}, transferAt{}, lastMove{}, messageUntil{};
    Player stable{};
    Pack pack{};
    Inventory contents{};
    std::vector<Slot> rows;
    Direction page{Direction::put};
    size_t cursor{};
    std::string message;
    void say(const std::string& text, uint64_t now);
    void redraw(uint64_t now);
    void updateRows();
    void transfer(uint64_t now);
    void resolve(uint64_t now, bool confirm);
    bool refresh(uint64_t now);
    bool persist(const Pack& change, uint64_t now);
    bool pending() const { return pack.pending.direction != Direction::none; }
public:
    void configure(HMODULE module);
    void start(HMODULE module);
    void suspend();
    void showBag(bool show);
    void frame(uint64_t now, unsigned keys, bool otherMenu = false);
    void preview(const Style& style, uint64_t now);
    Style forModel(int model) const;
    bool saveFit();
    const Style& fit() const { return config.style; }
    const Style& savedFit() const { return savedStyle; }
    const char* fitStatus() const;
    UINT openKey() const { return config.key; }
    bool showing() const { return visible; }
};

} // namespace dp
