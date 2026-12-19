#pragma once

#include "main.h"

struct Host {
    uint32_t version{0x6AF783D4};
    uint64_t absent{};
    uint64_t* (*dispatch)(uint64_t, const uint64_t*, unsigned){};
    BOOL (*spawn)(uint64_t, Object*){};
    void (*draw)(const char*){};
    void (*yield)(){};
    void (*script)(){};
    void (*unload)(){};
    KeyboardHandler keyboard{};
    uint32_t blocked{};
    int saving{};
    unsigned gameBaseReads{};
    WORD buttons{};
};
VH_API Host* fakeHost();
