#include "game.hpp"
#include "nativecaller.h"
#include <cmath>

namespace dp {

namespace {
constexpr uint64_t exists = 0xD1F0E9882BD42914, modelOf = 0x6DEF2C9A2589560C,
    coords = 0x6C660BB25792A0F9, boneIndex = 0x41A551CEC0BD72F7,
    visible = 0x37B27ED0E86B4B03, collision = 0xF6BAC47309907DF6,
    attach = 0x54F86920946442C7, attachedTo = 0x6B68FAC1EAB5C3AD,
    detach = 0x4071352C9B321629, erase = 0x42E65B68B32C7387;
}

bool Wearable::ownsObject() const {
    // Compare the entire 16-byte reference and the full 64-bit model key.
    return object.valid() && object != target && vh::invoke<bool>(exists, object) &&
           vh::invoke<uint64_t>(modelOf, object) == model;
}

bool Wearable::attached(const Player& player) const {
    return target == player.ped && ownsObject() && vh::invoke<bool>(attachedTo, object, target);
}

const char* Wearable::status() const {
    if (!object.valid()) return "Waiting";
    if (activeBone < 0) return "Root fallback";
    return activeBone ? "On bone" : "On root";
}

void Wearable::remove() {
    if (ownsObject()) {
        vh::invoke<void>(visible, object, FALSE);
        if (vh::invoke<bool>(attachedTo, object, target)) vh::invoke<void>(detach, object, FALSE, FALSE);
        vh::invoke<void>(erase, &object);
    }
    object = {};
    target = {};
    model = 0;
    activeBone = 0;
}

Vector3 Wearable::backPosition(const Style& style) const {
    // Sample the current spine attachment in root space before leaving the back.
    // The axes in Daypack.ini are bone-local and cannot be used directly here.
    if (activeBone > 0) {
        constexpr uint64_t relative = 0xD3651963B68394E5ull;
        if (nativeExists(relative)) {
            const auto pos = vh::invoke<Vector3>(coords, object, TRUE);
            const auto p = vh::invoke<Vector3>(relative, target, pos);
            if (std::abs(p.x) < 1.f && std::abs(p.y) < 1.f && p.z > -.4f && p.z < 1.4f &&
                std::abs(p.y) + std::abs(p.z) > .05f) return p;
        }
        return {0.f, -.18f, .38f};
    }
    return {style.axes[0] * .01f, style.axes[1] * .01f, .36f + style.axes[2] * .01f};
}

bool Wearable::move(const Player& player, Vector3 offset, Vector3 rotation) {
    if (!attached(player)) return false;
    vh::invoke<void>(detach, object, FALSE, FALSE);
    vh::invoke<void>(attach, object, target, 0, offset, rotation, FALSE, FALSE, FALSE, FALSE, 2);
    return vh::invoke<bool>(attachedTo, object, target);
}

bool Wearable::restore(const Player& player, const Style& style) {
    if (target != player.ped || !ownsObject()) return false;
    if (vh::invoke<bool>(attachedTo, object, target)) vh::invoke<void>(detach, object, FALSE, FALSE);
    return attachTo(player, style);
}

bool Wearable::update(const Player& player, Style style) {
    // Keep an immutable fit across spawnObject, which can yield to menu callbacks.
    // A transform change needs no streaming and never creates another object.
    if (matches(style) && attached(player)) return restore(player, style);
    remove();
    for (auto id : {exists, modelOf, coords, boneIndex, visible, collision, attach, attachedTo, detach, erase})
        if (!nativeExists(id)) { logLine("[Daypack] Missing backpack object native"); return false; }
    Vector3 pos = vh::invoke<Vector3>(coords, player.ped, TRUE);
    pos.z -= 1.5f;
    Object fresh{};
    if (!spawnObject(style.modelKey(), pos, &fresh)) {
        logLine("[Daypack] Backpack model failed to spawn");
        return false;
    }
    object = fresh;
    target = player.ped;
    model = style.modelKey();
    if (!ownsObject()) {
        logLine("[Daypack] Cannot verify the spawned backpack model");
        object = {};
        return false;
    }
    vh::invoke<void>(visible, object, FALSE);
    vh::invoke<void>(collision, object, FALSE, FALSE, FALSE);
    // spawnObject yields. A pickup, character switch or cutscene can start while streaming.
    Player now{};
    if (inspect(now) || !(player == now)) { remove(); return false; }
    if (!attachTo(player, style)) return false;
    vh::invoke<void>(visible, object, TRUE);
    logLine(activeBone > 0 ? "[Daypack] Backpack attached to bone" : "[Daypack] Backpack attached to root");
    return true;
}

bool Wearable::attachTo(const Player& player, const Style& style) {
    const auto& a = style.axes;
    const Vector3 rotation{static_cast<float>(a[3]), static_cast<float>(a[4]), static_cast<float>(a[5])};
    auto place = [&](int index) {
        const Vector3 offset{a[0] / 100.f, a[1] / 100.f, a[2] / 100.f + (index ? 0.f : .36f)};
        vh::invoke<void>(attach, object, target, index, offset, rotation, FALSE, FALSE, FALSE, FALSE, 2);
        return attached(player);
    };
    const int bone = style.bone ? vh::invoke<int>(boneIndex, target, style.bone) : 0;
    if (bone > 0 && bone < 65535 && place(bone)) {
        activeBone = style.bone;
        return true;
    }
    if (!ownsObject() || !place(0)) {
        logLine("[Daypack] Backpack attachment failed");
        remove();
        return false;
    }
    activeBone = style.bone ? -1 : 0;
    return true;
}

} // namespace dp
