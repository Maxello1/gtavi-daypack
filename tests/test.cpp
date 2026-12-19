#include "world.hpp"
#include "kerosene_addon.h"
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace dp;
using namespace sim;
namespace fs = std::filesystem;

// Only the game-private pocket credit is substituted in the menu simulations.
// The ASI loader test also exercises the actual unsupported-game guard.
dp::SubmitResult dp::returnSupply(const Player& p, uint32_t id, bool dry) {
    assert(p.owner == world.owner && static_cast<uint32_t>(p.inventory) == world.inventory && id == boost);
    if (world.noRoute) return SubmitResult::Unavailable;
    if (dry) return SubmitResult::Ready;
    ++world.gives;
    if (world.refuse) return SubmitResult::Refused;
    ++world.quantity;
    return SubmitResult::Queued;
}

namespace {
Store store;
fs::path location;
Pack saved() {
    Pack found{};
    assert(store.load(world.owner, found));
    return found;
}

void rules() {
    reset();
    Pack book{world.owner};
    const auto empty = book;
    Inventory inventory{{{boost, stack, 2}, {boost, {{31}}, 1}, {duke, gun, 1}}};
    const Slot item{boost}, pistol{duke, gun};
    assert(book.prepare(inventory, item, Direction::take));
    assert(!book.prepare(inventory, item, Direction::put));
    assert(book.prepare(inventory, item, Direction::put));
    assert(observe(book.pending, inventory) == Observation::unchanged);
    inventory.stacks[1].count = 0;
    assert(observe(book.pending, inventory) == Observation::uncertain); // wrong stack changed
    inventory.stacks[1].count = 1;
    inventory.stacks[0].count = 1;
    assert(observe(book.pending, inventory) == Observation::moved);
    assert(book.apply() && !book.apply() && book.used() == 1);
    inventory.stacks[0].count = 4;
    assert(book.prepare(inventory, item, Direction::take)); // already 5 in pockets
    for (auto& s : book.slots) s = item;
    assert(book.used() == 8 && book.valid() && book.prepare(inventory, item, Direction::put));
    book.slots[0] = pistol;
    assert(!book.valid());
    book = empty;
    assert(!book.prepare(inventory, pistol, Direction::put));
    assert(observe(book.pending, {}) == Observation::uncertain);
    inventory.stacks[2].count = 0;
    assert(observe(book.pending, inventory) == Observation::moved && book.apply() && book.used() == 2);
    inventory.stacks.push_back({duke, {{43}}, 0});
    assert(book.prepare(inventory, pistol, Direction::take));
    inventory.stacks.pop_back();
    inventory.stacks.push_back({items[6].id, {{44}}, 1});
    inventory.stacks.push_back({items[7].id, {{45}}, 1});
    assert(book.prepare(inventory, pistol, Direction::take)); // two handguns equipped
    inventory.stacks.pop_back();
    assert(!book.prepare(inventory, pistol, Direction::take));
    assert(store.save(book));
    assert(saved().pending.slot == pistol);
    auto other = world.owner;
    other.actor = lucia;
    Pack fresh{};
    assert(store.load(other, fresh) && !fresh.used());
    other = world.owner;
    ++other.guid.words[0];
    assert(store.load(other, fresh) && !fresh.used());
    for (const auto& it : items) {
        Pack single{world.owner};
        Inventory mock{{{it.id, stack, 1}}};
        const Slot s{it.id, it.limit ? Guid{} : stack};
        assert(!single.prepare(mock, s, Direction::put));
        mock.stacks[0].count = 0;
        assert(observe(single.pending, mock) == Observation::moved && single.apply() && single.used() == it.cost);
        assert(!single.prepare(mock, s, Direction::take));
        mock.stacks[0].count = 1;
        assert(observe(single.pending, mock) == Observation::moved && single.apply() && !single.used());
    }
    std::cout << "OK  55 item round trips, limits, split stacks, GUIDs and character isolation\n";
}

struct Run {
    Menu menu{};
    uint64_t now{10000};
    Run() { menu.start(nullptr); frame(); frame(0, 1550); }
    ~Run() { menu.suspend(); }
    void frame(unsigned keys = 0, unsigned ms = 100) {
        world.frame();
        now += ms;
        menu.frame(now, keys);
    }
    void open() {
        frame(dp::toggle);
        assert(world.shows("DAYPACK") && fakeHost()->blocked == (VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV));
    }
    void move() {
        frame(dp::select, 500);
        frame();
        frame();
    }
};

bool storyIds() {
    for (const auto actor : {jason, lucia}) {
        for (const uint32_t id : {jasonInventory, 7u, 0x80000000u, 0u, 0xFFFFFFFEu, UINT32_MAX}) {
            reset();
            world.owner.actor = actor;
            world.inventory = id;
            Run run;
            run.frame(dp::toggle);
            if (id == UINT32_MAX) {
                assert(!world.spawned && !world.scans && !fakeHost()->blocked && !world.shows("DAYPACK"));
            } else if (!world.attached || !world.shows("DAYPACK")) {
                std::cerr << "FAIL  " << (actor == jason ? "Jason" : "Lucia") << " inventory 0x"
                          << std::hex << id << "  backpack attached=" << world.attached << "\n" << world.screen;
                return false;
            }
        }
        for (int scenario = 0; scenario < 4; ++scenario) {
            reset();
            world.owner.actor = actor;
            world.indirect = true;
            world.missingOwner = scenario == 1;
            world.duplicateOwner = scenario == 2;
            world.bags = scenario == 3 ? 2 : 0;
            Run run;
            run.frame(dp::toggle);
            if (scenario == 0) assert(world.attached && world.shows("DAYPACK"));
            else assert(!world.spawned && !world.shows("DAYPACK") && !fakeHost()->blocked);
        }
    }
    std::cout << "OK  Both characters with high-bit and ordinary inventory IDs, missing inventory rejected\n";
    std::cout << "OK  Wardrobe lookup, wrong character, duplicate slot and two-bag guard\n";
    return true;
}

void supplies() {
    reset();
    Run r;
    assert(world.scans == 0 && world.attached);
    r.open();
    fakeHost()->saving = 1;
    r.move();
    assert(!world.spendCalls && !saved().used() && world.shows("Autosave"));
    fakeHost()->saving = 0;
    world.noRoute = true;
    r.move();
    assert(!world.spendCalls && !saved().used());
    world.noRoute = false;
    r.move();
    assert(world.spendCalls == 1 && world.quantity == 1 && saved().used() == 1);
    r.move();
    assert(world.spendCalls == 2 && !world.quantity && saved().used() == 2);
    r.frame(dp::close);
    assert(!fakeHost()->blocked);
    r.open();
    world.quantity = 5;
    r.move();
    assert(!world.gives && saved().used() == 2);
    world.quantity = 0;
    world.refuse = true;
    r.move();
    assert(world.gives == 1 && saved().used() == 2 && saved().pending.direction == Direction::none);
    world.refuse = false;
    r.move();
    assert(world.gives == 2 && world.quantity == 1 && saved().used() == 1);
    r.move();
    assert(world.quantity == 2 && !saved().used());
    std::cout << "OK  Menu pack, last unit, refused/full pockets, reload and retrieve\n";
}

void firearms() {
    reset();
    Run r;
    r.open();
    r.frame(dp::down);
    r.move();
    assert(!world.armed && world.trunks == 1 && saved().used() == 2);
    r.frame(dp::tab);
    r.move();
    assert(world.armed && world.trunks == 2 && !saved().used());
    r.frame(dp::tab);
    r.frame(dp::down);
    r.move();
    assert(!world.armed && saved().used() == 2);
    world.armed = true; // game trunk retrieves it without the mod
    r.frame(0, 700);
    assert(saved().used() == 0 && world.trunks == 3);
    std::cout << "OK  Trunk directions, original gun GUID, never equip, external retrieval\n";
}

void bagSafety() {
    reset();
    Run r;
    assert(world.spawned == 1 && world.attached);
    r.open();
    world.bags = 1;
    r.frame(dp::select, 1);
    assert(!world.attached && world.removed == 1 && !world.spendCalls && !fakeHost()->blocked);
    world.handling = true;
    r.frame(dp::toggle);
    world.bags = 2;
    world.handling = false;
    r.frame(dp::toggle);
    assert(!world.live && world.removed == 1 && !fakeHost()->blocked && !world.shows("DAYPACK"));
    world.bags = 1;
    r.frame(dp::toggle);
    assert(world.spawned == 1 && !fakeHost()->blocked);
    world.bags = 0;
    r.frame(0, 500);
    r.frame(0, 1200);
    assert(world.spawned == 1);
    r.frame(0, 400);
    assert(world.spawned == 2 && world.attached);
    world.carrying = true;
    r.frame();
    assert(!world.attached);
    world.carrying = false;
    world.unknown = true;
    r.frame(dp::toggle);
    assert(!fakeHost()->blocked);
    world.unknown = false;
    world.wrongSlot = true;
    r.frame(dp::toggle);
    assert(!fakeHost()->blocked);
    world.wrongSlot = false;
    world.noCarrier = true;
    r.frame(0, 300);
    r.frame(0, 1600);
    assert(world.attached);
    world.inCar = true;
    r.frame();
    assert(!world.attached && !fakeHost()->blocked);
    std::cout << "OK  First and second stash bags, ambiguous slot, carry task, car and delayed restoration\n";
}

void transitions() {
    reset();
    world.bags = 2;
    { Run run; run.frame(dp::toggle); assert(!world.spawned && !fakeHost()->blocked); }
    reset();
    world.interrupted = true;
    { Run run; assert(world.spawned == 1 && !world.attaches && world.removed == 1); }
    reset();
    { Run run; world.stale = true; run.menu.suspend(); assert(!world.removed); }
    reset();
    { Run run; run.open(); world.owner.actor = lucia; run.frame(dp::select);
      assert(!world.spendCalls && !world.attached && !fakeHost()->blocked);
      run.frame(0, 1600);
      run.open();
      assert(world.shows("LUCIA"));
      run.move();
      assert(saved().used() == 1);
      world.owner.actor = jason;
      assert(!saved().used()); }
    reset();
    fakeHost()->version = 1;
    { Run run; run.frame(dp::toggle); assert(!world.spawned && !fakeHost()->blocked); }
    reset();
    fakeHost()->absent = 0x60C53ABAFCC11B47;
    { Run run; run.frame(dp::toggle); assert(!world.spawned && !fakeHost()->blocked); }
    reset();
    { Run run; run.open(); world.badChild = true; run.move(); assert(!world.spendCalls && !fakeHost()->blocked); }
    reset();
    { Run run; run.open(); world.moving = true; run.move(); assert(!world.spendCalls); }
    std::cout << "OK  Pickup during spawn, reused handle, switch leads, missing APIs, bad inventory and movement\n";
}

void interrupted() {
    reset();
    {
        Run r;
        r.open();
        r.frame(dp::select);
        assert(world.quantity == 1 && saved().pending.direction == Direction::put);
        world.bags = 1;
        r.frame(dp::select);
        world.bags = 2;
        r.frame(dp::select);
        assert(!fakeHost()->blocked && world.spendCalls == 1 && !world.live);
    }
    world.bags = 0;
    Run resumed;
    resumed.open();
    resumed.frame(dp::select, 3500);
    assert(saved().used() == 1 && world.spendCalls == 1 && world.quantity == 1);
    resumed.frame(dp::close);
    resumed.open();
    resumed.frame(dp::select, 600);
    assert(world.gives == 1 && saved().pending.direction == Direction::take);
    world.handling = true;
    resumed.frame();
    assert(!fakeHost()->blocked && !world.live);
    world.handling = false;
    resumed.frame(0, 300);
    resumed.frame(0, 1700);
    resumed.open();
    world.quantity = 4; // unrelated pickup. Do not guess or repeat a transfer.
    resumed.frame(dp::select, 3500);
    assert(world.gives == 1 && saved().pending.direction == Direction::take);
    world.quantity = 2;
    resumed.frame(dp::select, 500);
    assert(world.gives == 1 && !saved().used());
    resumed.frame(dp::tab);
    world.failedSpend = true;
    resumed.frame(dp::select, 500);
    resumed.frame(dp::select, 500);
    resumed.frame(dp::select, 3200);
    assert(saved().pending.direction == Direction::none && !saved().used() && world.spendCalls == 2);
    std::cout << "OK  Stash pickup mid-move, durable intent, no replay, unexpected and unchanged counts\n";
}

void badFiles() {
    reset();
    Run r;
    r.open();
    assert(store.save(Pack{world.owner}));
    wchar_t filename[64]{};
    const auto& g = world.owner.guid.words;
    swprintf_s(filename, L"1-Jason-%08X%08X%08X%08X.dpk", g[0], g[1], g[2], g[3]);
    const auto file = location / "Daypack" / filename;
    HANDLE lock = CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    assert(lock != INVALID_HANDLE_VALUE);
    r.move();
    assert(!world.spendCalls && !fakeHost()->blocked);
    CloseHandle(lock);
    std::fstream src(file, std::ios::in | std::ios::out | std::ios::binary);
    src.seekp(15);
    src.put('!');
    src.close();
    Pack p{};
    assert(!store.load(world.owner, p));
    r.frame(dp::toggle);
    assert(!fakeHost()->blocked && !world.spendCalls);
    std::ofstream(file, std::ios::trunc) << "partial";
    assert(!store.load(world.owner, p));
    std::cout << "OK  Locked file refuses spending, damaged and truncated packs rejected\n";
}
} // namespace

namespace {
void* control{};
void WINAPI fiber(void*) { fakeHost()->script(); }
uint32_t flags{};
KeroTickFn tick{};
KeroActionFn openAction{};
KeroEventFn off{};
int actions{};

template<typename Fn> Fn loadExport(HMODULE module, const char* name) {
    auto ptr = GetProcAddress(module, name);
    Fn fn{};
    static_assert(sizeof fn == sizeof ptr);
    std::memcpy(&fn, &ptr, sizeof ptr);
    assert(fn);
    return fn;
}

void loader() {
    reset();
    auto* h = fakeHost();
    const auto path = location / "Daypack.asi";
    HMODULE asi = LoadLibraryW(path.c_str());
    assert(asi && h->keyboard && h->script && h->unload);
    control = ConvertThreadToFiber(nullptr);
    assert(control);
    h->yield = []() { SwitchToFiber(control); };
    auto* script = CreateFiber(0, fiber, nullptr);
    assert(script);
    auto step = [&](DWORD key = 0) {
        world.frame();
        if (key) h->keyboard(key, 1, 0, FALSE, FALSE, FALSE, FALSE);
        if (tick) tick(nullptr, .016);
        SwitchToFiber(script);
    };
    step();
    Sleep(1550);
    step();
    assert(world.attached);
    step(VK_F10);
    assert(h->blocked && world.shows("DAYPACK"));
    const unsigned reads = h->gameBaseReads;
    step(VK_RETURN);
    assert(h->gameBaseReads == reads + 1); // real return path accepted the signed ID
    assert(!world.spendCalls && world.shows("unavailable")); // actual ASI, no game base
    step(VK_ESCAPE);
    assert(!h->blocked);
    h->buttons = 0x21;
    step();
    assert(h->blocked);
    h->buttons = 0;
    step(VK_GAMEPAD_DPAD_DOWN);
    step(VK_GAMEPAD_A);
    assert(!world.armed && world.trunks == 1);
    Sleep(110);
    step();
    Sleep(110);
    step();
    assert(saved().used() == 2);
    world.bags = 1;
    step(VK_GAMEPAD_A);
    assert(!h->blocked && !world.attached && world.removed == 1);
    world.bags = 2;
    step(VK_F10);
    assert(!h->blocked && !world.attached && world.trunks == 1 && world.removed == 1);
    std::cout << "OK  Production ASI standalone load, keyboard, controller, pocket guard and two-bag handoff\n";

    const auto info = loadExport<KeroseneAddonInfoFn>(asi, "kerosene_addon_info");
    const auto start = loadExport<KeroseneAddonInitFn>(asi, "kerosene_addon_init");
    const auto stop = loadExport<KeroseneAddonShutdownFn>(asi, "kerosene_addon_shutdown");
    KeroseneAddonInfoV1 data{};
    data.size = sizeof data;
    assert(info(&data) == KEROSENE_OK && data.abi_minor == 3 && !std::strcmp(data.id, "gtavi-daypack"));
    KeroseneApiV1 api{};
    api.size = sizeof api;
    api.abi_major = 1;
    api.abi_minor = 2;
    assert(start(&api) == KEROSENE_UNSUPPORTED_ABI);
    api.abi_minor = 3;
    api.get_state = [](void*) { return flags; };
    api.menu_create = [](void*, const char*) -> KeroMenu { return 1; };
    api.add_action = [](void*, KeroMenu, const char*, const char*, KeroActionFn fn, void*) -> KeroItem {
        if (!actions++) openAction = fn;
        return 2;
    };
    api.notify = [](void*, const char*) {};
    api.register_tick = [](void*, KeroTickFn fn, void*) -> int32_t { tick = fn; return KEROSENE_OK; };
    api.subscribe = [](void*, uint32_t, KeroEventFn fn, void*) -> int32_t { off = fn; return 1; };
    assert(start(&api) == KEROSENE_OK && openAction && off && tick && actions == 2);
    world.bags = 0;
    flags = KEROSENE_STATE_MENU_OPEN;
    step(VK_F10);
    openAction(nullptr);
    step();
    assert(!h->blocked);
    flags = 0;
    step();
    Sleep(1550);
    step();
    assert(h->blocked && world.shows("Duke 1922"));
    off(nullptr, nullptr);
    step();
    assert(!world.attached && !h->blocked);
    stop();
    step(VK_F10);
    assert(!h->blocked);
    h->unload();
    DeleteFiber(script);
    assert(ConvertFiberToThread());
    assert(FreeLibrary(asi));
    assert(!h->script && !h->keyboard);
    std::cout << "OK  API 1.3 registration, menu handoff, effects off, shutdown and unload\n";
}
} // namespace

int main() {
    wchar_t file[MAX_PATH]{};
    assert(GetModuleFileNameW(nullptr, file, MAX_PATH));
    location = fs::path(file).parent_path();
    assert(location.filename() == "sim");
    Config config{};
    assert(store.open(nullptr, config));
    Host* h = fakeHost();
    h->dispatch = dispatch;
    h->draw = [](const char* text) { world.screen.append(text).push_back('\n'); };
    h->spawn = [](uint64_t key, Object* out) -> BOOL {
        assert(!world.live && !world.bags);
        ++world.spawned;
        world.live = true;
        world.model = key;
        *out = prop;
        if (world.interrupted) world.bags = 1;
        return TRUE;
    };
    if (!storyIds()) return 1;
    rules();
    supplies();
    firearms();
    bagSafety();
    transitions();
    interrupted();
    badFiles();
    loader();
    std::cout << "All offline checks passed.\n";
}
