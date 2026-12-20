#include "game.hpp"
#include "nativecaller.h"
#include "shoulders.hpp"

namespace dp {

namespace {
constexpr uint64_t exists = 0xD1F0E9882BD42914, modelOf = 0x6DEF2C9A2589560C,
    coords = 0x6C660BB25792A0F9, boneIndex = 0x41A551CEC0BD72F7,
    visible = 0x37B27ED0E86B4B03, collision = 0xF6BAC47309907DF6,
    attach = 0x54F86920946442C7, attachedTo = 0x6B68FAC1EAB5C3AD,
    freeze = 0x294E68AB82610485, worldPoint = 0x4F1ED7B7E7660CD7,
    localPoint = 0xD3651963B68394E5, rotationOf = 0x3CD34B701F635079,
    setPos = 0x53E25C7ADC65CCAE, setAngles = 0x0121BBE16337CEB2, headingOf = 0x91D0AAF83DCF226A,
    detach = 0x4071352C9B321629, erase = 0x42E65B68B32C7387,
    joint = 0xBF1794B1E83F8039;
constexpr int handTag = 0x934D; // PH_L_Hand, the prop socket, distinct from SKEL_L_Hand.

bool closeEnough(Vector3 a, Vector3 b, float radius) {
    const auto delta = rig::sub(a,b);
    return rig::dot(delta,delta) < radius*radius;
}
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
        if (moving) vh::invoke<void>(freeze,object,FALSE);
        if (vh::invoke<bool>(attachedTo, object, target)) vh::invoke<void>(detach, object, FALSE, FALSE);
        vh::invoke<void>(erase, &object);
    }
    object = {};
    target = {};
    model = 0;
    activeBone = 0;
    moving = false;
}

bool Wearable::animating(const Player& player) const {
    return moving && target == player.ped && ownsObject() && !vh::invoke<bool>(attachedTo, object, target);
}

bool Wearable::hasGripSocket() const {
    if (!nativeExists(joint) || !nativeExists(worldPoint)) return false;
    const int index = vh::invoke<int>(boneIndex,target,handTag);
    return index > 0 && index < 65535;
}

bool Wearable::gripReady(float& closest) const {
    // Sample only during the reach. Never snap to an idle hand, a
    // collapsed bone frame or a socket facing away from the pack.
    const auto socket = [&](Vector3 v) { return vh::invoke<Vector3>(joint,target,handTag,v); };
    const auto pack = [&](Vector3 v) { return vh::invoke<Vector3>(worldPoint,object,v); };
    const auto hand = socket({}), pivot = pack({});
    const auto delta = rig::sub(hand,pivot);
    const float d2 = rig::dot(delta,delta);
    if (d2 < closest*closest) closest = std::sqrt(d2);
    if (!(d2 < .12f*.12f)) return false;
    for (auto axis : {Vector3{0,.25f,0},Vector3{0,0,.25f}}) {
        const auto h = rig::scale(rig::sub(socket(axis),hand),4.f);
        const auto b = rig::scale(rig::sub(pack(axis),pivot),4.f);
        if (!(std::abs(rig::dot(h,h)-1.f)<.1f && std::abs(rig::dot(b,b)-1.f)<.1f &&
              rig::dot(h,b)>.82f)) return false;
    }
    return true;
}

bool Wearable::grip() {
    const int index = vh::invoke<int>(boneIndex,target,handTag);
    if (index <= 0 || index >= 65535) return false;
    vh::invoke<void>(detach,object,FALSE,FALSE);
    if (vh::invoke<bool>(attachedTo,object,target)) return false;
    vh::invoke<void>(attach,object,target,index,Vector3{},Vector3{},FALSE,FALSE,FALSE,FALSE,2);
    return vh::invoke<bool>(attachedTo,object,target);
}

bool Wearable::nearBack(const Player& player, const Style& style) const {
    auto fit = rig::root(player,style);
    Vector3 back{};
    if (activeBone > 0) {
        if (activeBone == Style::topSpine || activeBone == 0x384D || activeBone == 0x384C)
            fit = rig::spine(style);
        else fit.position.z = style.axes[2]/100.f;
        back = vh::invoke<Vector3>(joint,target,activeBone,fit.position);
    } else back = vh::invoke<Vector3>(worldPoint,target,fit.position);
    return closeEnough(back,vh::invoke<Vector3>(worldPoint,object,Vector3{}),.10f);
}

bool Wearable::alignForPlayback(const Player& player, const Style& style, Mount& worn) {
    if (!attached(player)) return false;
    for (auto id : {freeze, worldPoint, setPos, setAngles, headingOf})
        if (!nativeExists(id)) return false;
    heading = vh::invoke<float>(headingOf,target);
    if (!std::isfinite(heading)) return false;
    heading = std::remainder(heading,360.f);
    worn = rig::root(player,style);
    if (activeBone > 0) {
        // A manual socket can sit far from Root. Start where the bag is
        // now without changing the saved fit or sampling the character rig.
        if (!nativeExists(localPoint) || !nativeExists(rotationOf)) return false;
        const auto origin = vh::invoke<Vector3>(coords,object,TRUE);
        const auto p = vh::invoke<Vector3>(localPoint,target,origin);
        auto angles = vh::invoke<Vector3>(rotationOf,object,2);
        if (!(std::abs(p.x) < 1.5f && std::abs(p.y) < 1.5f && p.z > .05f && p.z < 1.5f) ||
            !std::isfinite(angles.x) || !std::isfinite(angles.y) || !std::isfinite(angles.z)) return false;
        angles.z -= heading;
        worn = {p,angles};
    }
    // Choose the closest equivalent orientation to the underarm pose.
    // This also handles saved manual turns such as pitch +360 or roll +270.
    worn.angles.x = std::remainder(worn.angles.x,360.f);
    worn.angles.y = -98.f + std::remainder(worn.angles.y+98.f,360.f);
    worn.angles.z = 83.f + std::remainder(worn.angles.z-83.f,360.f);
    vh::invoke<void>(detach,object,FALSE,FALSE);
    if (vh::invoke<bool>(attachedTo,object,target)) return false;
    moving = true;
    lastWorld = {};
    vh::invoke<void>(freeze,object,TRUE);
    return move(worn);
}

bool Wearable::move(const Mount& pose) {
    // One writer for the pivot. Reattaching every frame restarts attachment
    // interpolation and can turn a small yaw change into a full revolution.
    if (!moving) return false;
    const auto world = vh::invoke<Vector3>(worldPoint,target,pose.position);
    const auto yaw = vh::invoke<float>(headingOf,target);
    if (!std::isfinite(world.x) || !std::isfinite(world.y) || !std::isfinite(world.z) || !std::isfinite(yaw) ||
        (!world.x && !world.y && !world.z))
        return false;
    heading += std::remainder(yaw-heading,360.f);
    auto angles = pose.angles;
    angles.z += heading;
    // Follow small player turns even during grip. Skip redundant writes
    // when the world pose is unchanged.
    const auto& p = lastWorld.position;
    const auto& a = lastWorld.angles;
    if (p.x == world.x && p.y == world.y && p.z == world.z &&
        a.x == angles.x && a.y == angles.y && a.z == angles.z) return true;
    vh::invoke<void>(setPos,object,world,TRUE,TRUE,FALSE,-1.f);
    vh::invoke<void>(setAngles,object,angles,2,FALSE);
    lastWorld = {world,angles};
    return true;
}

bool Wearable::restore(const Player& player, const Style& style) {
    if (target != player.ped || !ownsObject()) return false;
    if (moving) {
        moving = false;
        vh::invoke<void>(freeze,object,FALSE);
    }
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
    logLine(activeBone > 0 ? "[Daypack] Backpack attached to bone" :
            style.rucksack() ? "[Daypack] Rucksack attached to stable root" : "[Daypack] Backpack attached to root");
    return true;
}

bool Wearable::attachTo(const Player& player, const Style& style) {
    const auto place = [&](int index, const Mount& fit) {
        vh::invoke<void>(attach, object, target, index, fit.position, fit.angles, FALSE, FALSE, FALSE, FALSE, 2);
        return attached(player);
    };
    if (style.bone) {
        const int index = vh::invoke<int>(boneIndex,target,style.bone);
        if (index > 0 && index < 65535) {
            auto fit = rig::root(player,style);
            fit.position.z = style.axes[2]/100.f;
            if (style.bone == Style::topSpine || style.bone == 0x384D || style.bone == 0x384C)
                fit = rig::spine(style);
            if (place(index,fit)) {
                activeBone = style.bone;
                return true;
            }
        }
    }
    if (!ownsObject() || !place(0,rig::root(player,style))) {
        logLine("[Daypack] Backpack attachment failed");
        remove();
        return false;
    }
    activeBone = style.bone ? -1 : 0;
    return true;
}

} // namespace dp
