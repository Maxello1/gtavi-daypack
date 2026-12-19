# Backpack animations in Daypack 0.1.3

With the backpack visible, stand on foot and press **F10** or **View + D-pad Up**. Switch tabs once, then close. This exercises the full interaction without transferring anything. Choosing **Bag only** in **Kerosene → Addons → Daypack → Backpack fit → Animations** keeps the path and leaves the character alone. Use **Save fit** to keep your preference.

## How it moves

The existing cosmetic follows a 900 ms curve around the left elbow. The start position comes from the back attachment. The end position leaves room in front of the torso, with a little extra depth for the rucksack. During the search loop, a plausible left hand position makes small corrections to the grip. Switching tabs or completing a transfer triggers a short reach and a dip of the pack. Closing reverses the path and restores the selected bone and fit. The object stays rigid, so its zipper and straps do not deform.

## Character clips

The game supplies the animations at runtime. The names and identifiers below come from the [GTA VI NativeDB animation index for build 1.0.2.1](https://github.com/OnlyMoisties/gta6-native-db/blob/82a6c32c5fa9bb39e67dfa47c2b1237f1292a91b/names/anims.tsv). All three dictionaries start with `gameplay@interaction_prop@`.

| Gesture | Dictionary suffix | Clip |
| --- | --- | --- |
| Open | `ambient@misc@backpack@low` | `enter_lf` |
| Browse | `ambient@misc@backpack@low` | `base` |
| Reach | `looting@container@vertical@sml_item@stand@unarmed@pocket@rh@low` | `single_chain` |
| Return | `carry@med_rucksack@default@hand@lh` | `trans_to_shoulder_lh` |

The [ViceHook 0.20.0 animation example](https://github.com/0x000NULL/vicehook/blob/v0.20.0/menu/pages/animations.cpp#L25-L45) documents the settings block for scripted playback. Daypack requests the dictionaries on opening, checks readiness on subsequent frames and uses finite durations. It skips a clip that is already playing. It targets only the clips it started for cleanup and never clears all player tasks. No mission script, real carry slot or external animation files are needed.

## Verification

The offline host checks the script settings, prop positions, contact adjustment, early reversals, skipped clips, loading delays, tab changes and transfer counts. The tests exercise pickup interruptions, both character identities, lost attachments and plugin unload. The real game still needs a visual check for each model, especially on different outfits.

1. With **Character + bag**, watch from the side. Check the left elbow on opening and hand alignment at the front. Switch tabs without confirming an item. Then close and check the original fit.
2. Repeat with **Bag only** to isolate the prop path. Try **Off** to compare with the static fit. A hidden backpack skips both motions.
3. Reopen midway through closing and try a real stash pickup during a swing. Verify both stash slots still work, and that only one Daypack returns after both are empty.
4. If the character stays still, check the most recent `[Daypack]` messages in `mods/ViceHook.log`. A timeout means streaming failed. An unconfirmed clip means the game did not report the expected playback when queried. A confirmed playback still needs a visual check.

For placement while walking, compare **Root**, **Upper spine** and **Mid spine** in the fit editor. The spine options use [ViceHook's bone tag convention](https://github.com/0x000NULL/vicehook/blob/v0.20.0/sdk/inc/main.h#L269-L276). **Root fallback** indicates the requested bone was unavailable.

The [animation dictionary list](https://github.com/DurtyFree/gta-vi-data-dumps/blob/0c7751eb0e3a77bf7210c0adc2ef0124833d6d8b/animDicts.json) also names `scripted@story@bil_red@ig18_player_loot_backpack` from [Caught Slipping](https://www.leonidapedia.wiki/missions/caught-slipping). Its actor clip and scene requirements remain unverified. Daypack leaves it unused.
