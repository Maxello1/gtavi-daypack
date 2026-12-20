#pragma once

#include "host.hpp"
#include "menu.hpp"
#include "shoulders.hpp"
#include <cassert>
#include <cstring>

namespace sim {
using namespace dp;

constexpr uint32_t boost = 0x2D06662E, duke = 0x63701876;
constexpr Guid stack{{20}}, gun{{21}}, locker{{22}}, carrier{{23}};
constexpr Guid wardrobe{{24}}, otherCharacter{{25}}, root{{26}};
constexpr Ped me{1, 2};
constexpr Object prop{3, 4};
// This is the 32-bit handle observed for Jason by Kerosene (src/items.cpp).
constexpr uint32_t jasonInventory = 0xC0000003u;

struct World {
    Owner owner{};
    uint32_t inventory{jasonInventory};
    bool indirect{}, missingOwner{}, duplicateOwner{};
    int bags{}, quantity{2}, spawned{}, removed{}, attaches{}, spendCalls{}, gives{}, trunks{}, scans{};
    bool inCar{}, handling{}, carrying{}, interrupted{}, stale{}, attached{}, live{}, armed{true},
         badChild{}, refuse{}, noRoute{}, noCarrier{}, wrongSlot{}, moving{}, unknown{}, failedSpend{};
    uint64_t model{};
    uint64_t carriedModel{};
    int boneIndex{17};
    bool frozen{}, strapBusy{}, clothesMissing{}, clothesStreaming{}, badPoint{};
    float heading{};
    int positions{}, detaches{}, fitted{}, unfitted{}, streamsForStraps{};
    uint32_t strapID{};
    uintptr_t strapRecord{};
    uint32_t requestedBone{}, attachedBone{};
    uint32_t attachedTag{};
    MountOrder nativeOrder{};
    bool inverted{}, delayed{}, shown{};
    int placementReads{};
    Vector3 offset{}, rotation{}, attachRadians{};
    Mount socketPose{{0,-.13f,.465f},{10,0,180}};
    Mount handPose{socketPose};
    int handIndex{163};
    bool badFrame{};
    int streams{}, releases{}, plays{}, stops{};
    uint32_t dict{}, clip{}, propDict{}, propClip{}, gameMs{};
    bool delayClips{}, refuseClip{}, refuseProp{}, aiming{}, failAttachment{};
    std::string screen;
    bool shows(const char* s) const { return screen.find(s) != std::string::npos; }
    void frame() { screen.clear(); fakeHost()->blocked = 0; }
};
inline World world;
inline uint32_t serial{};

// Simulate actual bone and object coordinate queries, independently of
// the add-on's Euler conversion. A different host order reverses the bag
// but keeps the same pivot and attached=true.
inline Vector3 spinePoint(const World& w, Vector3 v) {
    using namespace dp::rig;
    const auto fixed = rotation({0,-90,-176});
    const auto delta = sub(v,{.155f,-.13f,0});
    const Vector3 local{dot(delta,fixed.right),dot(delta,fixed.forward),dot(delta,fixed.up)};
    return add(w.socketPose.position,rotation(w.socketPose.angles).world(local));
}

// Interpret the raw attachment arguments directly. Do not share the
// add-on's degree conversion with the simulated engine.
inline Vector3 nativeTurn(Vector3 a, MountOrder order, Vector3 v) {
    const auto x = [a](Vector3 p) -> Vector3 {
        const auto c=std::cos(a.x), s=std::sin(a.x);
        return {p.x, c*p.y-s*p.z, s*p.y+c*p.z};
    };
    const auto y = [a](Vector3 p) -> Vector3 {
        const auto c=std::cos(a.y), s=std::sin(a.y);
        return {c*p.x+s*p.z, p.y, c*p.z-s*p.x};
    };
    const auto z = [a](Vector3 p) -> Vector3 {
        const auto c=std::cos(a.z), s=std::sin(a.z);
        return {c*p.x-s*p.y, s*p.x+c*p.y, p.z};
    };
    if (order == MountOrder::yxz) return y(x(z(v)));
    if (order == MountOrder::xyz) return x(y(z(v)));
    return z(x(y(v)));
}

inline Vector3 propPoint(const World& w, Vector3 v) {
    if (w.inverted) v = {-v.x,v.y,-v.z};
    v = nativeTurn(w.attachRadians,w.nativeOrder,v);
    return spinePoint(w,dp::rig::add(w.offset,v));
}

inline void reset() {
    world = {};
    world.owner = {jason, Guid{{101, GetCurrentProcessId(), static_cast<uint32_t>(GetTickCount64()), ++serial}}};
    fakeHost()->absent = 0;
    fakeHost()->version = build;
    fakeHost()->buttons = 0;
}

template<class T> void write(void* dest, size_t offset, const T& value) {
    std::memcpy(static_cast<uint8_t*>(dest) + offset, &value, sizeof value);
}

template<class T> T read(uint64_t base, size_t offset) {
    T value{};
    std::memcpy(&value, reinterpret_cast<const uint8_t*>(base) + offset, sizeof value);
    return value;
}

inline void record(uint64_t at, const Guid& guid, uint32_t type, const Guid& parent, uint32_t slot, int qty, int children) {
    auto* out = reinterpret_cast<void*>(at);
    write(out, 0, guid);
    write(out, 0x10, type);
    write(out, 0x14, parent);
    write(out, 0x24, slot);
    write(out, 0x30, static_cast<int64_t>(qty));
    write(out, 0x38, children);
}

inline uint64_t* dispatch(uint64_t id, const uint64_t* a, unsigned n) {
    static uint64_t ret[2];
    auto& w = world;
    const uint32_t currentSlot = w.owner.actor == jason ? 0xD07C7F8D : 0xDEA71BFA;
    const uint32_t otherSlot = w.owner.actor == jason ? 0xDEA71BFA : 0xD07C7F8D;
    ret[0] = ret[1] = 0;
    switch (id) {
    case 0x0430B50DC8065BD9: ret[0] = 1; break;
    case 0x6471F11FF69D8A77: ret[0] = me.a; ret[1] = me.b; break;
    case 0xD1F0E9882BD42914: ret[0] = a[0] == me.a || (a[0] == prop.a && w.live) || (a[0]==99 && w.carrying); break;
    case 0x18AFB44582A4E077: case 0x0E3B205C046D5EFD: case 0xA7E3A4AAB81B1688: break;
    case 0xE2DA35F466854298: ret[0] = w.inCar; break;
    case 0x833686498630267D: ret[0] = UINT32_MAX; break;
    case 0xB0D3D66927F932D5: ret[0] = w.carrying ? 99 : 0; break;
    case 0x0742F4121381B7F0: ret[0] = w.handling; break;
    case 0xC2AFEF69CD5E1C47: ret[0] = 4; break;
    case 0xE14D40F7F7B2B95D: ret[0] = w.owner.actor; break;
    case 0x5C09919CEC2DCB5D: ret[0] = w.inventory; break;
    case 0x5ACC207E04945AEF: ret[0] = w.moving ? 0x40000000 : 0; break;
    case 0x60C53ABAFCC11B47:
        assert(n == 3 && a[0] == w.inventory && read<Guid>(a[1], 0) == w.owner.guid && a[2] == 0x5E21B84F);
        ret[0] = w.unknown ? UINT32_MAX : w.noCarrier ? 0 : 1;
        break;
    case 0xE7A37576779202C1:
        assert(n == 5 && a[0] == w.inventory && w.inventory != UINT32_MAX);
        if (a[2] == 0x4F31C2D3) {
            assert(a[3] == currentSlot);
            if (w.indirect) break;
            write(reinterpret_cast<void*>(a[4]), 0, w.owner.guid);
        } else if (a[2] == 0x350BCC77) {
            assert(w.indirect && a[3] == 0x3DABBFA7);
            write(reinterpret_cast<void*>(a[4]), 0, wardrobe);
        } else {
            assert(a[2] == 0xADD53A2D && a[3] == 0x5E21B84F && read<Guid>(a[1], 0) == w.owner.guid);
            if (w.noCarrier) break;
            write(reinterpret_cast<void*>(a[4]), 0, carrier);
        }
        ret[0] = 1;
        break;
    case 0x3B546F7668FF1710:
        assert(n == 4 && a[0] == w.inventory);
        if (read<Guid>(a[1], 0) == w.owner.guid) {
            record(a[2], w.owner.guid, 0x4F31C2D3, root, currentSlot, 1,
                   1 + !w.noCarrier + (w.quantity > 0));
        } else if (read<Guid>(a[1], 0) == wardrobe) {
            record(a[2], wardrobe, 0x350BCC77, otherCharacter, 0x3DABBFA7, 1, 1500);
        } else if (read<Guid>(a[1], 0) == otherCharacter) {
            record(a[2], otherCharacter, 0x4F31C2D3, root, otherSlot, 1, 1);
        } else if (read<Guid>(a[1], 0) == root) {
            record(a[2], root, 1, {}, 0, 1, w.missingOwner ? 1 : 2);
        } else {
            assert(read<Guid>(a[1], 0) == carrier);
            record(a[2], carrier, 0xADD53A2D, w.owner.guid, w.wrongSlot ? 1 : 0x5E21B84F, 1, w.bags);
        }
        ret[0] = 1;
        break;
    case 0xD4C7C4BB3265B7A0:
        ++w.scans;
        if (w.badChild) break;
        assert(n == 4 && a[0] == w.inventory);
        // No stash bag or loot payload may be visited, even when two bags exist.
        if (read<Guid>(a[1], 0) == root) {
            assert(w.indirect && a[2] < 2);
            if (!a[2]) record(a[3], otherCharacter, 0x4F31C2D3, root, w.duplicateOwner ? currentSlot : otherSlot, 1, 1);
            else record(a[3], w.owner.guid, 0x4F31C2D3, root, currentSlot, 1, 2);
        } else if (read<Guid>(a[1], 0) == w.owner.guid) {
            if (!a[2]) record(a[3], locker, 0x7A2BBA25, w.owner.guid, 0x5FF915FB, 1, 1);
            else if (!w.noCarrier && a[2] == 1) record(a[3], carrier, 0xADD53A2D, w.owner.guid, 0x5E21B84F, 1, w.bags);
            else record(a[3], stack, boost, w.owner.guid, pockets, w.quantity, 0);
        } else {
            assert(read<Guid>(a[1], 0) == locker);
            record(a[3], gun, duke, locker, 0x7A78C04D, 1, 0);
        }
        ret[0] = 1;
        break;
    case 0x2BD74AAD0D65E791: assert(a[2] == duke); ret[0] = w.armed; break;
    case 0x57630A15EAAA0AC4: {
        assert(n == 2 && a[0] == w.inventory && !w.bags && w.quantity > 0);
        assert(read<uint64_t>(read<uint64_t>(a[1], 0), 16) == 0x5C1D1191FBC36CF7);
        assert(read<uint32_t>(a[1], 0x14) == boost && read<Guid>(a[1], 0x18) == stack);
        assert(read<int32_t>(a[1], 0x28) == 1);
        ++w.spendCalls;
        if (!w.failedSpend) --w.quantity;
        break;
    }
    case 0xFC28595CA0088AF6: {
        assert(n == 5 && a[0] == me.a && a[1] == me.b && !a[2] && !a[3] && !w.bags);
        assert(read<uint32_t>(a[4], 8) == 1 && read<uint32_t>(a[4], 16) == 8);
        const auto entry = read<uint64_t>(a[4], 0x28);
        assert(read<uint32_t>(entry, 8) == w.inventory && read<Guid>(entry, 0xC) == gun && !read<uint8_t>(entry, 0x20));
        assert(read<int>(entry, 0x1C) == (w.armed ? 1 : 2));
        ++w.trunks;
        if (!w.refuse) { w.armed = !w.armed; ret[0] = 1; }
        break;
    }
    case 0x32F80E5ECB9E97D7: case 0xE152AEA6B1DF64D3: case 0xB74019DCAC1734B0:
    case 0x7F07AEBCA854B5CF: case 0xAD6886E212DF34E0: case 0x26A8372BB81C7A4F: break;
    case 0xB41E31626C906982: ret[0] = w.aiming; break;
    case 0xCDE06B4B579D5D52: assert(n == 1); ++w.streams; break;
    case 0xFF64BF35D8009017: ret[0] = !w.delayClips; break;
    case 0xAC5CC2B9B89CEBAF: assert(w.streams > w.releases); ++w.releases; break;
    case 0x582C0998B0981713: ret[0] = w.gameMs; break;
    case 0x593B6EB7211B62A3:
    case 0xB818030E885E113A:
    case 0x2BF15FF56800C95E: {
        const bool bag = a[0] == prop.a && a[1] == prop.b;
        assert(bag ? w.live && !w.stale : a[0] == me.a && a[1] == me.b);
        auto& dict = bag ? w.propDict : w.dict;
        auto& clip = bag ? w.propClip : w.clip;
        if (id == 0x593B6EB7211B62A3) {
            assert(n == 5 && a[4] == 3);
            ret[0] = !(bag ? w.refuseProp : w.refuseClip) && dict == a[2] && clip == a[3];
        } else if (id == 0x2BF15FF56800C95E) {
            assert(n == 5 && clip && dict == a[2] && clip == a[3]);
            dict = clip = 0;
            ++w.stops;
        } else {
            assert(n == 3 && !clip && !w.bags && !w.delayClips);
            assert(w.frozen ? !w.attached && !w.attachedBone : w.attached && !bag);
            assert(w.model == 0x57147A01FDD70491ull);
            const auto block = a[2];
            assert(!(block % 16) && !read<uint64_t>(block, 0));
            dict = read<uint32_t>(block, 8);
            clip = read<uint32_t>(block, 12);
            const auto duration = read<int32_t>(block, 40);
            if (dict == 0xBC9CC230) {
                assert(clip == (bag ? 0x4EEAE319u : 0x7AA5B7F4u) && duration == 4600);
            } else {
                assert(dict == 0xB0436A4C);
                if (clip == (bag ? 0x974C7435u : 0x6FAD1258u)) assert(duration == 60000);
                else assert(clip == (bag ? 0x81DFFF98u : 0x1587F52Du) && duration == 3300);
            }
            assert(read<uint64_t>(block, 56) == (duration == 60000));
            assert(read<uint64_t>(block, 64) == 1 && read<uint64_t>(block, 72) == 0x8000);
            assert(read<float>(block, 20) == 1.f && read<float>(block, 80) == -1.f);
            ++w.plays;
        }
        break;
    }
    case 0x91D0AAF83DCF226A:
        assert(n == 2 && a[0] == me.a);
        std::memcpy(ret,&w.heading,sizeof(float));
        break;
    case 0xBF1794B1E83F8039:
    case 0x4F1ED7B7E7660CD7: {
        const bool joint = id == 0xBF1794B1E83F8039;
        assert(n == (joint ? 5u : 4u));
        if (w.badPoint) break;
        if (!joint && a[0] == me.a) { ret[0] = a[2]; ret[1] = a[3]; break; }
        assert(joint ? a[0] == me.a : a[0] == prop.a && w.live && !w.stale);
        const bool hand = joint ? a[2] == 0x934D : w.attachedBone == 163;
        const auto& pose = hand ? w.handPose : w.socketPose;
        Vector3 axis{};
        if (!(hand && w.badFrame))
            std::memcpy(&axis,a+(joint ? 3 : 2),sizeof axis);
        auto point = rig::add(pose.position,rig::rotation(pose.angles).world(axis));
        if (joint && a[2] == Style::topSpine) point = spinePoint(w,axis);
        if (!joint && w.attachedTag == Style::topSpine) {
            ++w.placementReads;
            point = w.delayed ? Vector3{} : propPoint(w,axis);
        }
        std::memcpy(ret,&point,sizeof point);
        break;
    }
    case 0x294E68AB82610485:
        assert(n == 3 && a[0] == prop.a && !w.stale && !w.attached);
        w.frozen = a[2] != 0;
        break;
    case 0x53E25C7ADC65CCAE:
        assert(n == 8 && w.frozen && !w.attached && !w.stale && a[0] == prop.a);
        std::memcpy(&w.offset, &a[2], sizeof(Vector3));
        ++w.positions;
        break;
    case 0x0121BBE16337CEB2:
        assert(n == 6 && a[4] == 2 && w.frozen && !w.attached && !w.stale && a[0] == prop.a);
        std::memcpy(&w.rotation, &a[2], sizeof(Vector3));
        break;
    case 0x33E80177B03DA5B6:
        assert(n == 5 && a[0] == me.a && !w.bags && !w.strapID && !w.strapBusy);
        assert(a[2] >> 32 == 0x44E21C90 && a[3] == 0xff0f0000u && a[4]);
        w.strapID = static_cast<uint32_t>(a[2]);
        w.strapRecord = ++w.fitted;
        ret[0] = 1;
        break;
    case 0xD91AA37E72B91618:
        assert(n == 3 && a[0] == me.a && w.strapID == a[2] && !w.strapBusy);
        w.strapID = 0;
        w.strapRecord = 0;
        ++w.unfitted;
        break;
    case 0x6C660BB25792A0F9:
        if (a[0] == prop.a) std::memcpy(ret,&w.socketPose.position,sizeof(Vector3));
        break;
    case 0xD3651963B68394E5:
        assert(n == 4 && a[0] == me.a);
        ret[0] = a[2]; ret[1] = a[3];
        break;
    case 0x3CD34B701F635079:
        assert(n == 3 && a[0] == prop.a && a[2] == 2);
        std::memcpy(ret,&w.socketPose.angles,sizeof(Vector3));
        break;
    case 0x41A551CEC0BD72F7:
        w.requestedBone = static_cast<uint32_t>(a[2]);
        ret[0] = static_cast<uint32_t>(w.requestedBone == 0x934D ? w.handIndex : w.boneIndex);
        break;
    case 0x6DEF2C9A2589560C: ret[0] = a[0]==99 ? w.carriedModel : w.stale ? 77 : w.model; break;
    case 0x37B27ED0E86B4B03: case 0xF6BAC47309907DF6:
        assert(a[0] == prop.a && a[1] == prop.b && !w.stale);
        if (id == 0x37B27ED0E86B4B03) w.shown = a[2]!=0;
        break;
    case 0x54F86920946442C7:
        assert(!w.bags && a[0] == prop.a && a[1] == prop.b && a[2] == me.a && a[3] == me.b);
        assert(n == 14 && !a[11] && !w.frozen);
        w.attachedBone = static_cast<uint32_t>(a[4]);
        w.attachedTag = w.attachedBone ? w.requestedBone : 0;
        std::memcpy(&w.offset, &a[5], sizeof(Vector3));
        std::memcpy(&w.attachRadians, &a[7], sizeof(Vector3));
        w.rotation = rig::scale(w.attachRadians,57.295779513f);
        ++w.attaches;
        w.attached = !w.failAttachment;
        w.failAttachment = false;
        break;
    case 0x6B68FAC1EAB5C3AD: ret[0] = w.attached; break;
    case 0x4071352C9B321629: assert(a[0] == prop.a && !w.stale); w.attached = false; w.attachedBone = 0; ++w.detaches; break;
    case 0x42E65B68B32C7387:
        assert(n == 1 && read<Object>(a[0], 0) == prop && w.live && !w.stale);
        assert(!w.frozen);
        w.live = false;
        ++w.removed;
        break;
    default: assert(false && "Unrecognized native call");
    }
    return ret;
}
} // namespace sim
