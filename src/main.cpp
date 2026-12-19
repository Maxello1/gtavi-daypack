#include "fit.hpp"
#include <atomic>

namespace {
HMODULE self;
dp::Menu menu;
std::atomic<unsigned> pressed{};
std::atomic<UINT> openKey{VK_F10};
const KeroseneApiV1* host{};
uint32_t hostFlags{};
bool disabled{}, deferredOpen{}, resetRequested{};
int showRequest = -1;

void onKey(DWORD key, WORD, BYTE, BOOL, BOOL alt, BOOL held, BOOL released) {
    if (released || held || alt) return;
    if (key && key == openKey.load()) { pressed |= dp::toggle; return; }
    switch (key) {
    case VK_BACK: case VK_ESCAPE: case VK_GAMEPAD_B: pressed |= dp::close; break;
    case VK_UP: case VK_GAMEPAD_DPAD_UP: pressed |= dp::up; break;
    case VK_DOWN: case VK_GAMEPAD_DPAD_DOWN: pressed |= dp::down; break;
    case VK_LEFT: case VK_RIGHT: case VK_GAMEPAD_DPAD_LEFT: case VK_GAMEPAD_DPAD_RIGHT:
        pressed |= dp::tab; break;
    case VK_RETURN: case VK_GAMEPAD_A: pressed |= dp::select; break;
    }
}

void run() {
    menu.start(self);
    openKey = menu.openKey();
    for (;;) {
        unsigned keys = pressed.exchange(0);
        if (showRequest >= 0) { menu.showBag(showRequest != 0); showRequest = -1; }
        if (resetRequested || disabled || (hostFlags & KEROSENE_STATE_CLEAN_MODE)) {
            menu.suspend();
            resetRequested = false;
        } else {
            const bool otherMenu = (hostFlags & KEROSENE_STATE_MENU_OPEN) != 0;
            if (deferredOpen && !otherMenu) { keys = dp::toggle; deferredOpen = false; }
            menu.frame(GetTickCount64(), keys, otherMenu);
        }
        scriptWait(0);
    }
}
void unloading() { menu.suspend(); }

void KEROSENE_CALL monitor(void*, double) {
    if (host) hostFlags = host->get_state(host->context);
}
void KEROSENE_CALL openFromMenu(void*) {
    if (!host) return;
    deferredOpen = true;
    host->notify(host->context, "Close Kerosene to open Daypack");
}
void KEROSENE_CALL visual(void*) {
    showRequest = menu.showing() ? 0 : 1;
    if (host) host->notify(host->context, showRequest ? "Backpack visible on foot" : "Backpack hidden");
}
void KEROSENE_CALL effectsOff(void*, const KeroEventV1*) {
    deferredOpen = false;
    resetRequested = true;
    showRequest = 0;
}
void KEROSENE_CALL shortcut(void*, KeroHotkey, uint32_t event) {
    if (event == KEROSENE_HOTKEY_DOWN) pressed |= dp::toggle;
}
} // namespace

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = module;
        scriptRegister(module, run);
        keyboardHandlerRegister(onKey);
        unloadHandlerRegister(module, unloading);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);
    }
    return TRUE;
}

#define DP_ID "gtavi-daypack"
#define DP_VERSION "0.1.2"
KEROSENE_ADDON_MANIFEST(DP_ID, "Daypack", DP_VERSION, 3);

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    if (!out || out->size < sizeof *out) return KEROSENE_BAD_ARG;
    *out = {sizeof *out, KEROSENE_ADDON_ABI_MAJOR, 3, 0, DP_ID, "Daypack", DP_VERSION};
    return KEROSENE_OK;
}
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (!api || !KEROSENE_API_HAS(api, get_state) || api->abi_major != KEROSENE_ADDON_ABI_MAJOR ||
        api->abi_minor < 3 || !api->menu_create || !api->add_action || !api->register_tick ||
        !api->get_state || !api->subscribe || !api->notify || !api->add_link || !api->add_list ||
        !api->add_int || !api->add_info || !api->item_set_list || !api->item_set_int) return KEROSENE_UNSUPPORTED_ABI;
    menu.configure(self);
    void* ctx = api->context;
    const auto root = api->menu_create(ctx, "Daypack");
    if (!root || !api->add_action(ctx, root, "Open Daypack", "Pack or retrieve items on foot. Put down stash bags first.",
                                  openFromMenu, nullptr) ||
        !dp::registerFitEditor(api, root, menu) ||
        !api->add_action(ctx, root, "Show / hide backpack", "Change the cosmetic for this session. Keeps all stored items.",
                         visual, nullptr) ||
        api->register_tick(ctx, monitor, nullptr) != KEROSENE_OK ||
        !api->subscribe(ctx, KEROSENE_EVENT_EFFECTS_OFF, effectsOff, nullptr)) {
        dp::forgetFitEditor();
        return KEROSENE_ERROR;
    }
    if (KEROSENE_API_HAS(api, add_hotkey_row) && api->register_hotkey && api->add_hotkey_row) {
        const KeroHotkeyDescV1 desc{sizeof desc, "toggle", "Extra shortcut", "Open or close Daypack outside the menu.",
            0, 0, 0, KEROSENE_HOTKEY_KEEP_FROM_GAME, shortcut, nullptr};
        if (const auto key = api->register_hotkey(ctx, &desc)) api->add_hotkey_row(ctx, root, key);
    }
    host = api;
    disabled = false;
    monitor(nullptr, 0);
    return KEROSENE_OK;
}
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown() {
    dp::forgetFitEditor();
    host = nullptr;
    hostFlags = 0;
    deferredOpen = false;
    disabled = resetRequested = true;
}
}
