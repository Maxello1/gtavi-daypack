#include "motion.hpp"
#include "nativecaller.h"
#include <algorithm>
#include <cmath>

namespace dp {
namespace {
constexpr uint64_t request = 0xCDE06B4B579D5D52, loaded = 0xFF64BF35D8009017, unload = 0xAC5CC2B9B89CEBAF,
    play = 0xB818030E885E113A, stop = 0x2BF15FF56800C95E, playing = 0x593B6EB7211B62A3,
    exists = 0xD1F0E9882BD42914, local = 0xD3651963B68394E5, boneCoords = 0xBF1794B1E83F8039,
    shooting = 0x32F80E5ECB9E97D7, melee = 0xE152AEA6B1DF64D3, climbing = 0xB74019DCAC1734B0,
    scenario = 0x7F07AEBCA854B5CF, switching = 0xAD6886E212DF34E0,
    playerIndex = 0x26A8372BB81C7A4F, aiming = 0xB41E31626C906982;
constexpr uint32_t backpack = 0x8D38E0BB, pocket = 0x7D20B440, shoulder = 0xFECD64CF;
constexpr uint32_t dictionaries[] = {backpack, pocket, shoulder};
constexpr float swingMs = 900.f;
constexpr uint64_t reachMs = 660;

struct Clip {
    uint32_t dict, id;
    int duration;
    bool loop;
};
constexpr Clip clips[] = {
    {},
    {backpack, 0x8C3A16BD, 950, false},  // backpack@low / enter_lf
    {backpack, 0x44E21C90, 15000, true}, // backpack@low / base
    {pocket,   0x8CED9946, 700, false},  // stand@unarmed@pocket@rh@low / single_chain
    {shoulder, 0xBD54CE09, 950, false}   // med_rucksack@default@hand@lh / trans_to_shoulder_lh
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

float curve(float a, float b, float c, float d, float t) {
    const float u = 1.f - t;
    return u*u*u*a + 3.f*u*t*(u*b + t*c) + t*t*t*d;
}

float ease(float x) { return x*x*(3.f - 2.f*x); }

// The grip is near the left top corner of the pack. Follow a plausible support
// hand a few centimetres, never an invalid bone or an outstretched arm.
Vector3 handCorrection(Ped ped) {
    if (!nativeExists(boneCoords) || !nativeExists(local)) return {};
    const auto hand = vh::invoke<Vector3>(boneCoords, ped, 0x872E, Vector3{}); // SKEL_L_HAND
    const auto p = vh::invoke<Vector3>(local, ped, hand);
    if (!(p.x > -.55f && p.x < .1f && p.y > .14f && p.y < .8f && p.z > -.32f && p.z < .52f)) return {};
    return {std::clamp(p.x + .21f, -.06f, .06f), std::clamp(p.y - .37f, -.07f, .07f),
            std::clamp(p.z - .20f, -.16f, .10f)};
}
} // namespace

void Motion::stopClip() {
    if (current == Gesture::none) return;
    const auto& c = clips[static_cast<int>(current)];
    if (vh::invoke<bool>(exists, actor))
        vh::invoke<void>(stop, actor, c.dict, c.id, 1.f);
    current = Gesture::none;
    verified = checked = false;
}

void Motion::release() {
    stopClip();
    if (streaming) for (auto dict : dictionaries) vh::invoke<void>(unload, dict);
    streaming = false;
}

void Motion::cancel() {
    release();
    *this = {};
}

void Motion::finish(const Player& player, Wearable& bag, const Style& style) {
    const bool reset = moved && actor == player.ped;
    cancel();
    if (reset && !bag.restore(player, style)) bag.remove();
}

void Motion::begin(const Player& player, Wearable& bag, const Style& style, uint64_t now) {
    // Reopening during the return swing reverses it from the current position.
    if (active() || style.animation == Animation::off || !bag.attached(player) || busy(player)) return;
    actor = player.ped;
    home = bag.backPosition(style);
    started = previous = now;
    wasOpen = true;
    if (style.animation == Animation::bag) return;
    for (auto id : {request, loaded, unload, play, stop, playing}) {
        if (!nativeExists(id)) {
            logLine("[Daypack] Gesture API unavailable. Using bag motion only");
            return;
        }
    }
    for (auto dict : dictionaries) vh::invoke<void>(request, dict);
    streaming = true;
}

void Motion::reach(uint64_t now) {
    if (active() && now >= reachUntil) {
        reachUntil = std::max(now, started + static_cast<uint64_t>(swingMs)) + reachMs;
        nextPose = 0;
    }
}

void Motion::gesture(Gesture wanted, uint64_t now) {
    if (!streaming) return;
    if (current != wanted) stopClip();
    if (wanted == Gesture::none) return;
    const auto& c = clips[static_cast<int>(wanted)];
    if (current == wanted) {
        if (!checked && now - submitted >= 260) {
            checked = true;
            verified = vh::invoke<bool>(playing, actor, c.dict, c.id, 3);
            if (wanted == Gesture::search)
                logLine(verified ? "[Daypack] Backpack search clip playing" :
                                   "[Daypack] Search clip unconfirmed. Bag motion remains available");
        }
        // Never repeatedly restart a clip the game declined or interrupted.
        if (!c.loop || !verified || now - submitted < 14500) return;
        if (!vh::invoke<bool>(playing, actor, c.dict, c.id, 3)) {
            release();
            return;
        }
        stopClip();
    }
    if (!vh::invoke<bool>(loaded, c.dict)) {
        if (now - started >= 1200 && wanted == Gesture::search) {
            logLine("[Daypack] Backpack clip load timed out. Using bag motion only");
            release();
        }
        return;
    }
    // Leave an existing interaction using the very same clip alone.
    if (vh::invoke<bool>(playing, actor, c.dict, c.id, 3)) {
        release();
        return;
    }
    PlaySettings settings{};
    settings.dict = c.dict;
    settings.clip = c.id;
    settings.duration = c.duration;
    settings.loop = c.loop ? 1 : 0;
    vh::invoke<void>(play, actor, &settings);
    current = wanted;
    submitted = now;
}

void Motion::tick(const Player& player, Wearable& bag, const Style& style, uint64_t now, bool open) {
    if (!active() || (open == wasOpen && now < nextPose)) return;
    if (actor != player.ped || busy(player) || !bag.attached(player)) {
        finish(player, bag, style);
        return;
    }
    const auto dt = now - previous;
    previous = now;
    if (wasOpen != open) {
        wasOpen = open;
        nextPose = reachUntil = 0;
    } else {
        const float delta = static_cast<float>(dt) / swingMs;
        progress = std::clamp(progress + (open ? delta : -delta), 0.f, 1.f);
    }
    if (!open && progress <= 0.f) {
        finish(player, bag, style);
        return;
    }
    const bool searching = progress >= 1.f && open;
    if (!open)
        gesture(progress > .35f || current == Gesture::close ? Gesture::close : Gesture::none, now);
    else if (searching)
        gesture(now < reachUntil ? Gesture::reach : Gesture::search, now);
    else
        gesture(progress < .55f || current == Gesture::open ? Gesture::open : Gesture::none, now);

    if (progress <= 0.f) return;
    nextPose = now + (searching ? 33 : 16);
    const float t = ease(progress);
    const float arc = std::sin(t * 3.14159265f);
    const float clock = static_cast<float>((now - started) % 12000) * .001f;
    const float sway = std::sin(clock * 3.14159265f);
    const float dip = reachUntil > now && reachUntil - now <= reachMs ?
        std::sin(3.14159265f * static_cast<float>(reachUntil - now) / static_cast<float>(reachMs)) : 0.f;
    const auto hand = searching && verified && current == Gesture::search ? handCorrection(actor) : Vector3{};
    correction.x += .25f * (hand.x - correction.x);
    correction.y += .25f * (hand.y - correction.y);
    correction.z += .25f * (hand.z - correction.z);
    const float depth = style.model == 3 ? .445f : .40f;
    // Pull the straps away from the back before rounding the left elbow.
    // Keep the same object attached and collisionless throughout the arc.
    const Vector3 pos{
        curve(home.x, -.58f, -.61f, -.06f + .009f*sway + correction.x, t),
        curve(home.y, -.32f, depth, depth + correction.y, t),
        curve(home.z, .51f, -.10f, .025f + .005f*sway - .035f*dip + correction.z, t)};
    const auto turn = [t](int from, float to) {
        return static_cast<float>(from) + t * std::remainder(to - static_cast<float>(from), 360.f);
    };
    const Vector3 angles{turn(style.axes[3], -12.f) + t*5.f*dip - 10.f*arc,
                         turn(style.axes[4], -4.f) + t*1.5f*sway + 18.f*arc,
                         turn(style.axes[5], -166.f) + t*2.f*sway};
    moved = true;
    if (!bag.move(player, pos, angles)) {
        logLine("[Daypack] Lost motion attachment. Restoring backpack fit");
        finish(player, bag, style);
    }
}

} // namespace dp
