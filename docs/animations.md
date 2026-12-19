# Rucksack playback in Daypack 0.1.4

Use **Kerosene → Addons → Daypack → Backpack fit**. Select **Rucksack** and **Character + bag**, then choose **Save fit**. On foot with both stash bags put away, stand still, open Daypack with **F10**, wait five seconds and close it. The entire test works without moving an item.

## What changed

The earlier build rotated the bag 166 degrees along a fixed curve while the player ran unrelated gestures. The low backpack idle produced folded arms in testing. The hand-to-shoulder clip lasts about 5.87 seconds, but Daypack allowed only 0.95 seconds for it. The first spine fit also put a pack sideways. The two spine presets now include a quarter-turn correction. Check the roll if you previously adjusted it to compensate.

The player rucksack uses `prop_am_con_bag_player_rucksack_01a`. Its carry animations have matching character and object clips. The object tracks in these pairs address 129 bones. The older low backpack interaction uses 14. For this test the paired sequence is limited to **Rucksack**. The two casual packs remain available with a static fit. An existing model choice in `Daypack.ini` takes precedence over the new default.

## Playback sequence

These are clip names and durations listed by [SixNG](https://github.com/holdmysocks/SixNG/releases/tag/v0.53.1) for Xbox Series build 1.0.2.1. Both dictionaries begin with `gameplay@interaction_prop@carry@med_rucksack@default@`.

| Action | Dictionary suffix | Character | Rucksack | Duration |
| --- | --- | --- | --- | --- |
| Move the pack off the back | `back` | `trans_to_underarm_lh` | `trans_to_underarm_lh_rucksack` | 4.60 s |
| Hold under the left arm | `underarm@lh` | `grip` | `grip_rucksack` | 5.00 s per loop |
| Put it back with both hands | `underarm@lh` | `trans_to_back_2h` | `trans_to_back_2h_rucksack` | 3.30 s |

Daypack requests both dictionaries without delaying inventory input. It temporarily aligns the cosmetic to the player root, submits the pair in one script tick and uses the game clock for the transition. The shared origin is a working assumption. The game still needs to confirm how the tracks line up with the actual rig. Daypack restores the selected bone and fit after playback.

**Bag only** isolates the prop track. **Off** disables both tracks. Neither tab changes nor transfers play a separate reach. The hold is a carry pose. No unzip or rummaging animation is implied.

## Story references

- [Dealer’s Choice](https://six.mics.dev/missions/clb-deal) uses mission code `CLB_DEAL`. Jason [wears a red BIGNESS pack](https://allthings.how/gta-6-dealers-choice-walkthrough/), [hands it over and retrieves it from a car](https://theleonida.com/guides/gta-6-dealers-choice-walkthrough). In the local story scene catalog, `ig6_buy_goods` lists seven characters and `ig12_sell_goods` lists six. The one-character `ig15_pickup_money_from_car_rs1` identifies Jason. It is a useful pickup reference but depends on the car context. The precise red model and colour variant are unconfirmed.
- [Delivery Method](https://allthings.how/gta-6-delivery-method-walkthrough/) puts the Hotbox delivery bag on Jason's back. It is a courier rig.
- [Heavy Lifting](https://www.videogameschronicle.com/guide/gta-6-heavy-lifting-walkthrough/) has Lucia search a backpack inside a locker. The separate `bil_red@ig18_player_loot_backpack` scene from [Caught Slipping](https://www.leonidapedia.wiki/missions/caught-slipping) lists [Lucia's character model](https://kerosene.gg/research/peds/jason-and-lucia/) in both records. These are leads for a future search interaction.

Daypack starts no mission or story scene. It uses [ViceHook's scripted animation layout](https://github.com/0x000NULL/vicehook/blob/v0.20.0/menu/pages/animations.cpp#L25-L45) and [stops clips by dictionary and name](https://hexm.net/gta6-nativedb/task/stop_anim_task/). The game supplies the assets. The package contains no game files.

## Test notes

- Look from behind and from the side. Check the straps, the left arm, where the bag sits while browsing and whether the saved fit returns.
- Check `mods/ViceHook.log` for `[Daypack] Rucksack opening confirmed on character and bag`. This indicates that both tracks reported playback. A missing clip or a load timeout should leave storage usable. If alignment is wrong, include the model, attachment, offsets, character, outfit and a side view.
- Try closing early, reopening during the return, starting to walk, and picking up a stash bag. The menu releases input immediately on close. If stationary, the paired transition can finish. Picking up another bag must leave both real slots available.
- Offline tests cover clip selection, frame timing, restoration, interrupted pickup, missing tracks, inventory counts, both player identities and plugin cleanup. They cannot verify visible motion or the final model fit.
