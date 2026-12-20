#pragma once

#include "game.hpp"
#include "nativecaller.h"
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
inline Vector3 cross(Vector3 a, Vector3 b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
inline bool unit(Vector3& v, float lo, float hi) {
    const float d = std::sqrt(dot(v,v));
    if (!(d >= lo && d <= hi)) return false;
    v = scale(v, 1.f/d);
    return true;
}

struct Frame {
    Vector3 right{1,0,0}, forward{0,1,0}, up{0,0,1};
    Vector3 local(Vector3 p) const { return {dot(p,right), dot(p,forward), dot(p,up)}; }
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

constexpr uint64_t boneCoords = 0xBF1794B1E83F8039, toLocal = 0xD3651963B68394E5;
constexpr int leftArm = 0x93F1, rightArm = 0xB3F1, spine2 = 0x384C, spine3 = 0x384D, spine4 = 0x384E;

inline Vector3 point(Ped ped, int tag, Vector3 delta = {}) {
    return vh::invoke<Vector3>(toLocal, ped, vh::invoke<Vector3>(boneCoords, ped, tag, delta));
}

struct Shoulders {
    Frame torso;
    Vector3 center;
    bool measured{};
    explicit Shoulders(const Player& player, bool sample) {
        const bool smaller = player.owner.actor == lucia;
        center.z = smaller ? .425f : .465f;
        if (!sample || !nativeExists(boneCoords) || !nativeExists(toLocal)) return;
        const auto l = point(player.ped, leftArm), r = point(player.ped, rightArm);
        const auto mid = scale(add(l,r), .5f);
        Frame f;
        f.right = sub(r,l);
        auto vertical = sub(mid, point(player.ped, spine2));
        if (!(std::abs(mid.x) < .16f && std::abs(mid.y) < .22f && mid.z > .30f && mid.z < .65f) ||
            !unit(f.right,.23f,.54f) || f.right.x < .70f || !unit(vertical,.08f,.40f)) return;
        f.forward = cross(vertical,f.right);
        if (!unit(f.forward,.75f,1.01f) || f.forward.y < .78f) return;
        f.up = cross(f.right,f.forward);
        torso = f;
        // The arch is about 6 cm above the pack pivot. Seat it just above
        // the upper-arm sockets, with slightly less depth on Lucia.
        center = add(mid, f.world({0, smaller ? .014f : .004f, -.01f}));
        measured = true;
    }

    Mount worn(const Style& style) const {
        const auto& a = style.axes;
        const Vector3 shift{a[0]/100.f, a[1]/100.f, a[2]/100.f};
        // The loop side of this model faces local -Y. A/B face the other way.
        const Frame trim = rotation({float(a[3]), float(a[4]), 180.f+a[5]});
        Frame f{torso.world(trim.right), torso.world(trim.forward), torso.world(trim.up)};
        return {add(center,torso.world(shift)), f.angles()};
    }

    // Sample the socket axes once at fitting time. A spine bone can be
    // rolled 90 degrees relative to the character, including while idle.
    bool onBone(Ped ped, int tag, Mount& pose) const {
        if (!measured) return false;
        const auto p = point(ped,tag);
        const auto distance = sub(p,center);
        if (!(dot(distance,distance) < .16f)) return false;
        Frame basis;
        basis.right = sub(point(ped,tag,{.125f,0,0}),p);
        basis.forward = sub(point(ped,tag,{0,.125f,0}),p);
        if (!unit(basis.right,.10f,.15f) || !unit(basis.forward,.10f,.15f) ||
            std::abs(dot(basis.right,basis.forward)) > .025f) return false;
        basis.up = cross(basis.right,basis.forward);
        const Frame f = rotation(pose.angles);
        const Frame local{basis.local(f.right), basis.local(f.forward), basis.local(f.up)};
        pose = {basis.local(sub(pose.position,p)),local.angles()};
        return true;
    }
};

} // namespace dp::rig
