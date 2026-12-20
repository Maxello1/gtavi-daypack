# Rucksack playback in Daypack 0.1.6

Choose **Kerosene → Addons → Daypack → Backpack fit → Rucksack**. Select **Steady carry**, **Reset fit** and **Straps → On bag**. Stand still on foot, press **F10**, wait five seconds, close and wait for the return. Repeat with **Outfit WS05**. No item transfer is needed.

## Back placement

The player rucksack is `prop_am_con_bag_player_rucksack_01a`. Its resting strap loops face local −Y. Root turns this model 180° and adds the editor’s +1° yaw correction. The pivot sits 12 cm behind the player and 46.5 cm above Jason’s root or 42.5 cm above Lucia’s. Walking, turning and switching models cannot recalibrate these values. The previous automatic mount could change between a spine bone and Root as the pose changed.

Each model retains its own preview adjustments until unload. **Save fit** persists only the selected model and its settings. The old automatic rucksack mount migrates to Root. Previous custom adjustments can still affect placement. Use **Reset fit** followed by **Save fit** to start over.

## Clothing options

The following names come from `packs.rpf` on build 1.0.2.1. The game expects a clothing item key for each piece. A drawable name alone is insufficient to equip it on a player.

| Character | Drawable | Daypack support |
| --- | --- | --- |
| Jason | `bagstrapbackpack_mb1_000_regular_ws05_full` | Outfit WS05 tries kit `016E474B` |
| Lucia | `bagstrapbackpack_fb1_000_regular_ws05_full` | Outfit WS05 tries kit `67CEEB4C` |
| Jason | `backpackhiking_mr1_000_regular_ws01_full` | No matching player kit verified |
| Lucia | `backpacksling_fr1_000_small_ws01_full` | No matching player kit verified |

**Outfit regular** tries the multi-state strap kits `EAAB6B3D` and `C8E21801` respectively. The [Kerosene clothing loader](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/src/metaped.cpp) is the reference for loading one accessory. The prop keeps its existing loops, so overlapping straps are possible. Both clothing options need in-game testing. The full hiking and sling drawables are absent from Daypack’s model list.

| Preview | Meaning |
| --- | --- |
| On root / On bone | The prop is attached at the selected mount. |
| Root fallback | The selected bone could not be used. |
| Loading straps | Waiting for the game to load or confirm the accessory. |
| Outfit straps | The requested item is present on the character. Check the fit visually. |
| Straps occupied | A bag or straps already occupy the outfit. Daypack leaves them alone. |
| Bag straps only | The accessory could not be loaded or verified. The prop still works. |

The default **On bag** leaves outfits alone. The extra layer is temporary while the pack is on the back. Daypack checks the character and the specific clothing record before taking its own piece off. If a wardrobe change replaces it, Daypack leaves the replacement in place.

## Playback sequence

These are clip names and durations listed by [SixNG](https://github.com/holdmysocks/SixNG/releases/tag/v0.53.1) for Xbox Series build 1.0.2.1. Both dictionaries begin with `gameplay@interaction_prop@carry@med_rucksack@default@`.

| Action | Dictionary suffix | Character | Rucksack | Duration |
| --- | --- | --- | --- | --- |
| Move the pack off the back | `back` | `trans_to_underarm_lh` | `trans_to_underarm_lh_rucksack` | 4.60 s |
| Hold under the left arm | `underarm@lh` | `grip` | `grip_rucksack` | 5.00 s per loop |
| Put it back with both hands | `underarm@lh` | `trans_to_back_2h` | `trans_to_back_2h_rucksack` | 3.30 s |

**Steady carry** uses only the character column. Daypack detaches the prop once and controls its position and rotation until the return. The path follows player turns even while browsing. Identical world poses issue no new position or rotation writes. The pack reattaches to the selected mount after the return. A stash pickup removes the cosmetic.

**Bag only** follows that path without loading any clips. **Native pair (test)** also uses the rucksack column. The object track can twist the bag. **Off** disables motion. The hold is a carry pose. No unzip or rummaging animation plays.

## Story references

- [Dealer’s Choice](https://six.mics.dev/missions/clb-deal) uses mission code `CLB_DEAL`. Jason [wears a red BIGNESS pack](https://allthings.how/gta-6-dealers-choice-walkthrough/), [hands it over and retrieves it from a car](https://theleonida.com/guides/gta-6-dealers-choice-walkthrough). In the local story scene catalog, `ig6_buy_goods` lists seven characters and `ig12_sell_goods` lists six. The one-character `ig15_pickup_money_from_car_rs1` identifies Jason. It is a useful pickup reference but depends on the car context. The exact mission preset is unconfirmed.
- [Delivery Method](https://allthings.how/gta-6-delivery-method-walkthrough/) puts the Hotbox delivery bag on Jason's back. It is a courier rig.
- [Heavy Lifting](https://www.videogameschronicle.com/guide/gta-6-heavy-lifting-walkthrough/) has Lucia search a backpack inside a locker. The separate `bil_red@ig18_player_loot_backpack` scene from [Caught Slipping](https://www.leonidapedia.wiki/missions/caught-slipping) lists [Lucia's character model](https://kerosene.gg/research/peds/jason-and-lucia/) in both records. These are leads for a future search interaction.

Daypack starts no mission or story scene. It uses [ViceHook's scripted animation layout](https://github.com/0x000NULL/vicehook/blob/v0.20.0/menu/pages/animations.cpp#L25-L45) and [stops clips by dictionary and name](https://hexm.net/gta6-nativedb/task/stop_anim_task/). The game supplies the assets. The package contains no game files.

## Test notes

- Look from behind and from the side. Check the straps, the left arm, where the bag sits while browsing and whether the saved fit returns.
- Check `mods/ViceHook.log` for `[Daypack] Character and steady carry playing`. This confirms that the character clip reported playback. A missing clip or a load timeout should leave storage usable. If alignment is wrong, include the model, attachment, offsets, character, outfit and a side view.
- Try closing early, reopening during the return, starting to walk, and picking up a stash bag. The menu releases input immediately on close. If stationary, the transition can finish. Picking up another bag must leave both real slots available.
- Offline checks sample opening and return every 20 ms on two simulated rigs. They check strap orientation, the two root heights, model swaps, yaw wraparound, movement continuity, a simplified torso boundary, fallback mounts and item transfers during playback. These checks cannot verify how an outfit, strap or hand looks in-game.
