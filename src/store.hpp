#pragma once

#include "game.hpp"
#include <string>

namespace dp {

struct Config {
    Style style{};
    bool visible{true};
    UINT key{VK_F10};
    WORD pad{0x21}; // View + D-pad Up
};

class Store {
    std::wstring dir;
    std::wstring ini;
    std::wstring path(const Owner& owner) const;
public:
    bool open(HMODULE module, Config& config);
    bool saveStyle(const Style& style) const;
    bool load(const Owner& owner, Pack& result) const;
    bool save(const Pack& pack) const;
};

} // namespace dp
