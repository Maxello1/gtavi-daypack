#include "pack.hpp"
#include <algorithm>

namespace dp {

const Stack* Inventory::entry(uint32_t id, const Guid& guid) const {
    for (const auto& s : stacks) if (s.id == id && s.guid == guid) return &s;
    return nullptr;
}

uint32_t Inventory::copies(uint32_t id) const {
    uint32_t n = 0;
    for (const auto& s : stacks) if (s.id == id) ++n;
    return n;
}

uint32_t Inventory::total(uint32_t id) const {
    uint32_t n = 0;
    for (const auto& s : stacks) if (s.id == id) n += s.count;
    return n;
}

uint32_t Inventory::equipped(uint32_t cost) const {
    uint32_t n = 0;
    for (const auto& s : stacks) {
        const auto* item = findItem(s.id);
        if (item && !item->limit && item->cost == cost) n += s.count;
    }
    return n;
}

uint32_t Pack::used() const {
    uint32_t n = 0;
    for (const auto& s : slots) if (const auto* item = findItem(s.id)) n += item->cost;
    return n;
}

uint32_t Pack::count(uint32_t id) const {
    uint32_t n = 0;
    for (const auto& s : slots) if (s.id == id) ++n;
    return n;
}

static bool validSlot(const Slot& slot) {
    const auto* item = findItem(slot.id);
    return item && (item->limit == 0) == slot.gun.valid();
}

bool Pack::valid() const {
    if (!owner.valid() || used() > capacity) return false;
    for (const auto& s : slots) {
        if (!s.id && !s.gun.valid()) continue;
        if (!validSlot(s) || (s.gun.valid() && count(s.id) > 1)) return false;
    }
    const auto& p = pending;
    if (p.direction == Direction::none)
        return !p.slot.id && !p.slot.gun.valid() && !p.source.valid() && !p.before && !p.stackBefore;
    if (!validSlot(p.slot)) return false;
    const Item& it = *findItem(p.slot.id);
    if (!it.limit && (!(p.source == p.slot.gun) || p.before > 1)) return false;
    if (p.direction == Direction::put)
        return p.source.valid() && p.stackBefore && p.stackBefore <= p.before &&
               p.before <= 1000000 && used() + it.cost <= capacity && (it.limit || !count(it.id));
    if (p.direction != Direction::take || p.stackBefore || (it.limit ? p.before >= it.limit || p.source.valid() : p.before != 0))
        return false;
    return std::find(slots.begin(), slots.end(), p.slot) != slots.end();
}

const char* Pack::prepare(const Inventory& inv, const Slot& slot, Direction dir) {
    if (!valid() || pending.direction != Direction::none) return "Resolve the previous transfer first";
    if (!validSlot(slot) || dir == Direction::none) return "Unavailable item";
    const auto& item = *findItem(slot.id);
    const bool put = dir == Direction::put;
    const uint32_t before = inv.total(slot.id);
    if (put && used() + item.cost > capacity) return "Not enough space in Daypack";
    if (!put && std::find(slots.begin(), slots.end(), slot) == slots.end()) return "No longer in Daypack";
    Intent plan{dir, slot, {}, before, 0};
    if (item.limit) {
        if (put) {
            for (const auto& s : inv.stacks) {
                if (s.id != slot.id || !s.count) continue;
                plan.source = s.guid;
                plan.stackBefore = s.count;
                break;
            }
            if (!plan.source.valid()) return "No longer in your pockets";
        } else if (before >= item.limit) return "Pockets full. Item stays packed";
    } else {
        const Stack* gun = inv.entry(slot.id, slot.gun);
        if (!gun || inv.copies(slot.id) != 1) return "Cannot verify a unique locker entry";
        if (put && (!gun->count || count(slot.id))) return "Gun is no longer available";
        if (!put && gun->count) return "Already carried. Refresh Daypack";
        if (!put && inv.equipped(item.cost) >= 2) return "Stow another gun of this size first";
        plan.source = slot.gun;
        plan.stackBefore = before;
    }
    pending = plan;
    if (valid()) return nullptr;
    pending = {};
    return "Could not verify transfer";
}

Observation observe(const Intent& p, const Inventory& inv) {
    const auto* item = findItem(p.slot.id);
    if (!item || p.direction == Direction::none) return Observation::uncertain;
    const Stack* source = inv.entry(p.slot.id, p.source);
    if (!item->limit && (!source || inv.copies(p.slot.id) != 1)) return Observation::uncertain;
    const uint32_t now = inv.total(p.slot.id);
    const uint32_t left = source ? source->count : 0;
    const bool put = p.direction == Direction::put;
    if (now == p.before && (!put || left == p.stackBefore)) return Observation::unchanged;
    if (put ? (now + 1 == p.before && left + 1 == p.stackBefore) : (now == p.before + 1))
        return Observation::moved;
    return Observation::uncertain;
}

bool Pack::apply() {
    if (!valid() || pending.direction == Direction::none) return false;
    const bool put = pending.direction == Direction::put;
    auto it = std::find(slots.begin(), slots.end(), put ? Slot{} : pending.slot);
    if (it == slots.end()) return false;
    *it = put ? pending.slot : Slot{};
    pending = {};
    return true;
}

} // namespace dp
