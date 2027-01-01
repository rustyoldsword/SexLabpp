# SexLab P++ Dwemer's Edition 1.0 (for SexLab P+ 2.19.0)

**New version numbers.** P++ used to borrow its number from SexLab P+ (2.19.5 ... 2.19.13). From here on it has its own,
starting at 1.0. **1.0 is newer than 2.19.13.** It is still made for SexLab P+ 2.19.0.

**OStim Anchor Align users: the patch in the installer is REQUIRED.** See "OStim Anchor Align" below.

A patch package for **SexLab P+ 2.19.0**. Each patch can be switched off in the SexLab P++ settings menu; with every switch off,
SexLab P+ runs its own stock code.

## Settings menu
The SexLab P++ settings live in **SKSE Menu Framework**, not in the SkyUI MCM. Open the framework window (its toggle key,
F1 by default) and pick the section **SexLab P++**. It has one page for each of the old MCM pages, in this order:
Scenes, Enjoyment, Matchmaker, Sound and voices, Stripping, Animations, Expressions, Hotkeys, Dwemer Patches,
Sex Diary (Sex Journal for a male player) and Maintenance.

- Every page has a search box over all settings (a hit names Page > Card > Row; click it to jump there), and,
  except on Animations, Sex Diary and Maintenance, a "Reset page" button that sets that page back to the defaults. Reset never touches your data (scene on/off states,
  voices, expressions, strip rules, statistics).
- Every setting keeps its name, range and place in `SKSE\SexLab\Settings.yaml`; hotkeys keep their key codes. An old save
  and an old Settings.yaml work unchanged.
- The Dwemer Patches page starts with the **Scene pult** card (the master switch, on by default) and a "Connected" line
  that lists the mods P++ works with (the old Integrations page).
- The pult has a "classic interface" button next to Collapse. It asks Yes/No, turns the pult off and gives you the stock
  SexLab P+ scene interface at once, in the running scene. To get the pult back: SKSE Menu Framework > SexLab P++ >
  Dwemer Patches > "Use the scene pult".
- The settings are not available while SexLab is still initialising (the first seconds of a new game); the pages say so.

**The SkyUI MCM hides itself.** When the menu is active, the SexLab entry disappears from the SkyUI (and MCM Unlocked)
list on every game load, also on a save made before this version. The script and quest behind it stay, so mods that read
`SexLab.Config` keep working. Without SKSE Menu Framework (or with a version that is too old) the menu is not registered
and the MCM stays in the list. If you remove SKSE Menu Framework later, the MCM comes back by itself a few seconds after
the next load of a save (SkyUI registers it again). If it does not, open the console and type
`setstage SKI_ConfigManagerInstance 1`.

Older P+ variants that ship their own `sslConfigMenu.pex` (SexLab Framework PPLUS V2.19.0, SexLabFrameworkAE, Patches
(Modular), Native Gender and Voice) bring the old MCM back if they are enabled above P++. Keep them below it or off.

The tables below describe the switches; they are on the **Dwemer Patches** page of the settings menu.

## Dwemer Patches page (switches)
| Switch | What it does |
|---|---|
| Petite Profiles | Short adult actors take part in scenes and get scenes and roles made for their height. Normal-height actors never take a short role |
| Heels Compensation | An actor standing on the feet keeps the heels; the heel lift is shared between a slightly smaller body, slightly slimmer legs and shorter knee and ankle joints, so the pelvis (sex) or the head (kissing) lands where the animation expects. Everyone else has the heel lift removed. Bent knees get corrective body morphs |
| Clothing tab | Clothing tab in the scene HUD, with strip/redress rules per clothing group |
| Devious Devices scene filter | Scenes are chosen by the devices each actor wears, using DD's own rules |
| Enjoyment fix | Keeps the fraction of every enjoyment tick, so actors with a small gain no longer get stuck below orgasm |
| TNG gender | Female-bodied actors with a TNG schlong are treated as male (or as futa, if you choose) |
| Voice sex sync | Voices follow the body sex, also for the player after RaceMenu |

Two more switches are on the Dwemer Patches page ("Stance guard" = `bPatchStanceGuard`, "Tilt guard" =
`bPatchTiltGuard`, also in `SKSE\SexLab\Settings.yaml`) and are on by default.
- Stance guard off: the weapon-state drift during a scene is not reverted (the log only notes the state change), a draw stuck without a ready
  graph after a scene is not resynced, and a weapon-draw block left after the scene is not lifted; the last two are
  only written to the log as warnings (`SexLabUtil.log`, lines that start with `Stance guard`).
- Tilt guard off: a body node left rotated after a scene is not straightened; only a warning is written to the log
  (line `Tilt guard off: ...`).

## Scene pult
Switch: "Use the scene pult" on the Dwemer Patches page (`bPatchScenePult`, on by default). Needs SKSE Menu Framework.

In every scene with the player a compact panel stays on screen (bottom left, in the active SKSE Menu Framework theme).
The game is never paused.

| Key / control | What it does |
|---|---|
| Right Alt (the stock "focus scene HUD" key) | Switches between the mouse and the camera; the scene keeps playing |
| `/` (the stock "toggle scene HUD" key) | Hides the scene UI and Skyrim's HUD; press again to bring both back |
| Enter (`iPultMenu`) or the Settings button | Opens the stock SexLab scene menu (with the pult off, Enter still opens it, like Right Alt) |
| Stage row | Stage arrows and a stage strip |
| Scene row | Previous scene, Browse, next scene |
| Speed row | 0.5x - 1.5x presets |
| Action row | Freeze (stops the animation and auto-advance), Mute SFX, Climax (selected partner), Alignment, Swap roles, free camera, End |
| Outfit row | Undress / Dress for him and for her (female and futa), Keep heels lock (on by default) |
| Footer | Size -/+ (also the menu slider "Pult size"), collapse to one line |

Browse: type to search by name, tag or author, or use `tag:`, `package:`, `plugin:`, `id:` and a leading `-` to exclude.
"Compatible" lists the scenes that fit the actors, "All" also shows the others greyed out. Sort by name, package or
recently played.

Liquid enjoyment vials replace the stock enjoyment bars, one per actor. Click a vial to pick the partner (gold rim),
drag to move them. The enjoyment minigame is off in pult scenes.

Optional pult hotkeys on the Dwemer Patches page (unassigned by default): Browse, Freeze, Speed up, Speed down, Climax.
A pult key that is also a stock hotkey stays the stock hotkey. In NPC scenes you control, the stock keys work as before.

Switch the pult off to get the stock SexLab P+ 2.19 scene HUD back.

## OStim Anchor Align
With [OStim Anchor Align](https://www.nexusmods.com/skyrimspecialedition/mods/200736) installed and its SexLab support on,
P++ DE switches to real heights by itself:

- Human scenes are no longer scaled to the animation. Every actor keeps their own height, and OStim Anchor Align lines up
  hips, mouths and hands. With Petite Profiles on, actors below `fPetiteMinScale` are still raised to it.
- Short adults get ordinary scenes, even without any Petite animation pack.
- Arms: OStim Anchor Align bends the arms so the hands reach a partner of another height. P++ keeps the arms steady while
  it does, also when a second mod (a hand or hip guard) moves them too. It works with any OStim Anchor Align version and
  changes none of its files. Switch: `SKSE\Plugins\SexLab.ini`, `[Integrations] bOAASteadyArms = 0`.
- **The patch in the installer is required** and made for OStim Anchor Align **0.13.24** only. P++ must win over OStim
  Anchor Align (MO2: below it in the left pane). Remove the old separate file "SexLab P++ Heights".
- Scenes made for a height difference (Petite, or with short roles) already fit, so they need no alignment. With the
  patch, OStim Anchor Align does nothing at all in them: P++ handles heights and heels, as without OStim Anchor Align.
  Without the patch it still moves hands and bodies there, and the actors can end up inside the furniture.
- When OStim Anchor Align updates, stay on 0.13.24 until there is a P++ for the new version, or run the P++ installer
  again and choose "I don't use it", so the old DLL does not overwrite the new one.
- The integration follows OStim Anchor Align's own settings at every scene start.
- Heels: P++ still decides whether the heel lift stays (standing) or goes (kneeling, lying, sitting). The body and leg
  fit on heels is left to OStim Anchor Align, unless its `bHeelAware` is 0.
- Scenes with creatures work as before.
- Recommended in `OStimAnchorAlign.ini`: `[General] bRestoreHeels = 0`. Lowering `fMinScale` in SexLab.ini is not
  needed here: short adults are allowed.
- To switch it off: `SKSE\Plugins\SexLab.ini`, `[Integrations] bOAAIntegration = 0`. The Connected line on the Dwemer
  Patches page of the settings menu shows whether it is active.
- For aligner authors: `float[] SexLabRegistry.GetPositionHeights(String asID, Actor[] akPositions)` returns the height
  each position is animated for (0 = the actor's own height). An SKSE plugin named "OStimAnchorAlign" that reads it
  sends message type `0x534C4831` to "SexLabUtil" after load. If it also sends `0x534C4832`, P++ answers -1 for every
  position of a scene it must leave alone.

## Women only: strap-on scenes
Two or more women also get scenes with a male role; SexLab equips a strap-on for whoever plays it. Dwemer Patches page:
"Strap-on scenes" (`bPatchStraponScenes`, on) and "Strap-on chance" (`iStraponSceneChance`, 15%). Browse shows both kinds.

## Toys
Dildos and other rigid toys held by an animation object count as vaginal or anal penetration when their tip is inside.
`SKSE\Plugins\SexLab.ini`, `[Interaction]`: `bPropPenetration`, `bPropOpening` (the toy opens the body; `fPropOpeningScale`,
`fPropGripScale` set how far).

## Sounds
SexLab plays the sound of what really happens: nothing while the actors only hug, a quiet kiss sound while they kiss
(`[Interaction] fKissSoundVolume`, 0 = off), and nothing where Procedural Penis Animations plays its own sounds
(`[Interaction] bMuteUnderPPA`; set it to 0 if you switched the sounds off in PPA).

## 3D CumFX
3D CumFX uses the left and right mouse buttons in the free camera and first person. P++ reads `3DCumFX.ini` and leaves
those keys to it, so one click no longer also counts as a SexLab enjoyment key.

## Dragonborn ReVoiced
With Dragonborn ReVoiced installed, an NPC who starts a conversation with you while you are in a SexLab scene could
leave your character unable to move after the scene (even after loading that save). When P++ finds Dragonborn
ReVoiced, NPCs cannot start a conversation with you during a scene; they greet you once it is over. Without Dragonborn
ReVoiced nothing changes. Switch: `[Integrations] bBlockDialogueInSceneWithDBReV` in SexLab.ini (on by default).

## Integrations list
Shown at the top of the Dwemer Patches page ("Connected", unfold it for all rows): the mods this build works with and
whether each is active, with details.

## Installation
Install SexLab P+ 2.19.0 first (and OStim Anchor Align 0.13.24, if you use it), then install this package with a mod
manager. On the page "OStim Anchor Align" choose what you have. Let P++ overwrite SexLab P+ and OStim Anchor Align.
Start a new game.

Requirements: SKSE, SexLab P+ 2.19.0, SKSE Menu Framework (scene HUD and the settings menu; without it the SkyUI MCM stays), RaceMenu (Heels Compensation and knee morphs),
XPMSSE (knee and ankle joints).
Optional: Devious Devices NG (scene filter), OStim Anchor Align 0.13.24 (real heights; its patch is in the installer). Recommended: Better Deformation with `NPC L Calf [LClf]` and
`NPC R Calf [RClf]` set to 1.0 in `BetterDeformation.json`, which keeps the front of a bent knee round.

## Changelog

### Version 1.0
**New version numbers.** Until now P++ borrowed its number from SexLab P+ (2.19.5, 2.19.13...), and nobody could tell which part was SexLab P+ and which was mine. From here on P++ has its own numbers, starting at **1.0**. **1.0 is newer than 2.19.13.** It is still made for SexLab P+ 2.19.0. If your mod manager calls it a downgrade, ignore that.

**OStim Anchor Align: the patch is now part of the installer**

- If you use OStim Anchor Align, the patch is **required**. The installer has a page for it and ticks it when it finds OStim Anchor Align.
- Made for OStim Anchor Align **0.13.24**. Update OStim Anchor Align first, then install P++ and let P++ win.
- The separate "SexLab P++ Heights" file is gone. Remove it if you still have it.
- OStim Anchor Align no longer touches scenes made for a height difference (Petite). They already fit, and its corrections pushed the actors out of place and into the furniture.

**Fixed**

- A scene started from first person with Automatic Free Camera on could end after about three seconds.
- After a scene the partner could stay standing inside your character.
- The pult and the enjoyment vials stay where you put them, in the next scene and after a restart.
- Sex sounds no longer play while the actors only kiss or hug. Kisses have their own quiet sound, oral scenes sound like oral, and moans stay soft in gentle stages.
- "Player Must Orgasm" no longer repeats a scene forever when the player can't control it.

**New**

- **Strap-on scenes for women.** Two or more women also get scenes with a male role, played with a strap-on. 15% of scenes by default: Dwemer Patches, "Strap-on chance".
- **Toys count.** Dildos and other toys from animation packs are recognised as penetration and raise enjoyment.
- **Procedural Penis Animations (PPA):** where PPA plays its own sounds, SexLab stays quiet. Switch: [Interaction] bMuteUnderPPA in SexLab.ini.
- **Better beds and furniture.** Beds are recognised in every game language, more furniture is supported, blocked or occupied furniture is skipped, and walls are found properly.
- **Watch-only mode.** When another mod holds your character captive, you still see the pult, the vials and the free camera. Only the buttons that steer the scene are off.

**From SexLab P+ 2.19.0-dev.5 and its pull requests**

- QuickStart with a victim counts as non-consensual, like StartSex.
- The mouth returns to the right shape after lip sync, and it is left alone when expressions are off.
- The target key picks the nearest actor of a running scene when nobody is under the crosshair.
- The cum event for other mods is sent even when SexLab's own overlays are off.
- Four more pubic hair factions of SOS are recognised.

Install over SexLab P+ 2.19.0 and let it overwrite. Start a new game.

### Before 1.0 (the old 2.19.x numbers)

- **2.19.13**: heels taken off in the middle of a stage, steady arms with OStim Anchor Align.
- **2.19.12**: settings menu in SKSE Menu Framework, classic interface button, Dragonborn ReVoiced guard.
- **2.19.11**: scene pult, OStim Anchor Align integration.
- **2.19.10**: male Petite scenes, voices you chose are kept, CumFx fixes.
- **2.19.9**: creature roles in Petite scenes.
- **2.19.8**: Drench and Afterglow 2.0 in the list of connected mods.
- **2.19.7**: safer settings files, height recognition by race.
- **2.19.6**: knee morphs, heel and head alignment by stage.
- **2.19.5**: height measured against the race, heel lift shared with the legs.
- **2.19.4**: TNG gender, voice sex sync, stance and tilt guards, fixes from dev.1.
- **2.19.1** and **2.19.0**: first releases.
