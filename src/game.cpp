#include "game.hpp"
#include "nativecaller.h"
#include <algorithm>
#include <cmath>

namespace dp {

namespace {
constexpr uint64_t playerId = 0x6471F11FF69D8A77, storyId = 0xC2AFEF69CD5E1C47,
    actorId = 0xE14D40F7F7B2B95D, inventoryId = 0x5C09919CEC2DCB5D,
    lookup = 0xE7A37576779202C1, getItem = 0x3B546F7668FF1710, child = 0xD4C7C4BB3265B7A0,
    inSlot = 0x60C53ABAFCC11B47, carried = 0xB0D3D66927F932D5, interaction = 0x0742F4121381B7F0,
    exists = 0xD1F0E9882BD42914, dead = 0x18AFB44582A4E077, vehicle = 0xE2DA35F466854298,
    fadedIn = 0x0430B50DC8065BD9, falling = 0x0E3B205C046D5EFD, ragdoll = 0xA7E3A4AAB81B1688,
    parachute = 0x833686498630267D, speed = 0x5ACC207E04945AEF,
    hasGun = 0x2BD74AAD0D65E791, trunk = 0xFC28595CA0088AF6, spend = 0x57630A15EAAA0AC4;
constexpr uint32_t character = 0x4F31C2D3, jasonSlot = 0xD07C7F8D, luciaSlot = 0xDEA71BFA,
    bags = 0xADD53A2D, bagContainerSlot = 0x5E21B84F, locker = 0x7A2BBA25, gunSlot = 0x7A78C04D;

struct alignas(16) Record {
    Guid guid;
    uint32_t type{};
    Guid parent;
    uint32_t slot{};
    uint8_t worn{}, reserved[7]{};
    int64_t quantity{};
    uint32_t children{};
    uint8_t expired{}, pad[195]{};
};
static_assert(sizeof(Record) == 256 && offsetof(Record, children) == 0x38);

bool read(int inv, const Guid& guid, Record& record) {
    alignas(16) Guid key = guid;
    return vh::invoke<bool>(getItem, inv, &key, &record, FALSE) && record.guid == guid &&
           !record.expired && record.children <= 1024;
}

bool readChild(int inv, const Guid& guid, uint32_t i, Record& out) {
    alignas(16) Guid key = guid;
    return vh::invoke<bool>(child, inv, &key, i, &out) && out.guid.valid() && out.parent == guid;
}

// Some inventory trees expose the wardrobe from an empty parent but require
// the actual root for character lookups. Follow Kerosene's wardrobe path,
// accepting only a uniquely identified child in the active character's slot.
bool characterGuid(int inv, uint32_t slot, Guid& result) {
    alignas(16) Guid zero{}, key{};
    if (vh::invoke<bool>(lookup, inv, &zero, character, slot, &key) && key.valid()) {
        result = key;
        return true;
    }

    constexpr uint32_t wardrobe = 0x350BCC77, wardrobeSlot = 0x3DABBFA7;
    key = {};
    if (!vh::invoke<bool>(lookup, inv, &zero, wardrobe, wardrobeSlot, &key) || !key.valid()) return false;
    // A wardrobe can contain thousands of articles. Only its parent matters.
    Record clothes{}, owner{}, root{};
    if (!vh::invoke<bool>(getItem, inv, &key, &clothes, FALSE) || !(clothes.guid == key) ||
        clothes.expired || clothes.type != wardrobe || clothes.slot != wardrobeSlot ||
        !clothes.parent.valid() || !read(inv, clothes.parent, owner) || owner.type != character ||
        !owner.parent.valid() || !read(inv, owner.parent, root) || root.parent.valid() ||
        root.children > 256) return false;
    Guid match{};
    for (uint32_t i = 0; i < root.children; ++i) {
        Record row{};
        if (!readChild(inv, root.guid, i, row)) return false;
        if (row.type != character || row.slot != slot) continue;
        if (row.expired || match.valid()) return false;
        match = row.guid;
    }
    if (!match.valid()) return false;
    result = match;
    return true;
}

// The carried-bags branch is strictly read-only. Never look inside a stash bag.
// Zero children in the container, or a confirmed absent container, can be clear.
bool clearOfBags(const Player& player) {
    const int inv = player.inventory;
    alignas(16) Guid parent = player.owner.guid, carrier{};
    const int n = vh::invoke<int>(inSlot, inv, &parent, bagContainerSlot);
    if (n < 0 || n > 1) return false;
    const bool found = vh::invoke<bool>(lookup, inv, &parent, bags, bagContainerSlot, &carrier);
    if (!found) return n == 0 && !carrier.valid();
    Record entry{};
    return n == 1 && carrier.valid() && read(inv, carrier, entry) && entry.parent == parent &&
           entry.type == bags && entry.slot == bagContainerSlot && entry.children == 0;
}

// Script inventory and trunk layouts adapted from tv7/DeepPockets (MIT).
struct Stamp { uint64_t zero[2], type, extra; };
struct Spend {
    Stamp* stamp;
    uint32_t reason, reserved, method, item;
    Guid guid;
    int32_t count;
    uint32_t rest[5];
};
static_assert(sizeof(Spend) == 0x40 && offsetof(Spend, guid) == 0x18 && offsetof(Spend, count) == 0x28);

struct Entry {
    uint64_t head;
    int32_t inventory;
    Guid guid;
    int32_t direction;
    uint8_t inHand, rest[15];
};
struct List {
    uint64_t head;
    uint32_t count, room, stride, one;
    uint64_t spare[2];
    Entry* pointers[16];
    Entry entries[16];
};
static_assert(sizeof(Entry) == 0x30 && offsetof(Entry, guid) == 0xC && offsetof(Entry, inHand) == 0x20);
static_assert(offsetof(List, pointers) == 0x28);
} // namespace

bool supported() {
    if (getGameVersion() != build) return false;
    for (auto id : {playerId, storyId, actorId, inventoryId, lookup, getItem, child, inSlot, carried,
                    interaction, exists, dead, vehicle, fadedIn, falling, ragdoll, parachute, speed, hasGun}) {
        if (!nativeExists(id)) return false;
    }
    return true;
}

const char* inspect(Player& player) {
    player = {};
    if (!vh::invoke<bool>(fadedIn)) return "Wait for gameplay to resume";
    const Ped p = vh::invoke<Ped>(playerId);
    if (!p.valid() || !vh::invoke<bool>(exists, p) || vh::invoke<bool>(dead, p) ||
        vh::invoke<bool>(vehicle, p, TRUE, FALSE, FALSE) || vh::invoke<bool>(falling, p) ||
        vh::invoke<bool>(ragdoll, p) || vh::invoke<int>(parachute, p) >= 0)
        return "Use Daypack on foot";
    if (vh::invoke<Entity>(carried, p).valid() || vh::invoke<bool>(interaction, p, FALSE))
        return "Finish carrying or handling the item first";
    const Entity person = vh::invoke<Entity>(storyId, p);
    if (!person.valid()) return "Story character unavailable";
    const uint32_t actor = vh::invoke<uint32_t>(actorId, person);
    if (actor != jason && actor != lucia) return "Switch to Jason or Lucia";
    const int inv = vh::invoke<int>(inventoryId, p);
    if (!hasInventory(inv)) return "No inventory for the current player";
    Guid owner{};
    if (!characterGuid(inv, actor == jason ? jasonSlot : luciaSlot, owner))
        return actor == jason ? "Cannot find Jason's inventory" : "Cannot find Lucia's inventory";
    const Player current{p, {actor, owner}, inv};
    if (!clearOfBags(current)) return "Daypack paused. Put down any stash bags";
    player = current;
    return nullptr;
}

bool standing(const Player& player) {
    const float v = vh::invoke<float>(speed, player.ped);
    return std::isfinite(v) && v >= 0.0f && v < 0.65f;
}

bool inventory(const Player& player, Inventory& out) {
    const auto& owner = player.owner.guid;
    const int inv = player.inventory;
    Record root{};
    if (!read(inv, owner, root) || root.type != character ||
        root.slot != (player.owner.actor == jason ? jasonSlot : luciaSlot)) return false;
    Inventory next{};
    bool foundLocker = false;
    for (uint32_t i = 0; i < root.children; ++i) {
        Record row{};
        if (!readChild(inv, owner, i, row)) return false;
        if (row.slot == bagContainerSlot && (row.children || row.type != bags || row.expired)) return false;
        if (row.type == locker) {
            if (foundLocker || row.children > 1024 || row.expired) return false;
            foundLocker = true;
            for (uint32_t k = 0; k < row.children; ++k) {
                Record gun{};
                if (!readChild(inv, row.guid, k, gun)) return false;
                const auto* item = findItem(gun.type);
                if (gun.slot != gunSlot || !item || item->limit || gun.expired) continue;
                if (gun.quantity != 1 || next.entry(gun.type, gun.guid)) return false;
                const bool onBody = vh::invoke<bool>(hasGun, player.ped, gun.type);
                next.stacks.push_back({gun.type, gun.guid, onBody ? 1u : 0u});
            }
        } else if (row.slot == pockets) {
            const auto* item = findItem(row.type);
            if (!item || !item->limit) continue;
            if (row.expired || row.quantity <= 0 || row.quantity > 10000 || row.children ||
                next.entry(row.type, row.guid)) return false;
            next.stacks.push_back({row.type, row.guid, static_cast<uint32_t>(row.quantity)});
        }
    }
    // Never interpret a partial or empty tree on a save transition as a successful removal.
    Record after{};
    if (!foundLocker || !read(inv, owner, after) || after.children != root.children) return false;
    out = std::move(next);
    return true;
}

SubmitResult submit(const Player& player, const Intent& intent) {
    const auto* item = findItem(intent.slot.id);
    if (!item || intent.direction == Direction::none) return SubmitResult::Refused;
    const bool put = intent.direction == Direction::put;
    if (item->limit) {
        if (!put) return returnSupply(player, item->id, false);
        if (!nativeExists(spend)) return SubmitResult::Unavailable;
        static Stamp tag{{}, 0x5C1D1191FBC36CF7ull, 0};
        alignas(16) Spend request{&tag, 0x518E5C1C, 0, 0xA20ABAC2, item->id, intent.source, 1, {}};
        vh::invoke<int>(spend, player.inventory, &request);
        return SubmitResult::Queued; // The inventory delta decides whether it worked.
    }
    if (!nativeExists(trunk)) return SubmitResult::Unavailable;
    // The engine can keep reading the list after returning from the call.
    static List lists[8]{};
    static unsigned cursor{};
    List& list = lists[cursor++ % 8];
    list = {};
    list.count = list.room = list.one = 1;
    list.stride = 8;
    list.entries[0] = {0, player.inventory, intent.slot.gun, put ? 1 : 2, 0, {}};
    list.pointers[0] = &list.entries[0];
    return vh::invoke<bool>(trunk, player.ped, Entity{}, &list) ? SubmitResult::Queued : SubmitResult::Refused;
}

} // namespace dp
