#include "motion.hpp"
#include "nativecaller.h"
#include <algorithm>
#include <cmath>

namespace dp {
namespace {
constexpr uint64_t request = 0xCDE06B4B579D5D52, loaded = 0xFF64BF35D8009017, unload = 0xAC5CC2B9B89CEBAF,
    play = 0xB818030E885E113A, stop = 0x2BF15FF56800C95E, playing = 0x593B6EB7211B62A3,
    exists = 0xD1F0E9882BD42914, timer = 0x582C0998B0981713,
    shooting = 0x32F80E5ECB9E97D7, melee = 0xE152AEA6B1DF64D3, climbing = 0xB74019DCAC1734B0,
    scenario = 0x7F07AEBCA854B5CF, switching = 0xAD6886E212DF34E0,
    playerIndex = 0x26A8372BB81C7A4F, aiming = 0xB41E31626C906982;
// gameplay@interaction_prop@carry@med_rucksack@default@back and ...@underarm@lh
constexpr uint32_t back = 0xBC9CC230, underarm = 0xB0436A4C;
struct Pair {
    uint32_t dict, person, bag, ms;
    bool loop;
};
// Game build 1.0.2.1. The object takes the matching *_rucksack track.
// Each pair has identical durations. The five-second hold loops on both targets.
constexpr Pair pairs[] = {
    {},
    {back,     0x7AA5B7F4, 0x4EEAE319, 4600, false}, // trans_to_underarm_lh
    {underarm, 0x6FAD1258, 0x974C7435, 5000, true},  // grip
    {underarm, 0x1587F52D, 0x81DFFF98, 3300, false}  // trans_to_back_2h
};

// Script settings layout used by ViceMenu 0.20.0 (menu/pages/animations.cpp).
// Keep the eight-byte script header. Even the idle loop has a finite lifetime.
struct alignas(16) PlaySettings {
    uint64_t header{};
    uint32_t dict{}, clip{}, reserved{};
    float speed{1.f}, weight{1.f};
    uint32_t padding{};
    float blendIn{.125f}, blendOut{.125f};
    int32_t duration{};
    uint32_t unused[3]{};
    uint64_t loop{}, flags{1}, mask{0x8000};
    float end{-1.f};
    uint8_t tail[172]{};
};
static_assert(sizeof(PlaySettings) == 256 && offsetof(PlaySettings, dict) == 8 &&
              offsetof(PlaySettings, duration) == 40 && offsetof(PlaySettings, loop) == 56 &&
              offsetof(PlaySettings, end) == 80);

bool busy(const Player& player) {
    const auto ped = player.ped;
    return !standing(player) ||
        (nativeExists(switching) && vh::invoke<bool>(switching)) ||
        (nativeExists(shooting) && vh::invoke<bool>(shooting, ped)) ||
        (nativeExists(melee) && vh::invoke<bool>(melee, ped)) ||
        (nativeExists(climbing) && vh::invoke<bool>(climbing, ped)) ||
        (nativeExists(scenario) && vh::invoke<bool>(scenario, ped, TRUE)) ||
        (nativeExists(playerIndex) && nativeExists(aiming) && vh::invoke<bool>(aiming, vh::invoke<int>(playerIndex)));
}

bool isPlaying(Entity entity, uint32_t dict, uint32_t name) {
    return vh::invoke<bool>(playing, entity, dict, name, 3);
}

float ease(float t, float start, float end) {
    const float x = std::clamp((t-start)/(end-start), 0.f, 1.f);
    return x*x*(3.f-2.f*x);
}

float mix(float a, float b, float weight) { return a + (b-a)*weight; }

bool closeEnough(Vector3 a, Vector3 b, float epsilon) {
    return std::abs(a.x-b.x) < epsilon && std::abs(a.y-b.y) < epsilon && std::abs(a.z-b.z) < epsilon;
}
} // namespace

void Motion::stopPair(const Wearable& bag) {
    if (stage == Stage::loading) return;
    const auto& c = pairs[static_cast<int>(stage)];
    if (full && vh::invoke<bool>(exists, actor))
        vh::invoke<void>(stop, actor, c.dict, c.person, 1.f);
    if (prop == bag.verifiedObject())
        vh::invoke<void>(stop, prop, c.dict, c.bag, 1.f);
    stage = Stage::loading;
}

void Motion::cancel(const Wearable& bag) {
    if (!active()) return;
    stopPair(bag);
    vh::invoke<void>(unload, back);
    vh::invoke<void>(unload, underarm);
    *this = {};
}

void Motion::finish(const Player& player, Wearable& bag, const Style& style) {
    const bool restore = aligned && actor == player.ped && prop == bag.verifiedObject();
    cancel(bag);
    if (restore && !bag.restore(player, style)) bag.remove();
}

void Motion::begin(const Player& player, Wearable& bag, const Style& style, uint64_t now) {
    if (active() || style.animation == Animation::off || !style.rucksack() ||
        !bag.matches(style) || !bag.attached(player) || busy(player)) return;
    for (auto id : {request, loaded, unload, play, stop, playing}) {
        if (!nativeExists(id)) {
            logLine("[Daypack] Rucksack playback unavailable. Keeping fitted pack");
            return;
        }
    }
    actor = player.ped;
    prop = bag.verifiedObject();
    full = style.animation == Animation::full;
    since = now;
    vh::invoke<void>(request, back);
    vh::invoke<void>(request, underarm);
}

bool Motion::startPair(Stage next, uint64_t now, uint32_t gameTime) {
    const auto& c = pairs[static_cast<int>(next)];
    if (!vh::invoke<bool>(loaded, c.dict) || isPlaying(prop, c.dict, c.bag) ||
        (full && isPlaying(actor, c.dict, c.person))) return false;
    PlaySettings settings{};
    settings.dict = c.dict;
    settings.duration = static_cast<int>(c.loop ? c.ms * 12 : c.ms);
    settings.loop = c.loop ? 1 : 0;
    // No yield between the two native submissions. Don't clear other tasks.
    settings.clip = c.bag;
    vh::invoke<void>(play, prop, &settings);
    if (full) {
        auto person = settings;
        person.clip = c.person;
        vh::invoke<void>(play, actor, &person);
    }
    stage = next;
    clipStart = gameTime;
    checkAt = now + 280;
    confirmed = false;
    return true;
}

bool Motion::position(Wearable& bag, uint32_t elapsed) {
    // An attached prop does not inherit the carry clip's mover. Its pivot
    // is at the top of the pack. Turn the long side forward under the arm,
    // keeping the pivot behind the elbow and clear of the player's back.
    const float t = elapsed * .001f;
    const auto& p = worn.position;
    const auto& a = worn.angles;
    const float size = std::clamp(p.z/.465f, .90f, 1.08f);
    const Mount tuck{{-.222f*size, -.14f, .155f*size}, {0.f, -98.f, 83.f}};
    const auto& q = tuck.position;
    const auto& b = tuck.angles;
    Mount next = tuck;
    if (stage == Stage::opening && t < 2.f) {
        // Most of the 4.6 s clip is already under the arm. Clear the
        // shoulder before rolling the bag, then settle into the grip.
        const float reach = ease(t,.2f,.8f) * (1.f-ease(t,1.f,1.45f));
        const float swing = ease(t,.50f,1.07f) * (1.f-ease(t,1.12f,1.56f));
        const float down = ease(t,.88f,1.37f);
        const float turn = ease(t,.62f,1.24f);
        const float dip = down * (1.f-ease(t,1.38f,1.92f));
        next.position = {mix(p.x,q.x,ease(t,.32f,1.08f))-.058f*swing,
                         mix(p.y,q.y,down)-.055f*reach-.068f*swing,
                         mix(p.z,q.z,down)-.060f*reach-.052f*dip};
        next.angles = {mix(a.x,b.x,down)-20.f*reach, mix(a.y,b.y,ease(t,.73f,1.22f)),
                       mix(a.z,b.z,turn)-10.f*reach};
    } else if (stage == Stage::returning) {
        const float lift = ease(t,.31f,.90f);
        const float swing = ease(t,.09f,.52f) * (1.f-ease(t,.52f,.89f));
        const float over = ease(t,.64f,.94f) * (1.f-ease(t,1.04f,1.46f));
        next.position = {mix(q.x,p.x,ease(t,.21f,.66f))-.042f*over,
                         mix(q.y,p.y,lift)-.10f*swing,
                         mix(q.z,p.z,lift)+.09f*over};
        next.angles = {mix(b.x,a.x,lift)-14.f*swing+6.f*over,
                       mix(b.y,a.y,ease(t,.16f,.86f)),
                       mix(b.z,a.z,ease(t,.27f,.71f))-16.f*over};
    }
    // No repeated native mounts during the looping hold, paused frames or
    // the still portion of either clip.
    if (closeEnough(current.position,next.position,.001f) && closeEnough(current.angles,next.angles,.25f)) return true;
    current = next;
    return bag.move(next);
}

void Motion::tick(const Player& player, Wearable& bag, const Style& style, uint64_t now, bool open) {
    if (!active()) return;
    if (actor != player.ped || prop != bag.verifiedObject() || !bag.attached(player) || busy(player)) {
        finish(player, bag, style);
        return;
    }
    // Count clip time in the game clock so pausing or slow motion doesn't
    // cut a clip short. Streaming timeouts use elapsed real time.
    const uint32_t clock = nativeExists(timer) ? vh::invoke<uint32_t>(timer) : static_cast<uint32_t>(now);
    if (stage == Stage::loading) {
        if (!open) { cancel(bag); return; }
        if (!vh::invoke<bool>(loaded, back) || !vh::invoke<bool>(loaded, underarm)) {
            if (now - since >= 1500) {
                logLine("[Daypack] Rucksack streaming timed out. Keeping fitted pack");
                cancel(bag);
            }
            return;
        }
        aligned = true;
        if (!bag.alignForPlayback(player, style, worn) || !startPair(Stage::opening, now, clock))
            finish(player, bag, style);
        else current = worn;
        return;
    }

    const auto& c = pairs[static_cast<int>(stage)];
    const uint32_t elapsed = clock - clipStart;
    const uint32_t end = c.loop ? c.ms * 11 : c.ms;
    if (!position(bag, elapsed)) {
        finish(player, bag, style);
        return;
    }
    if (now >= checkAt && elapsed < end - 180) {
        checkAt = now + 250;
        const bool propPlaying = isPlaying(prop, c.dict, c.bag);
        const bool actorPlaying = !full || isPlaying(actor, c.dict, c.person);
        if (!propPlaying || !actorPlaying) {
            if (!confirmed && elapsed < 800) return;
            logLine(!propPlaying ? "[Daypack] Rucksack object clip missing. Restoring fit" :
                                   "[Daypack] Character carry clip missing. Restoring fit");
            finish(player, bag, style);
            return;
        }
        if (!confirmed && stage == Stage::opening)
            logLine(full ? "[Daypack] Rucksack opening confirmed on character and bag" :
                           "[Daypack] Rucksack opening confirmed on bag");
        confirmed = true;
    }

    // Closing gives control back straight away. Finish the current transition
    // while stationary, then go to the requested pose, including on rapid reopen.
    if (elapsed < end && !(stage == Stage::holding && !open)) return;
    if (stage == Stage::returning && !open) {
        finish(player, bag, style);
        return;
    }
    const auto next = stage == Stage::returning ? Stage::opening :
                      open ? Stage::holding : Stage::returning;
    stopPair(bag);
    if (!startPair(next, now, clock)) finish(player, bag, style);
}

} // namespace dp
