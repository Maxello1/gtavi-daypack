// Test double, loaded only from build/sim beside the test executable.
#define VICEHOOK_BUILDING
#include "host.hpp"
#include <cassert>

namespace {
Host api{};
uint64_t current{}, cells[32]{};
unsigned n{};
}

VH_API Host* fakeHost() { return &api; }
VH_API uint32_t getGameVersion() { return api.version; }
VH_API int autosaveRunning() { return api.saving; }
VH_API void* getGameBase() { ++api.gameBaseReads; return nullptr; }
VH_API void logLine(const char* line) { assert(line && *line); }
VH_API BOOL nativeExists(uint64_t id) { return api.absent != id; }
VH_API void nativeInit(uint64_t id) { assert(nativeExists(id)); current = id; n = 0; }
VH_API void nativePush64(uint64_t arg) { assert(n < 32); cells[n++] = arg; }
VH_API uint64_t* nativeCall() { return api.dispatch(current, cells, n); }
VH_API void scriptRegister(HMODULE, void (*fn)()) { api.script = fn; }
VH_API void scriptUnregister(HMODULE) { api.script = api.unload = nullptr; }
VH_API void scriptWait(DWORD) { api.yield(); }
VH_API void keyboardHandlerRegister(KeyboardHandler fn) { api.keyboard = fn; }
VH_API void keyboardHandlerUnregister(KeyboardHandler) { api.keyboard = nullptr; }
VH_API void unloadHandlerRegister(HMODULE, void (*fn)()) { api.unload = fn; }
VH_API BOOL spawnObject(uint64_t key, Vector3, Object* out) { return api.spawn(key, out); }
VH_API BOOL getPadState(VhPad* pad) { pad->buttons = api.buttons; return TRUE; }
VH_API void blockGameInput(uint32_t flags) { api.blocked |= flags; }
VH_API void drawRect(float, float, float, float, uint32_t) {}
VH_API void drawText(const char* label, float, float, float, uint32_t, int) { api.draw(label); }
