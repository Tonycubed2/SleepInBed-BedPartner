# Sleep In Bed SKSE - Bed Partner

A small SKSE patch for [Sleep In Bed SKSE](https://www.nexusmods.com/skyrimspecialedition/mods/189803) by Elzar125.
It does **not** replace that mod: it requires it, and only changes who lies down in your bed.

## What it does

With Sleep In Bed's **Followers share the player's bed** on, the original always gives the free side of your bed
to the nearest follower. This patch adds a choice:

| Choice | Who may share your bed |
|---|---|
| Any follower | every follower |
| Opposite sex | only followers whose sex is not your character's |
| Same sex | only followers of your character's sex |

When more than one follower qualifies, one is picked **at random** each time you lie down.
Followers who are not picked, or do not qualify, go to other free beds nearby exactly as before.
A spouse who shares your bed is not affected.

**Third person while in bed** (optional, off by default): while you lie in bed the camera stays in third person,
so you can look around the room. If anything switches it to first person, it is switched back and the log says when.

**Free camera in bed** (optional, off by default; not in VR): every time you lie down the camera comes loose after
about 1.5 s. The mouse turns it, the movement keys move it (at half the game's free-camera speed) without getting you
out of bed, and the **Jump** key gets you up. Not during an OStim scene (OStim uses its own camera); it is switched
off by itself when you get up. INI: `[Camera] bFreeCameraInBed`.

**Bed partner gets up a little later:** when you get up, your bed partner stays lying down for a random 2-5 s and
then gets up by herself, instead of both getting up in the very same moment. If you lie down again meanwhile, she stays.

**After sleeping** (both on by default = Sleep In Bed's normal behavior): "Put my gear back on" and
"Put followers' gear back on". Turn one off and that person stays as they are when they get up
(in sleepwear or undressed); Sleep In Bed still forgets the gear it took off, so the next bedtime works as usual.

**Menu key fix:** Sleep In Bed 1.4 claims its sleep key (by default the Wait key / controller Back button)
everywhere, so in unpaused inventory, magic or favorites menus that button opened the Wait menu instead of
switching menus. With this patch the key is only claimed when Sleep In Bed uses it (lying in bed, or a jail
sentence to serve, with no menu open); everywhere else the game's own handling applies.

**Eyes stay closed after sleeping (fixed):** Sleep In Bed 1.4 reopens the eyes once, at the moment the
sleeper starts getting up, and never checks again. If the eyes close again during the get-up animation they
stay closed until a reload. The patch watches you and the followers who slept while getting up and for 8 s
after standing; eyes still fully closed for longer than a blink are opened again (logged).

**Clear the room and close the door** (optional, off by default; like the old Go To Bed addon): when you lie
down indoors, the nearest ordinary door to your bed is taken as the room door. Other NPCs on your side of it walk
out, then another follower going to bed (never your bed partner, who goes straight to your bed) walks to the door,
closes it and goes to bed. With no such follower near the door, the door is closed for you. If the door is opened again while you are in bed, she gets up and closes it again. Everything is released
when you get up.

**Teammates who are not followers:** some mods flag an NPC as your teammate before they really follow you
(Vilja before her quest is accepted). A teammate who is not a member of the game's follower faction
(CurrentFollowerFaction) is ignored: never sent to bed, never chosen for your bed; with "Clear the room" they
leave the room like other NPCs. Once they become real followers, they count again. Extra names can be listed
in `sNotFollowers` (comma separated).

**Wait before dressing** (0 by default = Sleep In Bed's normal behavior): game minutes everyone stays in their
sleepwear after getting up before the gear goes back on. In combat it goes back on at once; anyone who dressed
themselves meanwhile is left as they are; loading a save dresses whoever is still waiting. INI: `[Dress] iRedressDelay`.

**Sleepwear: keep on** (all off by default = Sleep In Bed's normal behavior): in sleepwear mode Sleep In Bed
takes off everything that is not sleepwear. Tick the slots that should stay on (head, body, hands, forearms,
amulet, rings, feet, calves, shield, circlet, ears, mod slots 44-61). INI: `[Sleepwear] sKeepSlots` (slot numbers).

**Unequip weapons when sleeping clothed** (off by default = Sleep In Bed's normal behavior): with Sleep In Bed's
"stay dressed" choice nothing is taken off, weapons included. With this on, when you or a follower lie in bed with
clothes or armor on, weapons, shield and torch are taken off, and put back on when getting up (if re-equipping is
on). Undress and sleepwear already take weapons off by themselves. A save loaded while in bed forgets what was taken
off: equip it yourself. INI: `[Dress] bUnequipWeaponsDressed`.

**Followers stay in bed when you talk to them** (off by default = the game's normal behavior): beds with the
furniture flag "Must Exit to Talk" (most vanilla beds) make a sleeping NPC get up when you talk to her. With this on,
while you lie in bed the beds your followers lie in lose that flag, so they talk lying down; it is put back when you
get up. The flag belongs to the bed type, so meanwhile any NPC in the same kind of bed also talks lying down.
INI: `[Room] bStayInBedToTalk`.

**OStim scenes from bed** (always on, does nothing without OStim): a scene that starts while someone lies in bed
(for example OAfterSleep) makes them leave the bed, and Sleep In Bed would then put back all the gear it took off
(boots, gloves, weapons...). While that actor is in an OStim scene the gear stays off; it goes back on as usual once
the scene is over.

**Spooning** (each option greyed out in the menu, with the reason, when its mod is missing):
- *Spoon in double beds* (on by default): with [Double Bed Spooning - OAR](https://www.nexusmods.com/skyrimspecialedition/mods/118088)
  and the optional **Double Bed Spooning patch** (`SleepInBedPartner - Spooning.esp`, ESL, plus 3 replacement OAR configs),
  you and your bed partner get the same pose, picked at random each night from the ticked poses. That mod's own random
  rolls (separate for each sleeper, and also used for people sleeping alone) are replaced: only the two of you get a pose.
  The DAR version of Double Bed Spooning is not supported. INI: `[Spooning] bDoubleBeds`, `iPoses`.
- *Share single beds and bedrolls* (off by default): with [Spooning of Skyrim](https://www.nexusmods.com/skyrimspecialedition/mods/153263),
  when you lie in a single bed or bedroll your bed partner lies next to you, on that mod's hidden bed spot (its Partner A
  offsets). Does nothing while Spooning of Skyrim's own spooner spell has a partner assigned. INI: `[Spooning] bShareSingleBeds`.
- *Partner lies* (single beds and bedrolls): **in front of me** (default: once you lie still, her spot is moved to the
  side your face points to, so her back is against your chest) or **behind me** (she lies against your back).
  INI: `[Spooning] bPartnerInFront`.

## Spooning: the setup we support

There are other ways to spoon in Skyrim. This is the one setup this mod is made and tested for:

**Double beds**
1. [Open Animation Replacer](https://www.nexusmods.com/skyrimspecialedition/mods/92109)
2. [Double Bed Spooning - OAR](https://www.nexusmods.com/skyrimspecialedition/mods/118088) (OAR version, not DAR)
3. This mod's optional file **Double Bed Spooning patch**, installed below Double Bed Spooning - OAR
4. [Double Beds for Spooning - SE](https://www.nexusmods.com/skyrimspecialedition/mods/21826) by giamel: its bed models
   move the two sleeping spots of a double bed together (without it you lie far apart). **Hide its two animation files**
   `meshes\actors\character\animations\bed_leftsleep.hkx` and `bed_rightsleep.hkx` (MO2: Information > Filetree >
   right-click > Hide): they are one spooning pose for everyone in every bed, so in a single bed you lie turned sideways.
5. In game: Sleep In Bed > Bed Partner > **Spoon in double beds** on, tick the poses you like.

**Single beds and bedrolls**
1. [Spooning of Skyrim](https://www.nexusmods.com/skyrimspecialedition/mods/153263). Do not assign spooners with its
   spell (or clear them in its MCM, "Clear Alias"): while it has its own spooner, this mod leaves single beds to it.
2. In game: Sleep In Bed > Bed Partner > **Share single beds and bedrolls** on, and choose **Partner lies**.

**Blankets** (optional): [Use Those Blankets](https://www.nexusmods.com/skyrimspecialedition/mods/75481) with the
**Use Those Blankets - Shared Blanket Patch** (and its sothasimp beds version if you use those beds). When you share
a bed, each of you gets a blanket where you actually lie, pulled down so the two of you can be seen. Fine-tune it with
the sliders in SKSE Menu > Use Those Blankets > Shared Blanket.

**Not supported:** the DAR version of Double Bed Spooning, Spooning of Skyrim's own spooner spell together with this
mod, other spooning mods, and the Double Beds for Spooning patches of bed replacer mods (not tested).

Set it in **SKSE Menu → Sleep In Bed → Bed Partner** (needs SKSE Menu Framework), or in
`Data\SKSE\Plugins\SleepInBedPartner.ini` (`iBedPartner` = 0 any, 1 opposite sex, 2 same sex; `bThirdPersonInBed`, `bFreeCameraInBed` = 0/1; `bRedressPlayer`, `bRedressFollowers`, `bClearRoom` = 0/1).

## Requirements

- Skyrim SE / AE with SKSE and Address Library.
- **Skyrim VR 1.4.15:** Sleep In Bed SKSE itself is not built for VR, so in VR you also need the
  **Sleep In Bed SKSE - VR build** (optional file on Bed Partner's Nexus Files tab; source in the
  `sleep-in-bed-vr` folder). It is Elzar125's source with VR switched on; its VR addresses were checked against
  SkyrimVR.exe 1.4.15. Install it after Sleep In Bed SKSE so its DLL replaces Sleep In Bed's. Needs SKSEVR and VR Address
  Library. Bed Partner recognizes that build by itself. In VR the bed camera options do not apply.
- **Sleep In Bed SKSE 1.4** (Nexus 189803): this exact version. On any other version the patch changes nothing,
  logs why, and the menu page says so.
- SKSE Menu Framework (optional, for the menu page)

## How it works

The patch hooks three functions inside `SleepInBedSKSE.dll` 1.4, after checking the DLL's build stamp and the
code bytes at each address:

- the bedtime function that sends followers to bed (to know which bed you lie in);
- the sort of nearby followers by distance (matching followers are moved to the front, in random order);
- the "may this follower use this bed" check (answers no for your bed to followers that do not match);
- the "send this follower to this bed" function (to know who was sent to your bed, and to send the next one).

- Sleep In Bed's own guard on package selection (to also protect followers while they walk to bed).

**Why some followers never arrive (fixed):** Sleep In Bed protects its sleep package only once a follower is
lying down. While she walks to the bed, any package re-evaluation picks her quest follow package instead
(Skyrim.esm 0005C84B, used by CHIM's HerikaFollower quest and the vanilla DialogueFollower quest), which
outranks the sleep package. Sleep In Bed resends it every ~3 s, up to 5 times, then gives up. While you lie in
bed, this patch keeps the sleep package during the walk too. When you get up, everything is released as before.

As a safety net, the patch also watches the follower sent to your bed: if she still loses her sleep package
twice, or never starts it, the next matching follower is sent to your bed instead.

Log: `Documents\My Games\Skyrim Special Edition\SKSE\SleepInBedPartner.log`

## Build

Developer Command Prompt for VS 2022, one line at a time:

```
cd /d C:\dllmaker\SleepInBedPartner
cmake --preset vs2022-windows
cmake --build build --config Release
```

Result: `build\Release\SleepInBedPartner.dll`

## Credits and license

- Sleep In Bed SKSE by Elzar125 (GPL-3.0, open permissions)
- SKSE Menu Framework header (MIT, see THIRD-PARTY-SKSEMenuFramework-LICENSE.txt)
- This patch: GPL-3.0 (see LICENSE)

<!-- gpl-notice -->
## License and copyright

Copyright (C) 2026 tonycubed2

Sleep In Bed SKSE - Bed Partner is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details: `LICENSE` in this repository, or https://www.gnu.org/licenses/gpl-3.0.html.

It is built with CommonLibSSE NG, which is licensed under GPL-3.0-or-later WITH the Modding Exception AND the GPL-3.0 Linking Exception (with Corresponding Source), so the plugin is distributed under GPL-3.0. Its complete source code is this repository: https://github.com/Tonycubed2/SleepInBed-BedPartner
