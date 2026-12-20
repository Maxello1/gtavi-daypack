#include "game.hpp"
#include "nativecaller.h"
#include "shoulders.hpp"
#include <cstdio>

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

// Compare the visible prop axes against the measured spine-local pose.
// Subtract each origin before comparing directions so movement between
// the physics and skeleton updates cannot turn into an angle correction.
struct Placement {
    float gap{}, forward{}, up{}, outward{}, upright{};
    // The target is a rigid attachment. A 4 degree error in the stock
    // pose can hide an axis mix-up that becomes large with custom trims.
    bool good() const {
        return gap < .075f && forward > .999f && up > .999f && outward > .35f && upright > .55f;
    }
};

Placement placement(Ped ped, Object pack, const Style& style) {
    using namespace rig;
    const auto fit = spine(style);
    const auto bone = [&](Vector3 v) { return vh::invoke<Vector3>(joint,ped,Style::topSpine,v); };
    const auto prop = [&](Vector3 v) { return vh::invoke<Vector3>(worldPoint,pack,v); };
    const auto expected = bone(fit.position), actual = prop({});
    const auto d = sub(actual,expected);
    const auto frame = rotation(fit.angles);
    const auto body = [&](Vector3 v) { return vh::invoke<Vector3>(worldPoint,ped,v); };
    const auto origin = body({});
    Placement result{};
    result.gap = std::sqrt(dot(d,d));
    const bool stock = !style.axes[3] && !style.axes[4] && !style.axes[5];
    const auto agreement = [&](Vector3 axis, float sign, float& bodyDot) {
        const auto p = scale(axis,.25f);
        const auto x = scale(sub(bone(add(fit.position,frame.world(p))),expected),4.f);
        const auto y = scale(sub(prop(p),actual),4.f);
        // Check the pack against the character too. The untrimmed pack
        // extends down the back and its front pocket faces behind the ped.
        bodyDot = stock ? sign*dot(scale(sub(body(p),origin),4.f),y) : 1.f;
        const float xx = dot(x,x), yy = dot(y,y);
        if (!(xx>.64f && xx<1.44f && yy>.64f && yy<1.44f)) return -2.f;
        return dot(x,y)/std::sqrt(xx*yy);
    };
    result.forward = agreement({0,1,0},-1.f,result.outward);
    result.up = agreement({0,0,1},1.f,result.upright);
    return result;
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
    order = MountOrder::zxy;
    checking = useRoot = false;
    probes = 0;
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
    if (matches(style) && attached(player)) {
        checking = useRoot = false;
        probes = 0;
        if (style.rucksack() && style.bone == Style::topSpine)
            vh::invoke<void>(visible,object,FALSE);
        if (!restore(player,style)) return false;
        return checkPlacement(player,style,true);
    }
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
    if (!checkPlacement(player,style,true)) return false;
    logLine(activeBone > 0 ? "[Daypack] Backpack attached to bone" :
            style.rucksack() ? "[Daypack] Rucksack attached to stable root" : "[Daypack] Backpack attached to root");
    return true;
}

bool Wearable::confirmFit(const Player& player, const Style& style) {
    if (!checking) return true;
    if (!attached(player) || !matches(style)) { remove(); return false; }
    return checkPlacement(player,style,false);
}

bool Wearable::checkPlacement(const Player& player, const Style& style, bool first) {
    checking = false;
    if (style.rucksack() && activeBone == Style::topSpine) {
        const auto result = placement(target,object,style);
        if (first && !result.good()) {
            // Some hosts defer the attachment transform until the next tick.
            checking = true;
            return true;
        }
        char line[156]{};
        const char* name = order == MountOrder::zxy ? "ZXY" : order == MountOrder::yxz ? "YXZ" : "XYZ";
        std::snprintf(line,sizeof line,"[Daypack] Spine fit %s rad gap=%.1f cm forward=%.3f up=%.3f outward=%.3f upright=%.3f %s",
                      name,result.gap*100.f,result.forward,result.up,result.outward,result.upright,
                      result.good() ? "verified" : "rejected");
        logLine(line);
        if (!result.good()) {
            // At most three encodings per update. The pack stays hidden
            // until an actual measurement passes or Root takes over.
            useRoot = ++probes >= 3;
            if (!useRoot)
                order = order == MountOrder::zxy ? MountOrder::yxz :
                        order == MountOrder::yxz ? MountOrder::xyz : MountOrder::zxy;
            if (!restore(player,style)) return false;
            if (activeBone == Style::topSpine) { checking = true; return true; }
            logLine("[Daypack] Spine orientation unavailable. Restored root fit");
        }
    }
    vh::invoke<void>(visible,object,TRUE);
    return true;
}

bool Wearable::attachTo(const Player& player, const Style& style) {
    const auto place = [&](int index, const Mount& fit) {
        // ATTACH_ENTITY_TO_ENTITY consumes radians. Keep editor trims,
        // mission measurements and detached playback in degrees.
        const auto radians = rig::scale(fit.angles,rig::radians);
        vh::invoke<void>(attach, object, target, index, fit.position, radians, FALSE, FALSE, FALSE, FALSE, 2);
        return attached(player);
    };
    const bool measured = style.rucksack() && style.bone == Style::topSpine;
    if (style.bone && !(measured && (useRoot || !nativeExists(joint) || !nativeExists(worldPoint)))) {
        const int index = vh::invoke<int>(boneIndex,target,style.bone);
        if (index > 0 && index < 65535) {
            auto fit = rig::root(player,style);
            fit.position.z = style.axes[2]/100.f;
            if (style.bone == Style::topSpine || style.bone == 0x384D || style.bone == 0x384C)
                fit = rig::spine(style);
            if (measured) fit.angles = rig::attachmentAngles(fit.angles,order);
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
