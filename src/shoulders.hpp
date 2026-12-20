#pragma once

#include "game.hpp"
#include <algorithm>
#include <cmath>

namespace dp::rig {

// The native takes Z-X-Y Euler angles (rotation order 2). Work in the
// character's right, forward and up axes until the final bone conversion.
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

// Author the mount in player space. Root yaw deliberately stays at 181
// instead of being wrapped through an Euler conversion at the half turn.
inline Mount root(const Player& player, const Style& style) {
    const auto& a = style.axes;
    const float z = style.rucksack() ? (player.owner.actor == lucia ? .425f : .465f) : .36f;
    return {{a[0]/100.f, a[1]/100.f, z + a[2]/100.f},
            {float(a[3]), float(a[4]), (style.rucksack() ? 180.f : 0.f) + a[5]}};
}

// Explicit spine presets use a constant basis. Never store a pose sampled
// while an idle, turn or menu animation is in progress.
inline Mount spine(const Style& style) {
    const auto& a = style.axes;
    Vector3 p{a[2]/100.f,a[1]/100.f,-a[0]/100.f};
    if (!style.rucksack()) return {p,{float(a[3]),90.f+a[4],float(a[5])}};
    const Frame f = rotation({float(a[3]),float(a[4]),180.f+a[5]});
    const auto local = [](Vector3 v) -> Vector3 { return {-v.z,v.y,v.x}; };
    p = {-p.x,p.y,-p.z};
    return {p,Frame{local(f.right),local(f.forward),local(f.up)}.angles()};
}

} // namespace dp::rig
