#include "game.hpp"
#include "nativecaller.h"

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

void Wearable::remove() {
    if (ownsObject()) {
        vh::invoke<void>(visible, object, FALSE);
        if (vh::invoke<bool>(attachedTo, object, target)) vh::invoke<void>(detach, object, FALSE, FALSE);
        vh::invoke<void>(erase, &object);
    }
    object = {};
    target = {};
    model = 0;
}

bool Wearable::create(const Player& player, const Style& style) {
    remove();
    for (auto id : {exists, modelOf, coords, boneIndex, visible, collision, attach, attachedTo, detach, erase})
        if (!nativeExists(id)) { logLine("[Daypack] Missing backpack object native"); return false; }
    Vector3 pos = vh::invoke<Vector3>(coords, player.ped, TRUE);
    pos.z -= 1.5f;
    Object fresh{};
    if (!spawnObject(style.model, pos, &fresh)) {
        logLine("[Daypack] Backpack model failed to spawn");
        return false;
    }
    object = fresh;
    target = player.ped;
    model = style.model;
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
    int bone = style.bone ? vh::invoke<int>(boneIndex, target, style.bone) : 0;
    Vector3 offset = style.offset;
    if (bone <= 0) { bone = 0; offset.z += 0.36f; }
    vh::invoke<void>(attach, object, target, bone, offset, style.rotation, FALSE, FALSE, FALSE, FALSE, 2);
    if (!attached(player)) {
        logLine("[Daypack] Backpack attachment failed");
        remove();
        return false;
    }
    vh::invoke<void>(visible, object, TRUE);
    logLine(bone ? "[Daypack] Backpack attached to bone" : "[Daypack] Backpack attached to root");
    return true;
}

} // namespace dp
