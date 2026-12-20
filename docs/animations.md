# Daypack 0.1.9 · Dealer’s Choice fit

Choose **Kerosene → Addons → Daypack → Backpack fit → Dealer’s Choice fit**. Stand still with both stash bags put away. Press **F10**, watch the left shoulder for five seconds, close the menu and wait for the return. You can try both tabs without moving any inventory. Use **Revert** to discard changes or **Save fit** to keep them.

## What the mission showed

In a local playthrough of Dealer’s Choice on game build 1.0.2.1, the pickup, walk, handoff and retrieval identified the following items. All references resolve inside the game.

| Observation | Daypack behavior |
| --- | --- |
| The bag attached to Jason and occupied a real carry slot. Its model was `prop_am_con_bag_player_rucksack_01a` (`57147A01FDD70491`). | Use the same model for a cosmetic prop. Leave both carry slots available. The model alone does not establish a color or material preset. |
| Jason gained strap item `905B7B49` in category `36F78B53` when the pack went on. It disappeared when the pack was hidden and at the handoff. | Try this strap item only while the pack is worn. Check the clothing record before removal. Leave pre-existing or replacement pieces alone. |
| The female strap kit `FFF96E64` has the same garment preset `4DD51016` in the clothing catalog. | Try it on Lucia. This pairing and the shared spine placement are unverified on her. |
| The bag tracked `SKEL_Spine4` (tag `384E`) closely on foot. | Resolve the bone on the current character. Use a fixed local position of (15.5, −13, 0) cm and angles of (0, −90, −176) degrees before user adjustments. |
| During the pickup from the car, the bag briefly tracked `PH_L_Hand` (tag `934D`). | Check hand position and orientation during the reach. Attach the prop to this socket only when they line up. |

The bone placement is an estimate. In a 238-sample on-foot recording, the top spine gave 2.22 cm position scatter and 2.12° rotation scatter. Root gave 5.93 cm and 10.2°. The final checkpoint before the handoff showed the same top spine placement within 4 mm of that recording’s average. The measurement excludes the handoff, the pickup and time in the car.

## Checking the attachment

In 0.1.8 the bag sat upright on Jason and reached his left hand twice. Both spine attempts had fallen back to **Root**. The pivot was correctly positioned, but the first pair of direction readings was −0.990 forward and −0.885 up. Interpreting the three sets of attachment angles as ZXY radians reproduces all six recorded readings.

Version 0.1.9 converts degrees to radians at the attachment call. The fit editor and saved settings still use degrees. The default Root fallback keeps the orientation seen in the 0.1.8 test. Its previous argument of 179 radians is equivalent to approximately 175.94°.

In the 0.1.9 playtest with Jason, the top spine check passed twice with a measured gap of 0.0 cm and both direction scores at 1.000. The game confirmed the shoulder straps and the handoff to the left hand. Lucia and other outfits still need testing.

Daypack measures the pivot and two directions on the attached object in the same frame as the bone. It compares them with the desired pose, checks the untrimmed pack against the character’s up and forward axes, and keeps the prop hidden during retries. The check stops after three conventions and uses Root on failure. No continuous adjustment runs while walking.

The clothing catalog links wardrobe kit `657CEB41` to this model, both strap items and red material preset `C8331A18`. The mission reported object tint index zero. Daypack uses the separate shoulder strap item. It does not equip the wardrobe bag, occupy a carry slot or apply the material preset to the loose prop. The bag can still be dark.

If an outfit change clears a confirmed strap record, Daypack waits 1.5 seconds and checks the slot again before trying to restore it. It leaves replacement items alone and stops if the outfit immediately rejects the straps again.

## Fit controls

**Top spine** uses the measured placement. The editor shows the forward distance and adjustments to height, lateral position and rotation. If the mount is missing or fails the check, **Root fallback** uses a height of 46.5 cm for Jason or 42.5 cm for Lucia, 12 cm behind the root with a yaw adjustment of −1°. **Reset fit** restores the selected model’s placement and keeps the motion and strap settings. The **Dealer’s Choice fit** action restores all four choices together.

**Outfit WS05** uses kits `016E474B` and `67CEEB4C`. **Outfit regular** uses `EAAB6B3D` and `C8E21801`. **On bag** leaves the outfit alone. The prop’s built-in loops remain visible, so some clothing can show overlapping straps. If the preview says **Straps occupied**, the outfit already has a bag or straps. **Bag straps only** means the game could not load or verify the extra piece. The optional clothing layer follows the [Kerosene clothing loader](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/src/metaped.cpp).

## Motion and limits

The recorder saw the game request carry configuration `F2ED335C`. It did not identify the individual mission clips. Daypack uses the following existing gameplay clips with [ViceHook’s scripted playback interface](https://github.com/0x000NULL/vicehook/blob/v0.20.0/menu/pages/animations.cpp#L25-L45). The dictionary prefix is `gameplay@interaction_prop@carry@med_rucksack@default@`.

| Action | Dictionary suffix | Character | Rucksack | Duration |
| --- | --- | --- | --- | --- |
| Move the pack off the back | `back` | `trans_to_underarm_lh` | `trans_to_underarm_lh_rucksack` | 4.60 s |
| Hold under the left arm | `underarm@lh` | `grip` | `grip_rucksack` | 5.00 s per loop |
| Put it back with both hands | `underarm@lh` | `trans_to_back_2h` | `trans_to_back_2h_rucksack` | 3.30 s |

**Hand carry** uses only the character clips. The pack stays on the back until the left hand approaches within 12 cm with matching orientation. If the reach misses, the motion stops and the menu stays usable. On return the prop switches back when it approaches the spine, with a timed fallback. Hand carry never writes the bag’s world rotation, runs a second prop track or starts a carry task. The older **Steady carry**, **Bag only** and **Native pair** modes remain available for comparison.

Cal’s apartment scene lists a different gaming backpack (`prop_am_cs_gamingbackpack_01a`) and a laptop. The recorder watched the player and did not capture Cal’s gestures. The scene catalog lists coordinated character and prop tracks. No separate rummaging loop was verified. Daypack starts no story scene and includes no game assets.

## What to verify

- Record a side and rear view while standing, walking, turning and opening storage. Check whether straps sit over both shoulders and whether the bag turns over. Try the same outfit with **On bag**.
- Look for `[Daypack] Spine fit ZXY rad` ending in `verified` in `mods/ViceHook.log`. The gap is in centimetres. The forward and up values should both be close to 1. A negative value indicates an axis pointing the wrong way.
- Look for `[Daypack] Rucksack attached to PH_L_Hand` in `mods/ViceHook.log`. A missed reach reports the closest distance if available. Attach these lines when reporting a problem.
- Close early, reopen during return, switch characters and pick up a real bag. The pack should disappear for the real pickup. The menu releases input immediately on close.
- The offline suite checks attachment requests, grip alignment, interrupted motion, inventory transfers and stash safety. A simulated hand cannot confirm how the gameplay clips look, whether the straps load or what color the bag will be.
