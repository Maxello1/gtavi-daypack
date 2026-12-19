# Backpack motion in story mode

Start with the fit. A pack attached to the torso can lean with the character's existing movement. An animation for taking it off or opening it is a separate task.

## What to try in Daypack 0.1.2

In **Kerosene → Addons → Daypack → Backpack fit**, compare **Root**, **Upper spine** and **Mid spine**. The two spine choices request `SKEL_SPINE3` and `SKEL_SPINE2` using [ViceHook's bone tag convention](https://github.com/0x000NULL/vicehook/blob/v0.20.0/sdk/inc/main.h#L269-L276). The original attachment stays the default. **Root fallback** means the game could not use the requested attachment. **On bone** confirms that the attachment call succeeded, and visual inspection is still needed to check the location.

With the same outfit and model, check the side view first. Adjust the depth until the pack touches the shirt, then walk, crouch and turn. Watch for a gap when the shoulders lean forward. Repeat with the other character. The two characters currently share one saved fit. A rigid object can follow one bone, so straps can still clip as shoulders move independently.

## Candidate animation dictionaries

[DurtyFree's animation dictionary list](https://github.com/DurtyFree/gta-vi-data-dumps/blob/0c7751eb0e3a77bf7210c0adc2ef0124833d6d8b/animDicts.json) contains 132 names matching `backpack` or `rucksack`. Of those, 118 are vehicle storage variants. The following entries are the most relevant to using a pack on foot. Their names describe possible uses. The list alone does not give the individual clips, timing, actor roles or required props.

| Use to investigate | Dictionary | What to check |
| --- | --- | --- |
| Wear a rucksack | `gameplay@interaction_prop@carry@med_rucksack@default@back` | Compare the native posture and prop alignment with a spine attachment. Avoid claiming a real carry slot. |
| Pick one up | `gameplay@interaction_prop@pickup@med_rucksack@default@stand@2h@back@ground` | Check whether the gesture starts at ground level and when the prop moves from hands to back. |
| Search a backpack | `scripted@story@bil_red@ig18_player_loot_backpack` | Look for a short reaching or rummaging section. The scene may assume a bag on a fixed surface. |
| Low backpack interaction | `gameplay@interaction_prop@ambient@misc@backpack@low` | Check if a short loop can work outside the story scene. |

The mission identifier `BIL_RED` belongs to [Caught Slipping](https://www.leonidapedia.wiki/missions/caught-slipping). The dictionary points to looting a backpack. It does not establish that the character wears one while walking. The general rucksack carry entry is the stronger lead for that.

## Playback and the first prototype

[Kerosene's animation notes](https://kerosene.gg/research/peds/animations-and-scenarios/) describe a scenario player. The scenario list examined for v0.14.0-alpha has no entry named backpack or rucksack. The game build lacks the usual `TASK_PLAY_ANIM` shortcut. A separate [VIper player](https://github.com/viper-mods/mod-paired-anim-player/blob/34c12d8f114dadedea9aa4c16bdf20c9d46b6ba1/src/lib.rs#L715-L731) builds structured arguments for scripted animation playback. That is a lead to test under [ViceHook](https://github.com/0x000NULL/vicehook/blob/v0.20.0/sdk/inc/natives.h#L6258). Playback of these specific clips in Daypack is unverified.

1. Find the clip names and timing events within the candidate dictionaries in the player's own game. Identify which tracks control the person and which control the bag. Check whether the pose depends on a mission prop or a fixed starting position.
2. On a spare save, test one short, stationary gesture on both characters. Keep the existing movement for walking. If a clip needs the pack in a hand, move the same cosmetic at the contact event and reattach it to the saved fit on exit. Never allocate a real stash bag or start mission logic.
3. Try the gesture once on opening or closing the menu. Load on demand, allow a short timeout and keep the regular menu usable if playback fails. The player's confirmation remains the only trigger for a transfer. An animation event must never move inventory.
4. Cancel the gesture on a stash pickup, entering a car, a cutscene, a character change, death or unloading. Release only Daypack's own animation and prop. Test both stash pickups in succession and wait for both slots to clear before showing the pack again.
