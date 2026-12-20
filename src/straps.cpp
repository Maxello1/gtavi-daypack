#include "straps.hpp"
#include "nativecaller.h"

namespace dp::wardrobe {
namespace {
constexpr uint64_t equip = 0x33E80177B03DA5B6, takeOff = 0xD91AA37E72B91618, exists = 0xD1F0E9882BD42914;
constexpr uint64_t carried = 0xB0D3D66927F932D5, modelOf = 0x6DEF2C9A2589560C;

// packs.rpf KitName values, not drawable IDs. The single-state fb1 and
// mb1 entries select WS05 directly. The regular kits have outfit states.
uint32_t itemFor(uint32_t actor, Straps mode) {
    if (actor != jason && actor != lucia) return 0;
    // Jason's observed strap kit and the female kit with the same
    // garment preset (4DD51016). Neither is a player carry item.
    if (mode == Straps::mission) return actor == jason ? 0x905B7B49 : 0xFFF96E64;
    if (mode == Straps::ws05) return actor == jason ? 0x016E474B : 0x67CEEB4C;
    if (mode == Straps::outfit) return actor == jason ? 0xEAAB6B3D : 0xC8E21801;
    return 0;
}
} // namespace

const char* Layer::status() const {
    switch (state) {
    case State::off: return nullptr;
    case State::loading: case State::checking: return "Loading straps";
    case State::on: return "Outfit straps";
    case State::blocked: return "Straps occupied";
    default: return "Bag straps only";
    }
}

void Layer::clear() {
    if (state == State::off) return;
    // Refuse to remove a pre-existing, replacement or ambiguous piece.
    if (submitted && target.valid() && vh::invoke<bool>(exists,target)) {
        Slot cur{};
        if (ours && read(target,cur) && cur.item == wanted && cur.record == ours && !cur.another) {
            // A real pickup can reuse the same strap record. Relinquish
            // it to that rucksack until the game takes it off.
            const auto real = vh::invoke<Entity>(carried,target);
            if (!real.valid() || (vh::invoke<bool>(exists,real) &&
                                  vh::invoke<uint64_t>(modelOf,real) != Style::rucksackKey))
                vh::invoke<void>(takeOff,target,wanted);
        }
    }
    *this = {};
}

void Layer::update(const Player& player, Straps mode, uint64_t now) {
    const auto item = itemFor(player.owner.actor,mode);
    if (item != wanted || target != player.ped) {
        if (state != State::off) clear();
        if (!item) return;
        target = player.ped;
        wanted = item;
        state = State::loading;
        since = now;
    }
    if (!item || now < checkAt || state == State::blocked || state == State::failed) return;
    Slot cur{};
    if (!nativeExists(equip) || !nativeExists(takeOff) || !read(target,cur)) {
        if (ours && ++missedReads <= 2) {
            checkAt = now + 800;
            return;
        }
        state = State::failed;
        logLine("[Daypack] Outfit read unavailable. Keeping the prop alone");
        return;
    }
    missedReads = 0;
    const auto confirm = [&](const Slot& candidate) {
        if (candidate.item == wanted && candidate.record && !candidate.another && (!ours || ours == candidate.record)) {
            if (!ours) logLine("[Daypack] Outfit straps confirmed");
            ours = candidate.record;
            state = State::on;
            checkAt = now + 800;
            return true;
        }
        return false;
    };
    if (submitted) {
        if (!confirm(cur) && (ours || cur.item || cur.another || now-since >= 1000)) {
            submitted = false;
            if (ours && !cur.item && !cur.another && now >= retryAfter) {
                // Changing clothes can clear the accessory. Wait for the
                // outfit to settle, then run all empty-slot checks again.
                // A second immediate removal means this outfit rejects it.
                ours = 0;
                key = {};
                state = State::loading;
                since = checkAt = now + 1500;
                retryAfter = now + 10000;
                logLine("[Daypack] Outfit cleared the straps. Waiting for the new outfit");
                return;
            }
            state = cur.item || cur.another ? State::blocked : State::failed;
            logLine("[Daypack] Outfit straps changed or unavailable. Keeping the prop alone");
        }
        return;
    }
    if (cur.item || cur.another) {
        state = State::blocked;
        return;
    }
    const auto loaded = stream(target,item,key,!key.item);
    if (loaded == Load::streaming && now-since < 1800) return;
    if (loaded == Load::ready && key.item == item) {
        // Check the empty slot again after requesting the piece.
        if (!read(target,cur) || cur.item || cur.another) {
            state = State::blocked;
            return;
        }
        const uint64_t lo = key.item | (uint64_t(key.pack) << 32);
        if (vh::invoke<BOOL>(equip,target,lo,key.flags,TRUE)) {
            submitted = true;
            since = now;
            state = State::checking;
            // Claim a synchronous result before the next tick can switch characters.
            if (read(target,cur)) confirm(cur);
            return;
        }
    }
    logLine("[Daypack] Strap kit not available on this outfit. Keeping the prop alone");
    state = State::failed;
}
} // namespace dp::wardrobe
