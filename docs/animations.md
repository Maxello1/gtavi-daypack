# Rucksack playback in Daypack 0.1.5

Use **Kerosene → Addons → Daypack → Backpack fit**. Select **Rucksack** and **Character + bag**, then choose **Reset fit** and **Save fit**. On foot with both stash bags put away, stand still, open Daypack with **F10**, wait five seconds and close it. The entire test works without moving an item.

## Shoulder fit

The player rucksack is `prop_am_con_bag_player_rucksack_01a`. Its resting strap loops face local −Y. The old mount faced them away from the torso. Daypack now turns the player rucksack 180° and leaves the two casual models alone. The free-roam prop uses its normal finish. This build does not select the red mission colour.

**Auto fit** measures both upper arms and the spine, then converts the fitted position and rotation into the attachment bone’s local coordinates. The pack follows the torso while walking. Both characters use the same editor adjustments, with a shallower base fit for Lucia. This is a fixed strap shape. The straps do not stretch around jackets.

| Preview | Meaning |
| --- | --- |
| Shoulders | Shoulder measurements and a working spine mount |
| Shoulders (root) | Measurements available, fixed mount because the spine socket could not be used |
| Root fallback | Missing or invalid measurements, estimated height for the current character |
| On root | Fixed mount selected manually |

Start at **Right 0, Forward −12, Up 0** with **Pitch, Roll and Yaw at zero**. A previously saved, unadjusted 0.1.4 rucksack preset updates on load. Use **Reset fit** to remove custom offsets or a manual flip. Select **Save fit** to keep the reset.

## Playback sequence

These are clip names and durations listed by [SixNG](https://github.com/holdmysocks/SixNG/releases/tag/v0.53.1) for Xbox Series build 1.0.2.1. Both dictionaries begin with `gameplay@interaction_prop@carry@med_rucksack@default@`.

| Action | Dictionary suffix | Character | Rucksack | Duration |
| --- | --- | --- | --- | --- |
| Move the pack off the back | `back` | `trans_to_underarm_lh` | `trans_to_underarm_lh_rucksack` | 4.60 s |
| Hold under the left arm | `underarm@lh` | `grip` | `grip_rucksack` | 5.00 s per loop |
| Put it back with both hands | `underarm@lh` | `trans_to_back_2h` | `trans_to_back_2h_rucksack` | 3.30 s |

Daypack requests both dictionaries without delaying input. The previous build placed the prop at the character origin while the clips played. The engine can report successful playback while an attached bag stays at belt level. The new mount starts at shoulder height and moves the top of the pack around the left side in time with the paired clips. A fixed underarm mount avoids repeated detachments while browsing. The return lifts it back onto the torso. Daypack restores the selected bone and fit on completion or interruption.

**Bag only** isolates the prop track. **Off** disables both tracks. Neither tab changes nor transfers play a separate reach. The hold is a carry pose. No unzip or rummaging animation is implied.

## Story references

- [Dealer’s Choice](https://six.mics.dev/missions/clb-deal) uses mission code `CLB_DEAL`. Jason [wears a red BIGNESS pack](https://allthings.how/gta-6-dealers-choice-walkthrough/), [hands it over and retrieves it from a car](https://theleonida.com/guides/gta-6-dealers-choice-walkthrough). In the local story scene catalog, `ig6_buy_goods` lists seven characters and `ig12_sell_goods` lists six. The one-character `ig15_pickup_money_from_car_rs1` identifies Jason. It is a useful pickup reference but depends on the car context. The exact mission preset is unconfirmed.
- [Delivery Method](https://allthings.how/gta-6-delivery-method-walkthrough/) puts the Hotbox delivery bag on Jason's back. It is a courier rig.
- [Heavy Lifting](https://www.videogameschronicle.com/guide/gta-6-heavy-lifting-walkthrough/) has Lucia search a backpack inside a locker. The separate `bil_red@ig18_player_loot_backpack` scene from [Caught Slipping](https://www.leonidapedia.wiki/missions/caught-slipping) lists [Lucia's character model](https://kerosene.gg/research/peds/jason-and-lucia/) in both records. These are leads for a future search interaction.

Daypack starts no mission or story scene. It uses [ViceHook's scripted animation layout](https://github.com/0x000NULL/vicehook/blob/v0.20.0/menu/pages/animations.cpp#L25-L45) and [stops clips by dictionary and name](https://hexm.net/gta6-nativedb/task/stop_anim_task/). The game supplies the assets. The package contains no game files.

## Test notes

- Look from behind and from the side. Check the straps, the left arm, where the bag sits while browsing and whether the saved fit returns.
- Check `mods/ViceHook.log` for `[Daypack] Rucksack opening confirmed on character and bag`. This indicates that both tracks reported playback. A missing clip or a load timeout should leave storage usable. If alignment is wrong, include the model, attachment, offsets, character, outfit and a side view.
- Try closing early, reopening during the return, starting to walk, and picking up a stash bag. The menu releases input immediately on close. If stationary, the paired transition can finish. Picking up another bag must leave both real slots available.
- Offline checks sample opening and return every 20 ms on two simulated rigs. They check strap orientation, shoulder height, movement continuity, a simplified torso boundary, fallback mounts and item transfers during playback. These checks cannot verify how an outfit, strap or hand looks in-game.
