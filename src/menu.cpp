#include "menu.hpp"
#include <algorithm>
#include <cstdio>

namespace dp {

void Menu::configure(HMODULE module) {
    // Kerosene can register the menu before the ViceHook script gets its first tick.
    if (configured) return;
    storageReady = store.open(module, config);
    savedStyle = config.style;
    for (int i = 0; i < 3; ++i) fittings[i].choose(i + 1);
    fittings[config.style.model-1] = config.style;
    visible = config.visible;
    configured = true;
}

void Menu::start(HMODULE module) {
    configure(module);
    ready = supported();
}

Style Menu::forModel(int model) const {
    auto next = fittings.at(model-1);
    next.animation = config.style.animation;
    return next;
}

void Menu::preview(const Style& style, uint64_t now) {
    if (style.model < 1 || style.model > 3) return;
    fittings[style.model-1] = style;
    // Neither preference changes the prop's attachment.
    config.style.animation = style.animation;
    if (style.straps != config.style.straps) {
        config.style.straps = style.straps;
        nextCheck = 0;
    }
    if (style == config.style && !fitFailed) return;
    if (style.model != config.style.model) swapAt = now + 300;
    config.style = style;
    fitDirty = true;
    fitFailed = false;
    nextCheck = nextSpawn = 0;
}

bool Menu::saveFit() {
    if (!storageReady || !store.saveStyle(config.style)) return false;
    savedStyle = config.style;
    return true;
}

const char* Menu::fitStatus() const {
    if (!visible) return "Hidden";
    if (fitFailed) return "Unavailable";
    if (!stable.ped.valid()) return "Paused";
    if (fitDirty || bag.checkingFit()) return "Updating";
    if (bag.rootFallback()) return bag.status();
    if (const auto label = straps.status()) return label;
    return bag.status();
}

void Menu::suspend() {
    motion.cancel(bag);
    straps.clear();
    bag.remove();
    stable = {};
    opened = waiting = settled = opening = false;
    fitFailed = false;
    nextCheck = clearSince = nextSpawn = 0;
    message.clear();
    pack = {};
    contents.stacks.clear();
    rows.clear();
}

void Menu::showBag(bool show) {
    visible = show;
    if (!show) {
        motion.cancel(bag);
        straps.clear();
        bag.remove();
    } else nextSpawn = 0;
}

void Menu::say(const std::string& text, uint64_t now) {
    if (now >= messageUntil || message != text) logLine(("[Daypack] " + text).c_str());
    message = text;
    messageUntil = now + 2600;
}

bool Menu::persist(const Pack& change, uint64_t now) {
    if (!store.save(change)) {
        opened = false;
        waiting = false;
        say("Daypack file locked. Check folder permissions", now);
        return false;
    }
    pack = change;
    return true;
}

void Menu::updateRows() {
    rows.clear();
    for (const auto& item : items) {
        if (page == Direction::take) {
            for (const auto& s : pack.slots) {
                if (s.id == item.id) { rows.push_back(s); break; }
            }
        } else if (item.limit) {
            if (contents.total(item.id)) rows.push_back({item.id, {}});
        } else if (!pack.count(item.id) && contents.copies(item.id) == 1) {
            for (const auto& s : contents.stacks)
                if (s.id == item.id && s.count) rows.push_back({s.id, s.guid});
        }
    }
    cursor = rows.empty() ? 0 : std::min(cursor, rows.size() - 1);
}

bool Menu::refresh(uint64_t now) {
    if (!inventory(stable, contents)) {
        opened = false;
        waiting = false;
        say("Inventory busy. Reopen Daypack in a moment", now);
        return false;
    }
    // A trunk can return a packed gun on its own. Release the matching reference,
    // but do not assume that a missing or ambiguous GUID means a withdrawal.
    if (!pending()) {
        auto updated = pack;
        bool changed = false;
        for (auto& s : updated.slots) {
            if (!s.gun.valid()) continue;
            const auto* gun = contents.entry(s.id, s.gun);
            if (gun && gun->count && contents.copies(s.id) == 1) {
                s = {};
                changed = true;
            }
        }
        if (changed) {
            if (!persist(updated, now)) return false;
            say("Already carried. Released the packed gun slot", now);
        }
    }
    nextScan = now + (pending() ? 100 : 600);
    updateRows();
    return true;
}

void Menu::resolve(uint64_t now, bool confirm) {
    const auto observation = observe(pack.pending, contents);
    // Verify a live change twice. After a reload or interruption the player
    // must confirm the observed result. Never replay a native request.
    const bool moved = observation == Observation::moved;
    const bool automatic = waiting && moved && settled;
    settled = moved;
    if (!automatic) {
        if (now < transferAt + 3000) return;
        waiting = false;
        if (!confirm || observation == Observation::uncertain) return;
    }
    Pack after = pack;
    const auto* item = findItem(after.pending.slot.id);
    const bool put = after.pending.direction == Direction::put;
    if (moved) {
        if (!after.apply()) return;
    } else {
        after.pending = {};
    }
    if (!persist(after, now)) return;
    waiting = settled = false;
    lastMove = now;
    if (moved) say(std::string(put ? "Packed  " : "Retrieved  ") + item->name, now);
    else say("Unchanged inventory. Transfer cancelled", now);
    updateRows();
}

void Menu::transfer(uint64_t now) {
    if (!standing(stable)) { say("Stand still to transfer", now); return; }
    if (autosaveRunning() == 1) { say("Autosave in progress. Try again shortly", now); return; }
    if (lastMove && now < lastMove + 450) return;
    const bool hadPending = pending();
    if (rows.empty() && !hadPending) return;
    const Slot choice = hadPending ? Slot{} : rows[cursor];
    if (!refresh(now)) return;
    if (hadPending) { resolve(now, true); return; }
    if (rows.empty() || !(choice == rows[cursor])) { say("Inventory changed. Choose again", now); return; }

    auto plan = pack;
    if (const char* reason = plan.prepare(contents, choice, page)) { say(reason, now); return; }
    if (findItem(choice.id)->limit && returnSupply(stable, choice.id, true) != SubmitResult::Ready) {
        say("Pocket transfers unavailable on this build", now);
        return;
    }
    if (!persist(plan, now)) return;

    // Check once more after durable I/O. The command cannot target a new
    // character, start during a pickup or spend a different stack.
    Player nowPlaying{};
    Inventory before;
    if (inspect(nowPlaying) || !(nowPlaying == stable) || !standing(stable) || autosaveRunning() == 1 ||
        !inventory(stable, before) || observe(pack.pending, before) != Observation::unchanged) {
        plan.pending = {};
        persist(plan, now);
        suspend();
        return;
    }
    const auto result = submit(stable, pack.pending);
    if (result == SubmitResult::Unavailable || result == SubmitResult::Refused) {
        plan.pending = {};
        if (persist(plan, now)) say("The game declined the transfer", now);
        return;
    }
    waiting = result == SubmitResult::Queued;
    settled = false;
    nextScan = now + 100;
    lastMove = transferAt = now;
}

void Menu::frame(uint64_t now, unsigned keys, bool otherMenu) {
    VhPad pad{};
    const bool combo = config.pad && getPadState(&pad) && (pad.buttons & config.pad) == config.pad;
    if (combo && !previousPad) keys |= toggle;
    previousPad = combo;
    if (otherMenu) {
        opened = opening = waiting = false;
        message.clear();
        keys = 0;
    }
    if (opening && (keys & (close | toggle))) {
        opening = false;
        message.clear();
        return;
    }
    const bool request = (keys & toggle) != 0 || (opening && now >= clearSince + 1500);
    if (!ready || !storageReady) {
        if (request) say(ready ? "Cannot open the Daypack folder" : "Daypack requires game build 1.0.2.1 and ViceHook", now);
        redraw(now);
        return;
    }

    if (opened || motion.active() || request || bag.checkingFit() || now >= nextCheck) {
        Player player{};
        const char* reason = inspect(player);
        if (reason) {
            if (opened || stable.ped.valid()) suspend();
            nextCheck = now + 250;
            if (request) say(reason, now);
            redraw(now);
            return;
        }
        if (!(stable == player)) {
            suspend();
            stable = player;
            clearSince = now;
        }
        nextCheck = now + (visible ? 100 : 400);
        const bool clear = now >= clearSince + 1500;
        if (otherMenu && motion.active()) motion.finish(player, bag, config.style);
        const bool finishingFit = visible && !fitDirty && bag.checkingFit();
        if (finishingFit && !bag.confirmFit(player,config.style)) {
            fitFailed = true;
            nextSpawn = now + 10000;
        }
        if (opened && ((keys & close) || request)) {
            opened = waiting = false;
            message.clear();
            motion.tick(player, bag, config.style, now, false);
            return;
        }
        // A first F10 press while waiting for clear slots can coincide with
        // the first spawn. Recheck the player after any streaming yield.
        if (visible && clear && !opened && !motion.active() && now >= nextSpawn && now >= swapAt &&
            (fitDirty || !bag.attached(player))) {
            nextSpawn = now + 10000;
            if (!bag.matches(config.style)) straps.clear();
            fitDirty = false;
            const bool attached = bag.update(player, config.style);
            if (!visible || !(player == stable) || (attached && !bag.matches(config.style))) bag.remove();
            fitFailed = !attached && !fitDirty;
            if (attached || fitDirty) nextSpawn = 0;
            if (request) {
                Player after{};
                if (inspect(after) || !(after == player)) { suspend(); return; }
            }
        }
        if (finishingFit && opened && !bag.checkingFit() && !fitFailed && !motion.active())
            motion.begin(player,bag,config.style,now);
        if (request) {
            opening = !clear;
            if (!clear) say("Checking bag slots...", now);
            else if (!standing(player)) say("Stand still to open Daypack", now);
            else if (!store.load(player.owner, pack)) say("Cannot verify pack file. No items changed", now);
            else {
                cursor = 0;
                message.clear();
                page = pack.used() ? Direction::take : Direction::put;
                opened = true;
                settled = waiting = false;
                if (pending()) transferAt = now;
                if (refresh(now) && visible) motion.begin(player, bag, config.style, now);
            }
            keys = 0; // the controller combo includes a navigation button
        }
        // Outfit pieces are worn only while the pack sits on the back.
        // Make all wardrobe calls on the script thread, never the fit editor.
        if (config.style.straps != Straps::builtIn && visible && clear && motion.onBack() &&
            !fitDirty && !fitFailed && bag.attached(player)) {
            if (!bag.checkingFit()) straps.update(player,config.style.straps,now);
        } else straps.clear();
    }

    if (opened) {
        if (keys & select) transfer(now);
        else if (now >= nextScan && refresh(now) && pending()) resolve(now, false);
        if (opened) {
            blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
            if (!pending()) {
                if (keys & tab) {
                    page = page == Direction::put ? Direction::take : Direction::put;
                    cursor = 0;
                    message.clear();
                    updateRows();
                } else if (!rows.empty() && (keys & (up | down))) {
                    cursor = (cursor + ((keys & up) ? rows.size() - 1 : 1)) % rows.size();
                    message.clear();
                }
            }
        }
    }
    motion.tick(stable, bag, config.style, now, opened);
    if (!motion.onBack()) straps.clear();
    redraw(now);
}

void Menu::redraw(uint64_t now) {
    constexpr uint32_t mint = 0x94F5CFFF, white = 0xF5F7F9FF, dim = 0xB6C5CEFF;
    const bool note = now < messageUntil && !message.empty();
    if (!opened) {
        if (note) {
            drawRect(.31f, .84f, .38f, .053f, 0x0F1E26EB);
            drawText(message.c_str(), .50f, .853f, .021f, white, 1);
        }
        return;
    }

    char line[128]{};
    drawRect(.047f, .151f, .323f, .557f, 0x0D181FF6);
    drawRect(.047f, .151f, .003f, .086f, mint);
    drawText("DAYPACK", .064f, .167f, .036f, white, 0);
    std::snprintf(line, sizeof line, "%s    %u / 8", stable.owner.actor == jason ? "JASON" : "LUCIA", pack.used());
    drawText(line, .352f, .177f, .021f, mint, 2);
    for (unsigned i = 0; i < capacity; ++i)
        drawRect(.064f + .0364f * i, .221f, .0332f, .006f, i < pack.used() ? mint : 0x40525FFF);
    const bool put = page == Direction::put;
    drawText("PACK", .128f, .251f, .021f, put ? mint : dim, 1);
    drawText("TAKE OUT", .286f, .251f, .021f, put ? dim : mint, 1);
    drawRect(put ? .06f : .214f, .284f, .143f, .003f, mint);
    if (pending()) {
        const auto& p = pack.pending;
        const auto outcome = observe(p, contents);
        std::snprintf(line, sizeof line, "%s  %s", p.direction == Direction::put ? "Packing" : "Retrieving", findItem(p.slot.id)->name);
        drawText(line, .065f, .345f, .024f, white, 0);
        std::snprintf(line, sizeof line, "On you    %u  >  %u", p.before, contents.total(p.slot.id));
        drawText(line, .065f, .399f, .021f, dim, 0);
        drawText(now < transferAt + 3000 ? "Checking inventory..." :
                 outcome == Observation::moved ? "Confirm the recorded move" :
                 outcome == Observation::unchanged ? "Confirm no change to cancel" : "Unexpected count. Transfers paused",
                 .065f, .463f, .021f, mint, 0);
    } else if (rows.empty()) {
        drawText(put ? "No supported items on you" : "Your pack is empty", .208f, .424f, .022f, dim, 1);
    } else {
        const size_t start = cursor < 6 ? 0 : cursor - 5;
        for (size_t i = start; i < std::min(start + 6, rows.size()); ++i) {
            const float y = .304f + .047f * static_cast<float>(i - start);
            const auto& item = *findItem(rows[i].id);
            if (i == cursor) drawRect(.058f, y, .300f, .043f, 0x27463FFF);
            drawText(item.name, .068f, y + .008f, .020f, i == cursor ? mint : white, 0);
            std::snprintf(line, sizeof line, "x%u", put ? contents.total(item.id) : pack.count(item.id));
            drawText(line, .346f, y + .008f, .019f, dim, 2);
        }
    }
    std::snprintf(line, sizeof line, "%s", put ? "Left or right to see packed items" : "Left or right to pack items");
    if (!rows.empty() && !pending()) {
        const auto& item = *findItem(rows[cursor].id);
        std::snprintf(line, sizeof line, "%zu/%zu     %u slot%s    On you %u    Packed %u",
                      cursor + 1, rows.size(), item.cost, item.cost == 1 ? "" : "s", contents.total(item.id), pack.count(item.id));
    }
    drawText(note ? message.c_str() : pending() ? "No items will be sent again" : line, .065f, .608f, .018f, note ? mint : dim, 0);
    drawRect(.047f, .65f, .323f, .058f, 0x192B34FF);
    drawText(pending() ? "Enter / A  Confirm       Back / B  Close" :
             "Left / Right  Tab     Enter / A  Move     Back / B  Close", .208f, .667f, .017f, white, 1);
}

} // namespace dp
