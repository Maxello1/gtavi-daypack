# Daypack

<p align="center"><img src="https://raw.githubusercontent.com/Maxello1/gtavi-daypack/v0.1.9/workshop/thumbnail.png" alt="Daypack · Wearable storage for GTA VI · Experimental alpha" width="740"></p>

**Take a trunk with you on foot.** Jason and Lucia each get eight slots in GTA VI story mode. Pack supplies and owned firearms, then take them out when you need them. The weapon wheel stays the same size.

**[Download Daypack v0.1.9](https://github.com/Maxello1/gtavi-daypack/releases/download/v0.1.9/Daypack-v0.1.9.zip)** · [Release notes and checksum](https://github.com/Maxello1/gtavi-daypack/releases/tag/v0.1.9) · [Report a bug](https://github.com/Maxello1/gtavi-daypack/issues/new)

**New in v0.1.9** · The rucksack follows your shoulders and swings under your left arm when you open storage. [Adjust the fit in Kerosene](#backpack-fit) or [choose an animation](#animations).

> **Experimental alpha for testing.** Use a spare save. Back up the story save and `mods/Daypack/` together. Restoring one without the other can lose or duplicate supplies.

## In game

<p align="center">
  <img src="https://raw.githubusercontent.com/Maxello1/gtavi-daypack/v0.1.9/docs/screenshots/rucksack-straps.png" width="27%" alt="Jason wearing the shoulder straps over a black shirt">
  <img src="https://raw.githubusercontent.com/Maxello1/gtavi-daypack/v0.1.9/docs/screenshots/rucksack-side.png" width="37%" alt="Side view of the rucksack resting against Jason’s back">
  <img src="https://raw.githubusercontent.com/Maxello1/gtavi-daypack/v0.1.9/docs/screenshots/rucksack-carry.png" width="31%" alt="Jason holding the rucksack under his left arm">
</p>

Jason wearing the **Root** fit and holding the pack under his left arm during testing. The new **Top spine** default follows his upper body as he moves.

<p align="center">
  <img src="https://raw.githubusercontent.com/Maxello1/gtavi-daypack/v0.1.9/docs/screenshots/jason-outdoors.png" width="19%" alt="Jason wearing the light backpack on foot">
  <img src="https://raw.githubusercontent.com/Maxello1/gtavi-daypack/v0.1.9/docs/screenshots/pack.png" width="38%" alt="Pack tab showing Jason's pockets with six of eight slots filled">
  <img src="https://raw.githubusercontent.com/Maxello1/gtavi-daypack/v0.1.9/docs/screenshots/take-out.png" width="38%" alt="Take Out tab with two handguns and four cigarettes in a full pack">
</p>

The full pack above holds four cigarettes, a Girardi ES9 and a Klose K17. That uses all eight slots. [Side view](https://github.com/Maxello1/gtavi-daypack/blob/v0.1.9/docs/screenshots/jason-side.png) · [Back view](https://github.com/Maxello1/gtavi-daypack/blob/v0.1.9/docs/screenshots/jason-back.png)

Some outfits can clip through the straps or leave a gap behind the pack. If the reach misses, the bag stays on your back and the menu still works.

## Install

1. Use GTA VI Xbox Series build **1.0.2.1** in offline story mode with [ViceHook](https://github.com/0x000NULL/vicehook/releases) on Windows x64. The successful playtest used VODKA 0.8.1, ViceHook 0.20.0 and Kerosene 0.14.0-alpha.
2. Close the game and copy `mods/Daypack.asi` from the ZIP into your existing `mods` folder. **Upgrading?** Replace only the ASI. Keep `mods/Daypack/` and `mods/Daypack.ini` if present. Never install anything from `build/sim`.
3. Load a test save as Jason or Lucia and stand still on foot with both stash bags put away. Press **F10** or **View + D-pad Up**. The first opening can take a moment while Daypack checks the bag slots.

If the backpack stays hidden, press F10 once and check `mods/ViceHook.log` for `[Daypack]` messages. They distinguish inventory and storage problems from model loading and attachment failures.

Daypack runs directly under ViceHook. [Kerosene](https://github.com/ACDevkit/Kerosene/releases/tag/v0.14.0-alpha) is optional. With [add-on API 1.3](https://kerosene.gg/docs/addons/), use **Addons → Daypack → Open Daypack** and close the Kerosene menu. There are also controls for the cosmetic and a second shortcut. Clean mode pauses Daypack. Turn Everything Off hides the backpack until you enable it again or reload.

## Controls

| Action | Keyboard | Xbox controller |
| --- | --- | --- |
| Open or close | F10 | View + D-pad Up |
| Switch between Pack and Take Out | Left / Right | D-pad Left / Right |
| Pick a row | Up / Down | D-pad Up / Down |
| Move one item or confirm a recovery | Enter | A |
| Close | Backspace or Escape | B |

A partially filled pack opens on **Take Out**. The list shows the quantity at the selected source. The footer shows how many slots each unit needs and what you have on each side. Wait for the confirmation before making another move.

### What fits

| Item | Slots per unit | Transfer |
| --- | --- | --- |
| Zombix, Adrenaline, Cigarettes, Macizo Cigar, Driip Vape | 1 | Store one unit from an existing pocket stack. Retrieve one when there is room. |
| Owned pistols and revolvers | 2 | Stow or retrieve one specific firearm. |
| Owned rifles, shotguns, SMGs and machine guns | 3 | Same trunk operation, with a larger slot cost. |

Daypack uses the game's normal trunk operation for [50 supported firearms](https://github.com/Maxello1/gtavi-daypack/blob/main/src/guns.inc). The game owns each gun throughout. The bag remembers its inventory ID and only offers guns you deliberately packed. If you take one out through a normal trunk, Daypack releases its slot the next time it sees that exact gun carried. Missing or ambiguous IDs stay protected. Daypack never gives weapons, selects a weapon, adds wheel slots or changes the wheel.

Supplies use a separate record on disk. A successful deposit removes one from your pockets. Retrieving it submits a one-unit request to the original character's pocket slot. A full destination leaves the item packed. Cash, loot, ammo, clothing, mission items and stash bags are outside this preview.

### What happens when you pick up a stash bag

The visible backpack is a separate, collision-disabled object. It uses no carried-bag slot. Daypack reads the carrier's child count and leaves the loot alone. On an item interaction, carried entity, first stash bag or uncertain bag state, Daypack closes, releases menu input and removes its own prop. A second pickup is left to the game. With the menu shut, the visual check normally runs every 100 ms. With the menu open, it runs every frame and before a move.

After both bags are gone, Daypack waits for 1.5 seconds of clear checks. It also checks again after the model loads. A missing model, entering a car or hiding the backpack does not erase the contents.

## Saves and recovery

- Daypack stores files under `mods/Daypack/`, separated by profile number, story character and character inventory GUID. The game controls its own story save. **Loading an older save does not roll back Daypack.** Restoring only one side can lose or duplicate supplies. Keep paired backups and choose a different profile for another playthrough.
- A move first writes its intent to disk, then asks the game to move one item. Two matching inventory reads confirm the expected change. Daypack skips new transfers during a reported autosave. It never writes directly to a story save.
- If a pickup, switch or reload interrupts a move, return to that same character, put down the bags and reopen Daypack. Wait three seconds and check the before and after counts. **Enter / A** confirms a matching movement or cancels an unchanged request. Daypack never automatically sends the original request again.
- An unexpected quantity, missing gun identity or damaged record blocks the affected action. Avoid changing that item while a transfer is pending. If you cannot reconcile the counts, restore a matched backup. A new empty pack can mean the game supplied a different inventory GUID.
- To uninstall, first retrieve the contents and save in game. Quit and remove `Daypack.asi`. Keep your data folder with the backup.

## Animations

1. In **Kerosene → Addons → Daypack → Backpack fit**, select **Dealer’s Choice fit**. This previews **Rucksack**, **Top spine**, **Dealer’s Choice** straps and **Hand carry**. Choose **Save fit** to keep it. A fresh install uses this preset. Previously saved settings still apply.
2. Stand still with both stash bags put away. Press **F10** and watch the left shoulder for five seconds. Browse either tab immediately. No transfer is needed.
3. Close the menu and wait for the return. Moving away interrupts the motion. If the reach misses the bag, it stays on the back and storage remains available.

| Mode | Daypack.ini | What moves |
| --- | --- | --- |
| Hand carry (default) | `Animations=4` | The rucksack follows the left hand when the reach lines up, then returns to the selected mount. |
| Off | `Animations=0` | The pack stays on the back. Storage works as usual. |
| Bag only | `Animations=1` | The bag follows a fixed path. |
| Steady carry | `Animations=2` | Plays character clips alongside the fixed path. Hand contact can drift. |
| Native pair (test) | `Animations=3` | Adds a separate prop animation. This can make the bag twist or jump. |

Backpacks A and B stay on the back in every mode. There is no separate rummaging gesture. [Clip details and testing notes](https://github.com/Maxello1/gtavi-daypack/blob/main/docs/animations.md)

## Backpack fit

Stand on foot and open **Kerosene → Addons → Daypack → Backpack fit**. If **Preview** says **Hidden**, go back one page and choose **Show / hide backpack**.

- Pick **Backpack A**, **Backpack B** or **Rucksack**. Pause briefly on each model to let it load. Each model keeps its own position, angles and attachment during this session.
- **Top spine** follows shoulder movement. On the rucksack, Daypack checks the bag’s actual position, facing and top edge before showing it. The preset uses Jason’s placement in Dealer’s Choice. **Upper spine** and **Mid spine** are lower mounts. **Root** has a fixed height. **Root fallback** means the selected bone was unavailable or the top spine check failed. With the default fit this uses a fixed height and −1° yaw.
- The top spine preset starts at **Right 0, Forward −13, Up 0 cm** with zero rotation adjustments. Increase Forward by 1 cm if the bag floats behind the shirt. Decrease it by 1 cm if the bag sinks into the shirt. Switching from this preset to **Root** gives **Forward −12 cm** and **Yaw −1°**.
- **Upgrading from 0.1.8 or earlier?** Pitch, Roll and Yaw now move in one-degree steps. If you saved large corrections for a flipped bag, try **Dealer’s Choice fit** before making new adjustments. Use **Revert** to return to your saved settings.
- **Straps → Dealer’s Choice** uses the strap item observed on Jason and a matching preset for Lucia. If changing clothes removes Daypack’s straps, it waits 1.5 seconds and tries again only if the slot stays empty. **Outfit WS05** and **Outfit regular** are alternatives. Choose **On bag** to leave clothing alone. The prop’s built-in loops may still overlap the straps.
- An asterisk marks unsaved changes. **Save fit** writes the current model, placement, straps and animation mode to `mods/Daypack.ini` for both characters. **Revert** restores the last saved appearance. **Reset fit** resets placement on the selected model. Choose **Save fit** to keep a reset.

## Settings

Defaults work without a settings file. To edit settings manually, open `mods/Daypack.ini` or, if missing, copy [Daypack.ini](https://github.com/Maxello1/gtavi-daypack/blob/main/Daypack.ini) or the packaged `docs/Daypack.ini` beside the ASI as `Daypack.ini`. Reload after editing. Use `ShowBackpack=0` for storage alone. Models 1 and 2 are static backpack props. Model 3 is the animated player rucksack. Adjust the offsets in centimetres and rotation in degrees, or try `Bone=0` for a root attachment.

`OpenKey` is a decimal Windows virtual-key code. `PadButtons` is a decimal XInput button mask. Set either to zero to disable that shortcut. `Profile` accepts 1 through 99.

## Build and check

Use Windows x64, Visual Studio's Desktop development with C++ tools and PowerShell. The SDK comes from [Kerosene v0.14.0-alpha](https://github.com/ACDevkit/Kerosene/tree/v0.14.0-alpha). The older v0.13.5-alpha SDK is also covered by the offline suite.

```powershell
git clone --depth 1 --branch v0.14.0-alpha https://github.com/ACDevkit/Kerosene.git ..\Kerosene
$env:KEROSENE_SDK = (Resolve-Path ..\Kerosene).Path
.\build.cmd test
.\package.ps1
```

`build.cmd` alone builds the ASI. `package.ps1` reruns the tests and verifies every file in the output ZIP under `dist`. No game, save, game assets or ViceHook runtime are included.

The tests cover all item definitions, stack changes, capacity, per-character isolation, full pockets, refused moves, locked and corrupt files, interruption, both stash pickups, cosmetic cleanup and character switches. The compiled ASI also runs in a simulated ViceHook host with keyboard, controller and optional Kerosene callbacks. The pocket return and optional clothing routines are build-specific. The simulations substitute game-side credit and outfit state. The ASI tests verify that both routines stop without a matching game image.

### Alpha testing

The v0.1.9 playtest confirmed the top spine fit, outfit straps and left-hand attachment on Jason. Earlier tests covered packing supplies and two pistols and retrieving the Girardi ES9. Feedback on Lucia, different outfits and pickup interruptions is especially useful.

1. Use a disposable save. Pack one Zombix, verify a single decrement, save, reload, withdraw it and verify the original total. Test a full pocket separately.
2. Pack one owned firearm. Verify the wheel loses it, retrieve it and check its attachments. Repeat using a real trunk for retrieval.
3. Wear Daypack, take a stash bag, then pick up a second. Check both loot totals, controls and bag visuals. Put down one and then the other. Only Daypack should return after the second is gone.
4. Repeat while opening Daypack and while switching characters. Check both outfits in a vehicle and on foot. Try a plugin reload with the backpack visible.
5. Try each model from the fit editor, then compare **Root** and **Upper spine** while walking and crouching. Check the preview status. Save, reload and verify that the same model and offsets return. Try **Revert** after changing one angle.
6. Try **Dealer’s Choice fit** from the side. Look for **On bone** or **Outfit straps** in Preview. Walk, turn and crouch, then stand still and press F10. Check the grip and the return to the back. Compare **Root** if the fit looks off. Switch between A, B and Rucksack, change shirts and try a real stash pickup during the return.

Please include your game layer, ViceHook and Kerosene versions, character, item, steps and expected versus actual counts in a [bug report](https://github.com/Maxello1/gtavi-daypack/issues/new). For fit issues, attach a side view and your outfit and model settings. For transfer errors, include just the relevant `[Daypack]` lines from `mods/ViceHook.log`.

## Credits

The inventory request and trunk layouts draw on [Deep Pockets](https://github.com/tv7/DeepPockets) and the pocket return routine adapts [Stash Bag](https://github.com/Maxello1/kerosene-stash-bag). The firearm catalog and optional integration come from [Kerosene](https://github.com/ACDevkit/Kerosene). The script, input, object and drawing interfaces use [ViceHook](https://github.com/0x000NULL/vicehook). See [third-party notices](https://github.com/Maxello1/gtavi-daypack/tree/main/notices).
