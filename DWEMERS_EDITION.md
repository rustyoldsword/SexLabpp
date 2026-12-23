# SexLab P++ Dwemer's Edition 2.19.13 (for SexLab P+ 2.19.0)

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
- Scenes tagged Petite play with OStim Anchor Align 0.12.1 or newer: it leaves the heights in them alone
  (`sSkipHeightTags` in `OStimAnchorAlign.ini`) and P++ sizes the actors, as without OStim Anchor Align.
- Other scenes made for a height difference (positions scaled away from 1.0 by more than 0.05), and Petite scenes with an
  older OStim Anchor Align, need one that reads the position heights from P++ (`SexLabRegistry.GetPositionHeights`).
  Without it those scenes are not used: it would undo the difference they are animated for.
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
  sends message type `0x534C4831` to "SexLabUtil" after load.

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
Install SexLab P+ 2.19.0 first, then install this package with a mod manager and let it overwrite SexLab P+.
Start a new game.

Requirements: SKSE, SexLab P+ 2.19.0, SKSE Menu Framework (scene HUD and the settings menu; without it the SkyUI MCM stays), RaceMenu (Heels Compensation and knee morphs),
XPMSSE (knee and ankle joints).
Optional: Devious Devices NG (scene filter), OStim Anchor Align (real heights). Recommended: Better Deformation with `NPC L Calf [LClf]` and
`NPC R Calf [RClf]` set to 1.0 in `BetterDeformation.json`, which keeps the front of a bent knee round.

## Changelog
### 2.19.13

Fixed: heels
- Taking the heels off (or changing them) in the middle of a stage left the character sunk into the floor until the next stage, and the body could flicker at the start of a stage. P++ now sees the change and solves the fit again at once. The bug was in 2.19.11 and 2.19.12.
- The scene scale P++ sets is no longer wiped by its own heel check, with or without heels.

Fixed: arms with OStim Anchor Align
- When the actors have different heights, OStim Anchor Align bends the arms so the hands reach the partner. In some scenes the arms jumped or spun, most of all with a second mod that also moves the arms (hand or hip guards). P++ now keeps the arms steady around OStim Anchor Align: the hands still go where OStim Anchor Align puts them. This works with any OStim Anchor Align version and changes none of its files. Switch: `[Integrations] bOAASteadyArms` in SexLab.ini (on by default).
- The smooth heel transition no longer makes OStim Anchor Align give up on an actor's body for the rest of the session.

Changed: Petite scenes with OStim Anchor Align
- Scenes tagged Petite now also play with the stock OStim Anchor Align 0.12.1 or newer: it leaves the heights in them alone (`sSkipHeightTags` in OStimAnchorAlign.ini), so P++ sizes the actors itself, as without OStim Anchor Align. Other scenes made for a height difference still need an OStim Anchor Align that reads the position heights.

For mod authors
- While the StorageUtil int `SexLab.PlayerControlLock` (form None) is above 0, the player gets no control of her scene: no hotkeys, no stage control, auto advance. For mods that hold the player captive. Nothing changes when no mod sets it.

### 2.19.12

New: SexLab P++ settings menu (SKSE Menu Framework > SexLab P++)
- All SexLab settings move from the SkyUI MCM into SKSE Menu Framework: 11 pages (Scenes, Enjoyment, Matchmaker, Sound and voices, Stripping, Animations, Expressions, Hotkeys, Dwemer Patches, Sex Diary, Maintenance), a search box over every setting and a "Reset page" button.
- Settings keep their names and places in `SKSE\SexLab\Settings.yaml`, hotkeys keep their key codes: an old save and an old Settings.yaml work unchanged.
- The SkyUI MCM entry of SexLab hides itself while the menu is active. Without SKSE Menu Framework the MCM stays; if you remove the framework later, the MCM comes back on the next load.
- The old Integrations page is now the "Connected" line at the top of the Dwemer Patches page (unfold it for all rows). New rows: SKSE Menu Framework, PapyrusUtil, MfgFix NG, Procedural Penis Animations, The New Gentleman, XPMSSE and more.
- Stance guard and Tilt guard got their own switches on the Dwemer Patches page.

New: classic interface
- The pult has a "classic interface" button next to Collapse: Yes turns the pult off and gives you the stock SexLab P+ scene interface at once, in the running scene. To get the pult back: Dwemer Patches > "Use the scene pult".
- With the pult off, Enter still opens the stock scene menu, like Right Alt (not while the settings menu is open, and not when Enter is a stock SexLab key).

New: Dragonborn ReVoiced
- An NPC who started a conversation with you during a SexLab scene could leave your character unable to move after the scene, even after loading that save. With Dragonborn ReVoiced installed, NPCs can no longer start a conversation with you during a scene; they greet you once it is over. Without Dragonborn ReVoiced nothing changes. Switch: `[Integrations] bBlockDialogueInSceneWithDBReV` in SexLab.ini (on by default).

### 2.19.11

New: scene pult (settings menu: SKSE Menu Framework > SexLab P++ > Dwemer Patches > "Use the scene pult", on by default)
- A compact control panel stays on screen in every scene with the player, drawn with SKSE Menu Framework in its active theme. No Prisma UI needed, no scripts of other mods replaced.
- The game is never paused: Right Alt switches between the mouse and the camera while the scene keeps playing; `/` hides the scene UI together with Skyrim's HUD.
- Stage arrows and a stage strip; previous scene, Browse and next scene; speed presets 0.5x-1.5x; Freeze (stops the animation and auto-advance), Mute SFX, Climax, Alignment, Swap roles, free camera and End.
- Undress / Dress for the male and for the female/futa actors, and a Keep heels lock (on by default) that keeps high heels on through Undress, also in the Clothing tab.
- Browse: type to search by name, or use `tag:`, `package:`, `plugin:`, `id:` and `-` to exclude; Compatible / All scenes; sort by name, package or recently played; scene count.
- Liquid enjoyment vials, one per actor, replace the stock bars; click a vial to pick the partner, drag to move them.
- Size -/+ (also the settings menu's "Pult size"), collapse to one line, Enter opens the stock SexLab menu. Optional hotkeys for Browse, Freeze, Speed up/down and Climax (unassigned by default).
- With "game required on high enjoyment" on, the enjoyment game does not run in pult scenes (it lives in the stock bars), so the player's enjoyment is no longer held at 80 there; the raise key works as below 80.
- Switch it off to get the stock SexLab P+ 2.19 scene HUD back.

New: OStim Anchor Align integration
- With OStim Anchor Align installed and its SexLab support on, human scenes are no longer scaled: every actor keeps her own height and OStim Anchor Align lines up hips, mouths and hands. Short adults get ordinary scenes, even without Petite animation packs.
- Scenes made for a height difference (Petite, petite male smf/msmf/smsmf/smff, scaled roles) need an OStim Anchor Align that reads the position heights from P++ (new `SexLabRegistry.GetPositionHeights`). The current OStim Anchor Align 0.10.3 does not, so with it those scenes are not used.
- P++ still decides whether the heel lift stays (standing) or goes (kneeling, lying, sitting). Switch: `[Integrations] bOAAIntegration` in SexLab.ini; the Connected line on the Dwemer Patches page shows the state.
- The heel fit is solved again only when the shoes or the actor's scale change, and offsets other plugins write into the "NPC" node are no longer undone.

Fixed
- A save loaded after taking control of an NPC scene, or after a scene that never finished, no longer leaves the player or an NPC unable to move.
- Petite: mods that start a scene with their own list of untagged scenes for a petite and a normal-height actor no longer fail with "No primary scenes found"; SexLab looks through the library instead, as stock does.
- Petite: an actor raised to `fPetiteMinScale` is no longer shrunk again by the heel fit; actors between 0.85 and 0.88 play ordinary roles at their own height; a short actor gets an ordinary voice when no Petite voice is installed for her race.
- Voices: a voice chosen in the MCM keeps its mark while the NPC's plugin is missing for a session; clearing a voice lasts after a restart.
- Interactions: the mouth is found again on heads without a "Mouth" mesh (custom races), so oral, licking and kissing are detected there. A missing penis mesh is no longer searched for every second.
- Devious Devices: a chastity belt or closed suit allows every scene that needs no crotch (boobjob, footjob, kissing, spanking, lead-ins). A gentle scene is never swapped for a forced one.
- Afterglow 2.0: SexLab's invisible cum layers no longer take the overlay slots Afterglow paints into; swimming actors are no longer scanned every three seconds.
- Sex Diary (settings menu): "Reset statistics" works (it was never connected upstream). `NameAllInteractions` names the interaction types in their real order.
- Settings files: a deleted settings file stays deleted (it used to come back from its `.bak`); a damaged file is restored from its backup.
- CumFx: a config whose texture folder is not installed (the UBE config without UBE textures) is skipped quietly.
- 3D CumFX: SexLab's enjoyment keys leave the mouse buttons to 3D CumFX in the free camera and first person, so one click no longer does both.
- Scene UI: it can no longer be drawn while its scene is being freed (a possible crash at scene end or on a quick reset); hiding it no longer hides the pause menu or the console.
- With Heels Compensation or the stance guard switched off, nothing of theirs acts any more (the stance and tilt guards then only write to the log; switch off = stock).

### 2.19.10

- Fixed male Petite scenes not starting since 2.19.9 (for example Anubs Petite). Scenes tagged `shota` together with `smf`, `msmf`, `smsmf` or `smff` were read as two profiles at once and dropped. `shota` now only marks Petite voices.
- A voice chosen in the MCM, or set by another mod, is kept. The Petite voice filter and the player voice sync no longer replace it. Petite voices are still picked automatically by height.
- Ported from SexLab P+ 2.19.0-dev.2: actor statistics are kept when a save is loaded (upstream PR #88).
- Ported the CumFx fixes from dev.1 and dev.2 (upstream PRs #80-82): per-profile overlay areas for UBE, layers no longer stay on the body when a cum type moves to another slot, and the drying timer no longer jumps when the timescale changes. Afterglow 2.0 still hides SexLab's own overlays and paints its own.
- SexLab now only closes a mouth it opened itself, so lip-sync mods such as SLOVE keep working during scenes (upstream PR #89).

### 2.19.9

- Fixed creature race data being mistaken for a humanoid role flag. This could make Riekling and troll scenes skip available Petite animations and resize short adult actors.
- Recognize legacy Petite tag aliases in animation and voice metadata.

### 2.19.8
- MCM page "Integrations": new rows for Drench - Wet Skin Framework (the successor of WetFunction NG) and Afterglow 2.0.

### 2.19.7
- Restores short-adult recognition for actors whose rendered height is short because of their race, while retaining the race-relative height correction from 2.19.5.
- Adds fPetiteMinScale = 0.8 in [Animation]: short adult actors below this floor are raised to it for the scene. Other preserved-height actors keep their height. Existing age checks are unchanged.
- Removes the unused bDisableSceneScaling INI entry.
- Writes settings through temporary files with previous-version backups and recovery support, and serializes game-save write tasks.
- Keeps Wardrobe rules for plugins that are temporarily unavailable.
- Clears transient wardrobe/guard/weapon-block state when switching saves; periodically checks loaded actors outside scenes for leftover scene transforms and knee morphs.
- Recovers the player's stale draw block after three seconds outside a scene.

### 2.19.6
A big step for knees and alignment: scenes on heels, kneeling and squatting now look much better than before.

Heels and alignment:
- The heel lift is now shared between four small changes, each kept below the point where it shows: the whole body
  slightly smaller, the legs slightly slimmer, the knee and ankle joints slightly shorter (XPMSSE `CME` joints, spread
  over the skin blend). The soles stay exactly on the floor.
- What has to match the animation depends on the stage: the pelvis for sex, the head for kissing, both when a stage
  does both, half and half for hugging and other face-to-face stages. Kissing partners on different heels now meet at
  the mouth.
- `[Heels]` keys in `SexLab.ini`: `bHeelLegJoints`, `bHeelStageFocus`, `fHeelTol*`, `fHeelKneeBlend`,
  `fHeelAnkleBlend`, `fHeelMaxKneeShift`, `fHeelMaxAnkleShift`. `fHeelBodyMinFactor` is no longer used.

Knees:
- On a deeply bent knee (kneeling, squatting, sitting on the heels) the calf used to come through the thigh. Every
  scene actor now gets corrective body morphs by how far the knee is bent, the way real flesh gives way: a thinner calf
  back and a fuller lower thigh, with a second step for kneeling upright. UBE and CBBE 3BA sliders are both written; a
  body uses only the ones it has. The morphs are removed when the scene ends; animations are not changed.
- The amounts were tuned on the real UBE and 3BA bodies (their own meshes, skin weights and sliders) and checked in game.
  `[Knees]` keys in `SexLab.ini` (`bKneeMorph`, `fKneeMorph*`) change them.

Petite:
- One petite woman + one normal-height woman in Petite-tagged scenes without role marks (Billyy Petite Lesbian): the
  petite woman now takes her own role (the first position) instead of either role.

### 2.19.5
Petite:
- A short adult is now recognised by her height relative to her race, not by the rendered scale. A 0.8 NPC of a race
  that is 1.03 tall renders at 0.824 and used to count as normal height, so she got normal scenes and was stretched.
  `fPetiteAdultScale` in `SexLab.ini` is now 0.85 (was 0.8).
- One petite woman + one normal-height woman: scenes tagged `Petite` with two female roles that do not say which role is
  the petite one were all refused, so this pair had no scenes at all. Either woman may now take either role, and the
  petite one keeps her height. All other combinations keep the existing rules.

Heels Compensation:
- Standing on heels: the body is scaled down only to 0.95 at most and the thighs are shortened for the rest (feet keep
  their size), instead of shrinking the whole actor. If the thigh scale does not hold in an animation, that actor falls
  back to the old body-only fit. New `SexLab.ini` keys in `[Heels]`: `bHeelLegShortening`, `fHeelBodyMinFactor`,
  `fHeelMinLegScale`.
- An actor only slightly taller than the animation (for example 1.03) is now scaled to it; before, anything within 0.03
  was left as is.

### 2.19.4
New:
- TNG gender: female-bodied actors with a TNG schlong get male roles by default; an MCM switch lets them play futa
  roles instead. Manual gender overrides still win.
- Voice sex sync: voices follow the body sex, also for the player after RaceMenu. This replaces the separate Player
  Voice Sync plugin of earlier versions; remove `SLPP_PlayerVoiceSync.esp` if you still have it.
- Stance guard: after a scene the player's weapon or spell could stay "drawn" while the hands were lowered, which
  blocked attack, jump and draw. The weapon state and the animation are now kept in step during and after a scene.
- Tilt guard: an actor's skeleton could keep leaning after a scene. It is now straightened when the actor leaves the
  scene.
- Theme editor: the enjoyment bars can be placed on screen (`anchorX` / `anchorY`).

Fixed:
- Strip Editor: an item set back to default, and "Reset Strip Overrides", were lost after the game restarted (SexLab
  P+ wrote the old value back). Note that SexLab writes these settings to disk only when you save the game.
- Height roles: a normal-height actor no longer takes a petite role, so a normal actor is not resized in a short
  actor's scene. Unsupported height mixes no longer fall back to an unchecked scene.
- Scene horses can no longer be mounted while they are in a scene.

From SexLab P+ 2.19.0-dev.1 (crajjjj), ported:
- Creatures: interactions are detected in creature scenes again (action text over the enjoyment bar, enjoyment from
  the actual action).
- Handjob and footjob interactions were swapped between the scripts and the DLL; enjoyment factors read the old
  interaction order.
- Actors left half restored after loading a save made during a scene are freed.
- Actor collision and movement are locked in a different way during scenes.
- `SetPathing()` ignored its pathing flag.

Not ported from dev.1: the CumFx changes (Afterglow paints the cum overlays in this setup).

### 2.19.1
- The erection is reset again when a scene ends (`SOSFlaccid`, as in SexLab 1.66).

### 2.19.0
- First release.
