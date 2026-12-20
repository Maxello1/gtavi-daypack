#include "game.hpp"
#include "nativecaller.h"
#include "shoulders.hpp"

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
    if (measured) return activeBone > 0 ? "Shoulders" : "Shoulders (root)";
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
    measured = false;
}

bool Wearable::alignForPlayback(const Player& player, const Style& style, Mount& worn) {
    if (!attached(player)) return false;
    // Sample again now that the player is standing still. The object clip
    // bends the pack but the attachment still owns the position of its pivot.
    const rig::Shoulders fit(player, style.bone != 0);
    worn = fit.worn(style);
    worn.angles.z = 180.f + std::remainder(worn.angles.z-180.f, 360.f);
    return move(worn);
}

bool Wearable::move(const Mount& pose) {
    // The caller checks both the exact object and its parent in this tick.
    vh::invoke<void>(detach, object, FALSE, FALSE);
    vh::invoke<void>(attach, object, target, 0, pose.position, pose.angles, FALSE, FALSE, FALSE, FALSE, 2);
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
    if (measured)
        logLine(activeBone > 0 ? "[Daypack] Shoulder fit attached to spine" :
                                 "[Daypack] Shoulder fit attached to root. Socket unavailable");
    else if (activeBone < 0 && style.rucksack())
        logLine("[Daypack] Shoulder fit unavailable. Using character height");
    else
        logLine(activeBone > 0 ? "[Daypack] Backpack attached to bone" : "[Daypack] Backpack attached to root");
    return true;
}

bool Wearable::attachTo(const Player& player, const Style& style) {
    measured = false;
    if (style.rucksack() && (style.bone == Style::automatic || style.bone == rig::spine3 ||
                             style.bone == rig::spine2 || !style.bone)) {
        const rig::Shoulders fit(player, style.bone != 0);
        const auto worn = fit.worn(style);
        measured = fit.measured;
        if (fit.measured) {
            const int tag = style.bone == Style::automatic ? rig::spine4 : style.bone;
            const int index = vh::invoke<int>(boneIndex, target, tag);
            auto local = worn;
            if (index > 0 && index < 65535 && fit.onBone(target, tag, local)) {
                vh::invoke<void>(attach, object, target, index, local.position, local.angles, FALSE, FALSE, FALSE, FALSE, 2);
                if (attached(player)) {
                    activeBone = tag;
                    return true;
                }
            }
        }
        if (!ownsObject()) { remove(); return false; }
        vh::invoke<void>(attach, object, target, 0, worn.position, worn.angles, FALSE, FALSE, FALSE, FALSE, 2);
        if (!attached(player)) { remove(); return false; }
        activeBone = style.bone ? -1 : 0;
        return true;
    }
    const auto& a = style.axes;
    auto place = [&](int index) {
        Vector3 offset{a[0] / 100.f, a[1] / 100.f, a[2] / 100.f + (index ? 0.f : .36f)};
        Vector3 rotation{static_cast<float>(a[3]), static_cast<float>(a[4]), static_cast<float>(a[5])};
        if (style.rucksack()) rotation.z += 180.f; // Custom INI socket
        // The spine's long axis is local X. Compensate for the quarter turn
        // visible on Backpack B and keep Right/Up meaningful in the editor.
        if (index && (style.bone == 0x384D || style.bone == 0x384C)) {
            offset = {offset.z, offset.y, -offset.x};
            rotation.y += 90.f;
        }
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
