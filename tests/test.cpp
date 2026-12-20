#include "world.hpp"
#include "editor.hpp"
#include "shoulders.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace dp;
using namespace sim;
namespace fs = std::filesystem;

bool dp::wardrobe::read(Ped target, Slot& out) {
    assert(target == me);
    out = {world.strapID,world.strapRecord,world.strapBusy};
    return !world.clothesMissing;
}
dp::wardrobe::Load dp::wardrobe::stream(Ped target, uint32_t item, Piece& key, bool request) {
    assert(target == me && item);
    if (request) {
        ++world.streamsForStraps;
        key = {item,0x44E21C90,0xff0f0000u,0};
    }
    return world.clothesStreaming ? Load::streaming : Load::ready;
}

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
    explicit Run(const Style& style) {
        menu.start(nullptr);
        menu.preview(style, now);
        frame();
        frame(0,1550);
    }
    ~Run() { menu.suspend(); }
    void frame(unsigned keys = 0, unsigned ms = 100) {
        world.frame();
        now += ms;
        world.gameMs += ms;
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
            } else if ((!world.attached && !world.frozen) || !world.shows("DAYPACK")) {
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
            if (scenario == 0) assert((world.attached || world.frozen) && world.shows("DAYPACK"));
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

bool degreesNear(float actual, float expected) {
    return std::abs(actual-expected) < .0001f;
}

// Exercise the older +1 yaw adjustment independently of the -1 preset.
struct RootRun : Run {
    RootRun() : Run(Style{3,Animation::full,Straps::builtIn,0,{0,-12,0,0,0,1}}) {}
};

void shoulderFit() {
    for (auto actor : {jason, lucia}) {
        reset();
        world.owner.actor = actor;
        RootRun r;
        assert(world.attached && !world.attachedBone && !world.requestedBone);
        assert(std::strcmp(r.menu.fitStatus(), "On root") == 0);
        const auto back = world.offset;
        assert(back.z == (actor == jason ? .465f : .425f) && back.y == -.12f && degreesNear(world.rotation.z,177.94453f));
        const auto rotation = rig::rotation(world.rotation);
        assert(rotation.world({0,.10f,0}).y < 0);
        for (int side : {-1,1}) {
            auto crest = rig::add(back,rotation.world({side*.11f,-.08f,.067f}));
            auto strap = rig::add(back,rotation.world({side*.13f,-.17f,-.05f}));
            assert(crest.z > back.z+.06f && std::abs(crest.y) < .05f);
            assert(crest.x*side < -.10f && strap.y > .04f && strap.z < back.z);
        }
        for (int i = 0; i < 50; ++i) r.frame();
        assert(world.attaches == 1 && !world.plays && !world.positions);
        r.open();
        assert(world.detaches == 1 && world.frozen && world.clip == 0x7AA5B7F4 && !world.propClip);
        assert(world.offset.z == back.z && degreesNear(world.rotation.z,177.94453f));
        auto sample = [&](int steps) {
            for (int i = 0; i < steps; ++i) {
                const auto before = world.offset, angle = world.rotation;
                r.frame(0,20);
                assert(world.frozen && !world.attached && world.detaches == 1 && world.offset.z > .07f);
                const auto shift = rig::sub(world.offset,before);
                const auto turn = rig::sub(world.rotation,angle);
                if (rig::dot(shift,shift) >= .04f*.04f || rig::dot(turn,turn) >= 12.f*12.f)
                    std::cerr << "at " << i*20 << " ms, delta " << shift.x << "," << shift.y << "," << shift.z
                              << " angles " << turn.x << "," << turn.y << "," << turn.z << "\n";
                assert(rig::dot(shift,shift) < .04f*.04f && rig::dot(turn,turn) < 12.f*12.f);
                // Sweep three points inside the main compartment against
                // a simple torso cross section. This is a geometry guard,
                // independent of whether the native reports playback.
                for (float z : {-.08f,-.19f,-.30f}) {
                    const auto center = rig::add(world.offset,rig::rotation(world.rotation).world({0,.08f,z}));
                    const float x=center.x/.18f, y=center.y/.12f;
                    assert(x*x+y*y > 1.f);
                }
            }
        };
        sample(229);
        r.frame(0,20);
        assert(world.offset.x < -.19f && world.offset.z > .13f && world.clip == 0x6FAD1258 && !world.propClip);
        const auto writes = world.positions;
        r.frame(0,400);
        assert(world.positions == writes && world.rotation.z == 83);
        world.heading = 359;
        r.frame();
        assert(world.rotation.z == 82);
        world.heading = 1;
        r.frame();
        assert(world.rotation.z == 84);
        world.heading = 0;
        r.frame(dp::close);
        assert(!fakeHost()->blocked && world.clip == 0x1587F52D);
        sample(164);
        r.frame(0,20);
        assert(world.attached && !world.frozen && world.spawned == 1 && !world.clip && !world.propClip);
        assert(world.detaches == 1 && world.attaches == 2 && world.offset.z == back.z && degreesNear(world.rotation.z,177.94453f));
        for (int i : {1,2,3,1,3,2,3}) {
            auto f = r.menu.forModel(i);
            if (i != 3) { f.bone = 0x384D; f.axes[5] = i*22; }
            r.menu.preview(f,r.now);
            r.frame(0,350);
            if (i == 3) assert(!world.attachedBone && degreesNear(world.rotation.z,177.94453f) && world.offset.z == back.z);
            else assert(world.attachedBone == 17 && degreesNear(world.rotation.z,i*22.f));
        }
        assert(r.menu.forModel(2).axes[5] == 44 && r.menu.forModel(1).axes[5] == 22);
        world.badPoint = true;
        r.open();
        assert(world.attached && !world.frozen && !world.clip && world.shows("DAYPACK"));
    }
    reset();
    {
        RootRun r;
        auto f = r.menu.fit();
        f.axes[3] = 360;
        f.axes[4] = 270;
        f.animation = Animation::bag;
        r.menu.preview(f,r.now);
        r.frame();
        fakeHost()->absent = 0xB818030E885E113A;
        r.open();
        assert(world.frozen && !world.plays && !world.streams);
        assert(world.rotation.x == 0 && world.rotation.y == -90);
        world.moving = true;
        r.frame();
        assert(world.attached && !world.frozen && degreesNear(world.rotation.x,360) && degreesNear(world.rotation.y,270));
    }
    std::cout << "OK  Both root fits, model swaps, continuous sweep, grip turns, invalid position and return\n";
}

void outfitStraps() {
    for (auto actor : {jason,lucia}) {
        reset();
        world.owner.actor = actor;
        RootRun r;
        assert(!world.streamsForStraps);
        auto f = r.menu.fit();
        f.straps = Straps::ws05;
        r.menu.preview(f,r.now);
        world.clothesStreaming = true;
        r.frame();
        r.frame();
        assert(world.streamsForStraps == 1 && !world.fitted);
        world.clothesStreaming = false;
        r.frame();
        r.frame();
        assert(world.strapID == (actor == jason ? 0x016E474Bu : 0x67CEEB4Cu) && world.attaches == 1);
        assert(!std::strcmp(r.menu.fitStatus(),"Outfit straps"));
        r.open();
        assert(!world.strapID && world.unfitted == 1);
        r.frame(dp::close,4600);
        r.frame(0,3300);
        r.frame();
        r.frame();
        assert(world.fitted == 2);
        f.straps = Straps::outfit;
        r.menu.preview(f,r.now);
        r.frame();
        r.frame();
        assert(world.strapID == (actor == jason ? 0xEAAB6B3Du : 0xC8E21801u));
        world.bags = 1;
        r.frame();
        assert(!world.strapID && !world.live && world.unfitted == 3);
    }
    for (int i=0; i<6; ++i) {
        reset();
        RootRun r;
        if (i == 0) { world.strapID = 0x016E474B; world.strapRecord = 32; }
        if (i == 1) world.strapBusy = true;
        if (i == 2) world.clothesMissing = true;
        if (i == 3) world.clothesStreaming = true;
        if (i == 4) fakeHost()->absent = 0xD91AA37E72B91618;
        auto f = r.menu.fit();
        f.straps = Straps::ws05;
        r.menu.preview(f,r.now);
        r.frame();
        r.frame();
        r.frame(0,2000);
        if (i == 5) { assert(world.fitted == 1); ++world.strapRecord; }
        else assert(!world.fitted);
        r.menu.suspend();
        assert(!world.unfitted && !world.live);
        if (i==0 || i==5) assert(world.strapID == 0x016E474B);
    }
    std::cout << "OK  WS05 and regular straps, existing outfits, streaming, replacement and stash pickup\n";
}

void changeOutfit() {
    for (int i=0; i<5; ++i) {
        reset();
        Run r;
        assert(world.fitted == 1 && world.strapID == 0x905B7B49);
        world.strapID = 0;
        world.strapRecord = 0;
        world.clothesMissing = i == 4;
        r.frame(0,900);
        if (world.clothesMissing) {
            world.clothesMissing = false;
            r.frame(0,800);
        }
        r.frame(0,1400);
        assert(world.fitted == 1 && !world.strapID && !world.unfitted);
        if (i==1) { world.strapID = 0x1234; world.strapRecord = 99; }
        if (i==2) world.strapBusy = true;
        if (i==3) world.bags = 1;
        r.frame(0,150);
        if (i==0 || i==4) {
            assert(world.strapID == 0x905B7B49 && world.fitted == 2 && !world.unfitted);
            world.strapID = 0;
            world.strapRecord = 0;
            r.frame(0,900);
            r.frame(0,2000);
            assert(world.fitted == 2);
        } else {
            assert(world.fitted == 1 && !world.unfitted);
            if (i==1) assert(world.strapID == 0x1234 && world.strapRecord == 99);
            if (i==3) assert(!world.live);
        }
    }
    std::cout << "OK  Strap recovery after clothing change, occupied outfit, repeat rejection and real pickup\n";
}

void animations() {
    struct PairRun : RootRun {
        PairRun() {
            auto f = menu.fit();
            f.animation = Animation::paired;
            menu.preview(f, now);
        }
    };
    constexpr uint32_t opening = 0x7AA5B7F4, holding = 0x6FAD1258, returning = 0x1587F52D;
    constexpr uint32_t openingBag = 0x4EEAE319, holdingBag = 0x974C7435, returningBag = 0x81DFFF98;
    for (const auto actor : {jason, lucia}) {
        reset();
        world.owner.actor = actor;
        PairRun r;
        auto fit = r.menu.fit();
        assert(fit.rucksack());
        fit.bone = actor == jason ? 0 : 0x384D;
        fit.axes = {4, -15, 8, 12, 31, 14};
        r.menu.preview(fit, r.now);
        r.frame();
        const auto count = world.spawned;
        const auto back = world.offset;
        const auto bone = world.attachedBone;
        const auto angles = world.rotation;
        world.socketPose = {{.025f,-.145f,.49f},{2.f,-5.f,-179.f}};
        r.open();
        if (bone) assert(world.offset.z == .49f && world.rotation.z == 181);
        assert(world.clip == opening && world.propClip == openingBag && world.streams == 2);
        assert(world.offset.z > .47f && world.offset.y < -.12f && !world.attachedBone);
        // F10 and transfers are live before the first animation finishes.
        r.move();
        assert(world.spendCalls == 1 && saved().used() == 1);
        r.frame(dp::tab, 200);
        assert(world.clip == opening && world.plays == 2 && !world.gives);
        r.frame(0, 3699);
        assert(world.clip == opening && world.propClip == openingBag);
        r.frame(0, 1);
        assert(world.clip == holding && world.propClip == holdingBag);
        assert(world.offset.x < -.19f && world.offset.y < -.10f && world.offset.z > .13f);
        const int mounts = world.attaches;
        for (int i = 0; i < 250; ++i) r.frame(0, 20);
        assert(world.attaches == mounts && world.rotation.z == 83 && world.plays == 4);
        r.frame(dp::close);
        assert(world.clip == returning && world.propClip == returningBag && !fakeHost()->blocked);
        r.frame(0, 3299);
        assert(world.clip == returning && world.attaches == mounts);
        assert(world.offset.z > .47f && world.offset.y < -.12f);
        r.frame(0, 1);
        assert(!world.clip && !world.propClip && world.stops == world.plays && world.releases == 2);
        assert(world.spawned == count && world.attachedBone == bone && world.attaches == mounts + 1);
        assert(world.rotation.z == angles.z && world.rotation.y == angles.y && world.offset.y == back.y);
        assert(world.spendCalls == 1 && !world.gives && world.plays == 6);
    }
    reset();
    {
        PairRun r;
        r.open();
        r.frame(dp::close, 250);
        assert(!fakeHost()->blocked && world.clip == opening);
        r.frame(0, 4350);
        assert(world.clip == returning && world.propClip == returningBag);
        r.open();
        assert(world.plays == 4 && world.streams == 2);
        r.frame(0, 3200);
        assert(world.clip == opening && world.propClip == openingBag);
        world.bags = 1;
        r.frame(0, 2);
        assert(!world.live && world.stops == world.plays && world.releases == 2 && !fakeHost()->blocked);
        world.bags = 2;
        r.frame(dp::toggle);
        assert(!world.live && !world.spendCalls && !world.gives);
    }
    for (int i = 0; i < 10; ++i) {
        reset();
        PairRun r;
        if (i == 0) world.delayClips = true;
        if (i == 1) fakeHost()->absent = 0xB818030E885E113A;
        if (i == 2) world.refuseClip = true;
        if (i == 3) world.refuseProp = true;
        if (i == 4 || i == 5 || i == 6) {
            auto fit = r.menu.fit();
            if (i == 4) fit.animation = Animation::off;
            else fit.model = i - 4;
            r.menu.preview(fit, r.now);
            r.frame(0, 300);
        }
        if (i == 7) r.menu.showBag(false);
        if (i == 8) fakeHost()->absent = 0x294E68AB82610485;
        if (i == 9) world.aiming = true;
        r.open();
        r.frame(0, 350);
        r.frame(0, 1250);
        assert(world.shows("DAYPACK") && !world.spendCalls);
        assert(!world.clip && !world.propClip && world.stops == world.plays && world.releases == world.streams);
        assert(world.plays == ((i == 2 || i == 3) ? 2 : 0));
        if (i == 7) assert(!world.live);
        else assert(world.attached && world.offset.y < 0.f);
        r.move();
        assert(world.spendCalls == 1 && saved().used() == 1);
    }
    for (int i = 0; i < 6; ++i) {
        reset();
        PairRun r;
        r.open();
        r.frame(0, 4800);
        r.frame(0, 300);
        assert(world.clip == holding && world.propClip == holdingBag);
        if (i == 0) world.aiming = true;
        if (i == 1) world.moving = true;
        if (i == 2) world.refuseProp = true;
        if (i == 3) world.refuseClip = true;
        if (i == 4) r.menu.frame(r.now + 300, 0, true);
        else if (i == 5) r.menu.showBag(false);
        else r.frame(0, 300);
        assert(!world.clip && !world.propClip && world.streams == world.releases);
        assert(i == 5 ? !world.live : world.attached && world.offset.y < 0.f);
    }
    reset();
    {
        PairRun r;
        world.delayClips = true;
        r.open();
        assert(!world.clip && world.shows("DAYPACK"));
        world.delayClips = false;
        world.gameMs = UINT32_MAX - 1100;
        r.frame(0, 180);
        assert(world.clip == opening);
        r.menu.frame(r.now + 6000, 0); // game clock paused
        assert(world.clip == opening);
        r.now += 6000;
        r.frame(0, 4600); // game timer wrapped
        r.frame(0, 55000);
        assert(world.clip == holding && world.propClip == holdingBag);
        r.menu.suspend();
        assert(world.plays == world.stops && !world.live);
    }
    reset();
    {
        PairRun r;
        world.dict = 0xBC9CC230;
        world.clip = opening; // owned by another script
        r.open();
        r.menu.suspend();
        assert(!world.stops && !world.plays && world.clip == opening && world.releases == 2);
    }
    reset();
    {
        Menu menu;
        menu.start(nullptr);
        menu.frame(100, dp::toggle);
        menu.frame(1700, 0);
        assert(world.clip == opening && world.spawned == 1);
        world.stale = true;
        menu.suspend();
        assert(!world.clip && world.stops == 1 && !world.removed); // reused object is left alone
    }
    std::cout << "OK  Optional native pair, immediate transfers, early close, clock and interruptions\n";
}

void missionFit() {
    constexpr uint32_t opening = 0x7AA5B7F4, holding = 0x6FAD1258, returning = 0x1587F52D;
    for (const auto actor : {jason,lucia}) {
        reset();
        world.owner.actor = actor;
        const auto kit = actor == jason ? 0x905B7B49u : 0xFFF96E64u;
        Run r;
        auto worn = [&] {
            assert(world.attached && world.requestedBone == 0x384E && world.attachedBone == 17);
            assert(world.model == 0x57147A01FDD70491ull);
            assert(world.offset.x == .155f && world.offset.y == -.13f && world.offset.z == 0);
            assert(world.rotation.x == 0 && degreesNear(world.rotation.y,-90) && degreesNear(world.rotation.z,-176));
            assert(!world.positions && !world.propClip && !world.frozen);
        };
        worn();
        assert(world.strapID == kit);
        for (int i = 0; i < 10; ++i) { world.heading += 39.f; r.frame(); }
        assert(world.attaches == 1 && world.fitted == 1);
        for (int i : {1,2,3,2,3}) {
            r.menu.preview(r.menu.forModel(i),r.now);
            r.frame(0,320);
            if (i == 3) { worn(); assert(world.strapID == kit); }
            else assert(!world.strapID && !world.attachedBone);
        }
        auto trim = r.menu.fit();
        trim.axes[0] = 4;
        trim.axes[2] = 2;
        trim.axes[5] = 12;
        const auto pose = rig::spine(trim);
        assert(pose.position.x == .175f && pose.position.z == -.04f);
        const auto basis = rig::rotation(world.rotation);
        const auto expected = basis.world(rig::rotation({0,0,12}).forward);
        assert(rig::dot(expected,rig::rotation(pose.angles).forward) > .9999f);

        const auto mounts = world.attaches, props = world.spawned;
        world.handPose.position.x = .55f;
        r.open();
        assert(world.clip == opening && world.strapID == kit);
        r.frame(dp::select,150); // Storage is active even before contact.
        assert(world.spendCalls == 1 && world.attachedBone == 17);
        world.handPose = world.socketPose;
        world.handPose.angles.z = 0;
        r.frame(0,170);
        assert(world.attachedBone == 17); // correct position, facing away
        world.handPose = world.socketPose;
        r.frame(0,100);
        assert(world.attachedBone == 163 && world.requestedBone == 0x934D && !world.strapID);
        assert(!rig::dot(world.offset,world.offset) && !rig::dot(world.rotation,world.rotation));
        world.handPose.position = {-.25f,-.04f,.18f};
        r.frame(0,4180);
        assert(world.clip == holding && saved().used() == 1);
        for (int i = 0; i < 100; ++i) r.frame(0,20);
        assert(world.attaches == mounts+1 && !world.positions && !world.propClip && !world.frozen);
        r.frame(dp::close);
        assert(!fakeHost()->blocked && world.clip == returning);
        r.frame(0,500);
        assert(world.attachedBone == 163 && !world.strapID);
        world.handPose = world.socketPose;
        r.frame(0,250);
        worn();
        r.frame(0,2550);
        assert(world.attaches == mounts+2 && world.strapID == kit && !world.clip && world.spawned == props);
        assert(world.plays == 3 && world.stops == 3 && world.releases == 2);
    }
    for (int i=0; i<8; ++i) {
        reset();
        if (i == 0) world.handPose.position.y = .3f;
        if (i == 1) world.handIndex = -1;
        if (i == 2) world.badFrame = true;
        if (i == 3) fakeHost()->absent = 0xBF1794B1E83F8039;
        if (i == 4) world.refuseClip = true;
        if (i == 5) world.handPose.angles.y = 180;
        if (i == 6) world.handPose.angles.x = NAN;
        Run r;
        r.open();
        if (i==7) world.failAttachment = true;
        r.frame(0,310);
        r.frame(0,1300);
        assert(world.shows("DAYPACK") && !world.clip && world.attached);
        if (i == 3) assert(!world.attachedBone && degreesNear(world.rotation.z,175.94453f)); // cannot check the spine
        else assert(world.attachedBone == 17);
        assert(!world.frozen && !world.positions && !world.propClip && world.streams == world.releases);
        assert(world.strapID == 0x905B7B49 && world.fitted == 1);
    }
    for (int i=0; i<5; ++i) {
        reset();
        Run r;
        r.open();
        r.frame(0,320);
        assert(world.attachedBone == 163 && !world.strapID);
        if (i==0) world.bags = 1;
        if (i==1) world.carrying = true;
        if (i==2) world.moving = true;
        if (i==3) world.bags = 2;
        if (i==4) {
            r.frame(dp::close,180);
            assert(!fakeHost()->blocked);
            r.frame(0,4100);
            assert(world.clip == returning);
            world.handPose.position.x = .6f;
            r.frame(0,1600);
            assert(world.attachedBone == 17);
            r.frame(0,1700);
        } else r.frame();
        assert(!world.clip && !world.frozen && !world.positions && world.streams == world.releases);
        if (i==2 || i==4) assert(world.attached && world.attachedBone == 17);
        else assert(!world.live && !world.strapID && !fakeHost()->blocked);
    }
    reset();
    world.boneIndex = -1;
    {
        Run r;
        assert(!world.attachedBone && degreesNear(world.rotation.z,175.94453f) && world.offset.y == -.12f);
        assert(!std::strcmp(r.menu.fitStatus(),"Root fallback"));
        assert(world.offset.z == .465f);
    }
    for (auto model : {Style::rucksackKey, uint64_t(0xC0FFEE)}) {
        reset();
        Run r;
        world.carrying = true;
        world.carriedModel = model;
        r.frame();
        assert(!world.live && world.fitted == 1);
        assert(world.unfitted == (model == Style::rucksackKey ? 0 : 1));
    }
    reset();
    world.strapID = 0x905B7B49;
    world.strapRecord = 39;
    { Run r; r.open(); r.frame(0,310); }
    assert(!world.fitted && !world.unfitted && world.strapRecord == 39);
    std::cout << "OK  Mission fit, straps, grip alignment, release, missed reach and stash interruptions\n";
}

void attachmentUnits() {
    // Both 0.1.8 attempts measured these same axis dot products at a
    // zero pivot gap. The engine read all three encodings as ZXY radians.
    struct Probe { Vector3 sent; float forward, up; };
    const Probe probes[] = {
        {{0,-90,-176},-.990f,-.885f},
        {{-4,90,180},-.427f,-.327f},
        {{-90,86,-90},-.228f,.175f}
    };
    const auto target = rig::rotation({0,-90,-176});
    for (const auto& p : probes) {
        const auto forward = nativeTurn(p.sent,MountOrder::zxy,{0,1,0});
        const auto up = nativeTurn(p.sent,MountOrder::zxy,{0,0,1});
        assert(std::abs(rig::dot(forward,target.forward)-p.forward) < .00055f);
        assert(std::abs(rig::dot(up,target.up)-p.up) < .00055f);
    }
    reset();
    Run r;
    assert(world.shown && world.attachedTag == Style::topSpine && world.attaches == 1);
    assert(std::abs(world.attachRadians.y+1.57079633f)<.00001f);
    assert(std::abs(world.attachRadians.z+3.07177948f)<.00001f);
    // A turn and a bend should move the pack with the socket without
    // a new attachment or a world-space correction.
    world.socketPose = {{.13f,-.09f,.42f},{-23,9,115}};
    r.frame();
    const auto up = rig::sub(propPoint(world,{0,0,1}),world.socketPose.position);
    assert(rig::dot(up,rig::rotation(world.socketPose.angles).up) > .99999f);
    assert(world.attaches == 1 && world.positions == 0);
    auto style = r.menu.fit();
    style.bone = 0;
    style.axes = Style::onRoot;
    r.menu.preview(style,r.now);
    r.frame();
    const auto yaw = world.attachRadians.z;
    assert(!world.attachedBone && std::abs(std::cos(yaw)-std::cos(179.f)) < .00001f);
    assert(std::abs(std::sin(yaw)-std::sin(179.f)) < .00001f);
    ++style.axes[5];
    r.menu.preview(style,r.now);
    r.frame();
    assert(std::abs(world.attachRadians.z-yaw-.017453293f) < .00001f);
    std::cout << "OK  Recorded axis errors, radian attachment, moving spine, previous Root pose and one-degree yaw\n";
}

void attachmentReadback() {
    for (auto order : {MountOrder::zxy,MountOrder::yxz,MountOrder::xyz}) {
        reset();
        world.nativeOrder = order;
        Run r;
        if (order != MountOrder::zxy) {
            assert(world.attached && !world.shown && !world.strapID);
            assert(rig::dot(rig::sub(propPoint(world,{0,0,.25f}),world.socketPose.position),
                            rig::rotation(world.socketPose.angles).up) < -.24f);
        }
        for (int i=0; i<4; ++i) r.frame(0,40);
        assert(world.shown && world.attachedTag == Style::topSpine);
        assert(world.spawned == 1 && world.strapID == 0x905B7B49 && world.fitted == 1);
        const auto axis = rig::sub(propPoint(world,{0,0,.25f}),world.socketPose.position);
        assert(rig::dot(axis,rig::rotation(world.socketPose.angles).up) > .249f);
        const auto scans = world.placementReads, attaches = world.attaches;
        for (int i=0; i<120; ++i) r.frame();
        assert(world.attaches == attaches && world.placementReads == scans);
        r.open();
        r.frame(0,320);
        assert(world.attachedTag == 0x934D && !world.strapID);
        r.frame(dp::close,4280);
        r.frame(0,3300);
        assert(world.attachedTag == Style::topSpine && world.attaches == attaches+2);
        auto trim = r.menu.fit();
        trim.axes = {2,-15,3,7,-13,17};
        r.menu.preview(trim,r.now);
        r.frame();
        assert(world.attachedTag == Style::topSpine && world.shown && world.attaches == attaches+3);
    }
    reset();
    world.delayed = true;
    {
        Run r;
        assert(!world.shown && world.attached);
        world.delayed = false;
        r.frame(0,30);
        assert(world.shown && world.attaches == 1);
    }
    for (float roll : {90.f,180.f}) {
        reset();
        world.socketPose.angles.y = roll;
        Run r;
        assert(!world.shown);
        for (int i=0;i<3;++i) r.frame(0,30);
        assert(world.shown && !world.attachedBone && degreesNear(world.rotation.z,175.94453f));
    }
    reset();
    world.inverted = true;
    {
        Run r;
        r.open();
        assert(world.shows("DAYPACK") && !world.shown && !world.plays);
        r.frame();
        r.frame();
        assert(world.shown && !world.attachedBone && degreesNear(world.rotation.z,175.94453f) && world.attaches == 4);
        assert(world.spawned == 1 && world.clip == 0x7AA5B7F4 && !world.frozen);
    }
    reset();
    world.nativeOrder = MountOrder::yxz;
    {
        Run r;
        world.bags = 1;
        r.frame(0,16);
        assert(!world.shown && !world.live && world.removed == 1 && !world.fitted && world.attaches == 1);
    }
    std::cout << "OK  Hidden spine checks, inverted mount, delayed transforms, Root fallback and pickup during fitting\n";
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
KeroEventFn off{};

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
    const auto ini = location / "Daypack.ini";
    assert(!fs::exists(ini));
    {
        std::ofstream(ini) << "[Daypack]\nModel=3\nForward=-18\nUp=2\nBone=24818\n[Untouched]\nFavorite=716\n";
        Store previous;
        Config config{};
        assert(previous.open(nullptr,config) && config.style.axes == Style::shoulder && config.style.bone == Style::topSpine);
        std::ofstream(ini) << "[Daypack]\nFitVersion=2\nModel=3\nForward=-12\nUp=0\nYaw=0\nBone=24818\n";
        assert(previous.open(nullptr,config) && config.style.axes == Style::shoulder && config.style.bone == Style::topSpine);
        config.style.axes = Style::casual;
        config.style.straps = Straps::ws05;
        assert(previous.saveStyle(config.style)); // The same values are allowed as deliberate edits.
        assert(previous.open(nullptr,config) && config.style.axes == Style::casual && config.style.straps == Straps::ws05);
        assert(previous.saveStyle(Style{}));
        assert(previous.open(nullptr,config) && config.style == Style{});
        std::ofstream(ini) << "[Daypack]\nFitVersion=3\nModel=3\nStraps=0\nAnimations=2\nBone=0\nForward=-12\nYaw=-1\n";
        assert(previous.open(nullptr,config) && config.style.axes == Style::onRoot && !config.style.bone);
        assert(config.style.animation == Animation::full && config.style.straps == Straps::builtIn);
    }
    std::ofstream(ini) << "[Daypack]\nModel=2\nUp=9\nBone=4212\nProfile=1\nOpenKey=121\nPadButtons=33\n"
                          "[Untouched]\nFavorite=716\n";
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
    assert(h->blocked && world.shows("DAYPACK") && !world.clip && !world.propClip); // Backpack B
    const unsigned reads = h->gameBaseReads;
    step(VK_RETURN);
    assert(h->gameBaseReads == reads + 1); // real return path accepted the signed ID
    assert(!world.spendCalls && world.shows("unavailable")); // actual ASI, no game base
    step(VK_ESCAPE);
    assert(!h->blocked && world.attached && !world.plays);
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
    assert(!h->blocked && !world.attached && world.removed == 1 && !world.clip && world.streams == world.releases);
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
    assert(!std::strcmp(data.version, "0.1.9"));
    KeroseneApiV1 api{};
    api.size = sizeof api;
    api.abi_major = 1;
    api.abi_minor = 2;
    assert(start(&api) == KEROSENE_UNSUPPORTED_ABI);
    api.abi_minor = 3;
    api.get_state = [](void*) { return flags; };
    using namespace fitSim;
    bind(api);
    api.register_tick = [](void*, KeroTickFn fn, void*) -> int32_t { tick = fn; return KEROSENE_OK; };
    api.subscribe = [](void*, uint32_t, KeroEventFn fn, void*) -> int32_t { off = fn; return 1; };
    assert(start(&api) == KEROSENE_OK && off && tick && linked && actions.size() == 6 && rows.size() == 10);
    assert(rows.at("Animations").value == 4);
    assert(rows.at("Model").value == 1 && rows.at("Up").value == 9 && rows.at("Attachment").value == 4);
    assert(world.model == 0xDD8AE069395A9438ull);
    flags = KEROSENE_STATE_MENU_OPEN;
    change("Up", 15);
    step();
    assert(!world.live && !h->blocked); // neither bag may be displaced by a preview
    world.bags = 0;
    Sleep(275);
    step();
    Sleep(1550);
    step();
    assert(world.attached && world.requestedBone == 4212 && !h->blocked);
    const int count = world.spawned;
    const int attached = world.attaches;
    change("Right", -8);
    change("Forward", -13);
    change("Up", 4);
    change("Pitch", -35);
    change("Roll", 17);
    change("Yaw", 90);
    change("Attachment", 1);
    assert(world.attaches == attached); // callbacks never call game natives
    step();
    assert(world.attaches == attached + 1 && world.spawned == count && world.requestedBone == 0x384D);
    assert(world.attachedBone == 17 && preview() == "On bone *");
    assert(std::abs(world.offset.x - .04f) < .001f && std::abs(world.offset.y + .13f) < .001f &&
           std::abs(world.offset.z - .08f) < .001f);
    assert(degreesNear(world.rotation.x,-35) && degreesNear(world.rotation.y,107) && degreesNear(world.rotation.z,90));
    world.boneIndex = -1;
    change("Attachment", 2);
    step();
    assert(!world.attachedBone && preview() == "Root fallback *" && std::abs(world.offset.z - .40f) < .001f);
    world.boneIndex = 17;
    change("Attachment", 0);
    step();
    assert(!world.attachedBone && preview() == "On root *");
    change("Model", 0);
    change("Model", 2);
    step();
    assert(world.spawned == count);
    Sleep(350);
    step();
    assert(world.spawned == count + 1 && world.model == 0x57147A01FDD70491ull && world.attached);
    assert(GetPrivateProfileIntW(L"Daypack", L"Model", 0, ini.c_str()) == 2); // preview only
    assert(rows.at("Right").value == 0 && rows.at("Yaw").value == 0 && degreesNear(world.rotation.z,-176));
    assert(rows.at("Attachment").value == 3 && rows.at("Straps").value == 3);
    assert(world.requestedBone == 0x384E && world.attachedBone == 17);
    const unsigned beforeStraps = h->gameBaseReads;
    change("Straps", 1);
    assert(beforeStraps == h->gameBaseReads);
    step();
    assert(preview() == "Bag straps only *" && !world.fitted && h->gameBaseReads == beforeStraps + 1);
    change("Straps", 0);
    change("Attachment", 0);
    assert(rows.at("Yaw").value == -1 && rows.at("Forward").value == -12);
    change("Right", -8);
    change("Yaw", 12);
    step();
    change("Animations", 1);
    actions.at("Save fit")(nullptr);
    assert(notice == "Fit saved to Daypack.ini" && preview() == "On root");
    Config readBack{};
    Store fresh;
    assert(fresh.open(nullptr, readBack) && readBack.style.model == 3 && !readBack.style.bone);
    assert(readBack.style.animation == Animation::bag);
    const std::array<int, 6> expected{-8, -12, 0, 0, 0, 12};
    assert(readBack.style.axes == expected && readBack.key == VK_F10 && readBack.pad == 33);
    assert(GetPrivateProfileIntW(L"Untouched", L"Favorite", 0, ini.c_str()) == 716);
    actions.at("Reset fit")(nullptr);
    assert(rows.at("Animations").value == 1);
    change("Animations", 0);
    step();
    assert(rows.at("Model").value == 2 && rows.at("Attachment").value == 3 && rows.at("Forward").value == -13);
    assert(rows.at("Yaw").value == 0 && world.attachedBone == 17 && preview() == "On bone *");
    actions.at("Dealer's Choice fit")(nullptr);
    step();
    assert(rows.at("Straps").value == 3 && world.requestedBone == 0x384E && degreesNear(world.rotation.y,-90));
    assert(SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_READONLY));
    actions.at("Save fit")(nullptr);
    assert(notice.find("Cannot save") != std::string::npos);
    assert(SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_NORMAL));
    actions.at("Revert")(nullptr);
    step();
    assert(rows.at("Right").value == -8 && rows.at("Attachment").value == 0 && preview() == "On root");
    assert(rows.at("Animations").value == 1);
    assert(saved().used() == 2 && world.trunks == 1 && !world.spendCalls && !world.gives);
    std::cout << "OK  Live fit, model debounce, root fallback, save, reset, failed write and revert\n";
    world.interrupted = true;
    change("Model", 0);
    Sleep(350);
    step();
    assert(!world.live && !world.attached && world.bags == 1 && !h->blocked);
    world.interrupted = false;
    world.bags = 2;
    step();
    actions.at("Revert")(nullptr);
    step();
    assert(!world.live && !world.attached && !h->blocked);
    world.bags = 0;
    step(VK_F10);
    actions.at("Open Daypack")(nullptr);
    step();
    assert(!h->blocked);
    flags = 0;
    step();
    Sleep(1550);
    step();
    assert(h->blocked && world.shows("Duke 1922") && !world.clip && !world.propClip && world.frozen);
    world.gameMs += 4600;
    step();
    assert(!world.clip && !world.propClip && world.frozen && world.offset.x < -.19f);
    step(VK_ESCAPE);
    assert(!world.clip && !world.propClip && world.frozen && !h->blocked);
    world.gameMs += 3300;
    step();
    assert(!world.clip && !world.propClip && world.attached && world.offset.y < 0.f);
    flags = KEROSENE_STATE_MENU_OPEN;
    change("Animations", 2);
    step();
    flags = 0;
    step(VK_F10);
    assert(h->blocked && world.clip == 0x7AA5B7F4 && !world.propClip && world.frozen);
    world.gameMs += 4600;
    step();
    assert(world.clip == 0x6FAD1258 && !world.propClip && world.frozen && world.offset.x < -.19f);
    off(nullptr, nullptr);
    step();
    assert(!world.attached && !h->blocked && !world.clip && !world.propClip && world.streams == world.releases);
    stop();
    step(VK_F10);
    assert(!h->blocked);
    h->unload();
    DeleteFiber(script);
    assert(ConvertFiberToThread());
    assert(FreeLibrary(asi));
    assert(!h->script && !h->keyboard);
    // Load in the other order. Kerosene can register before the first script tick.
    asi = LoadLibraryW(path.c_str());
    assert(asi);
    bind(api);
    assert(loadExport<KeroseneAddonInitFn>(asi, "kerosene_addon_init")(&api) == KEROSENE_OK);
    assert(rows.at("Model").value == 2 && rows.at("Right").value == -8 && rows.at("Attachment").value == 0);
    assert(rows.at("Animations").value == 1);
    loadExport<KeroseneAddonShutdownFn>(asi, "kerosene_addon_shutdown")();
    assert(FreeLibrary(asi));
    assert(fs::remove(ini));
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
    shoulderFit();
    outfitStraps();
    changeOutfit();
    animations();
    missionFit();
    attachmentUnits();
    attachmentReadback();
    bagSafety();
    transitions();
    interrupted();
    badFiles();
    loader();
    std::cout << "All offline checks passed.\n";
}
