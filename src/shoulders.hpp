#pragma once

#include "game.hpp"
#include <algorithm>
#include <cmath>

namespace dp::rig {

// Mission measurements are expressed in Z-X-Y. The attaching native's
// final integer is not documented as a rotation order on this build.
constexpr float radians = 0.01745329252f;
inline Vector3 add(Vector3 a, Vector3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline Vector3 sub(Vector3 a, Vector3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline Vector3 scale(Vector3 v, float s) { return {v.x*s, v.y*s, v.z*s}; }
inline float dot(Vector3 a, Vector3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }

struct Frame {
    Vector3 right, forward, up;
    Vector3 world(Vector3 p) const { return add(add(scale(right,p.x), scale(forward,p.y)), scale(up,p.z)); }
    Vector3 angles() const {
        return {std::asin(std::clamp(forward.z,-1.f,1.f))/radians,
                std::atan2(-right.z,up.z)/radians, std::atan2(-forward.x,forward.y)/radians};
    }
};

inline Frame rotation(Vector3 a) {
    const float sx = std::sin(a.x*radians), cx = std::cos(a.x*radians);
    const float sy = std::sin(a.y*radians), cy = std::cos(a.y*radians);
    const float sz = std::sin(a.z*radians), cz = std::cos(a.z*radians);
    return {{cz*cy-sz*sx*sy, sz*cy+cz*sx*sy, -cx*sy},
            {-sz*cx, cz*cx, sx}, {cz*sy+sz*sx*cy, sz*sy-cz*sx*cy, cx*cy}};
}

// Different Euler conventions can put the same pivot in the right place
// while reversing both straps. Encode the same target basis each time.
inline Vector3 attachmentAngles(Vector3 wanted, MountOrder order) {
    if (order == MountOrder::zxy) return wanted;
    const auto f = rotation(wanted);
    if (order == MountOrder::yxz) {
        const Frame inverse{{f.right.x,f.forward.x,f.up.x},
                            {f.right.y,f.forward.y,f.up.y},
                            {f.right.z,f.forward.z,f.up.z}};
        return scale(inverse.angles(),-1.f);
    }
    return {std::atan2(-f.up.y,f.up.z)/radians,
            std::asin(std::clamp(f.up.x,-1.f,1.f))/radians,
            std::atan2(-f.forward.x,f.right.x)/radians};
}

// Root is a manual alternative. If the measured mount is unavailable,
// keep the user's trim relative to the root preset.
inline Mount root(const Player& player, const Style& style) {
    auto a = style.axes;
    if (style.rucksack() && style.bone == Style::topSpine) {
        a[1] += Style::onRoot[1] - Style::shoulder[1];
        a[5] += Style::onRoot[5] - Style::shoulder[5];
    }
    const float z = style.rucksack() ? (player.owner.actor == lucia ? .425f : .465f) : .36f;
    // The verified 0.1.8 Root preset sent 179 radians, equivalent to
    // 175.94453 degrees. Preserve that pose and allow one-degree trims.
    constexpr float wornYaw = 175.94453f;
    const float yaw = style.rucksack() ? wornYaw + (a[5] - Style::onRoot[5]) : float(a[5]);
    return {{a[0]/100.f, a[1]/100.f, z + a[2]/100.f},
            {float(a[3]), float(a[4]), yaw}};
}

// Explicit spine presets use a constant basis. Never store a pose sampled
// while an idle, turn or menu animation is in progress.
inline Mount spine(const Style& style) {
    const auto& a = style.axes;
    if (style.rucksack() && style.bone == Style::topSpine) {
        // Dealer's Choice, visible on foot. SKEL_Spine4 axes in the
        // character's frame are up, forward and left. Keep the measured
        // orientation in bone space and apply trim in the pack's axes.
        const Vector3 origin{.155f + a[2]/100.f, a[1]/100.f, -a[0]/100.f};
        const Vector3 base{0.f,-90.f,-176.f};
        if (!a[3] && !a[4] && !a[5]) return {origin,base};
        const auto mount = rotation(base);
        const auto trim = rotation({float(a[3]),float(a[4]),float(a[5])});
        return {origin, Frame{mount.world(trim.right),mount.world(trim.forward),mount.world(trim.up)}.angles()};
    }
    Vector3 p{a[2]/100.f,a[1]/100.f,-a[0]/100.f};
    if (!style.rucksack()) return {p,{float(a[3]),90.f+a[4],float(a[5])}};
    const Frame f = rotation({float(a[3]),float(a[4]),180.f+a[5]});
    const auto local = [](Vector3 v) -> Vector3 { return {-v.z,v.y,v.x}; };
    p = {-p.x,p.y,-p.z};
    return {p,Frame{local(f.right),local(f.forward),local(f.up)}.angles()};
}

} // namespace dp::rig
