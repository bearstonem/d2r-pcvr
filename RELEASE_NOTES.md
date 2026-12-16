# D2R VR Unleashed v0.4.2 - Windows preview

This update brings a death cam that shows you who killed you, a red glow on the
side a hit came from, and loot beams for the bases and class gear you are
hunting. NPC menus confirm with A straight away, cinematics play whole, and
frame generation moves to OFXR Bridge 0.5.0. Two crashes are fixed, and potions
stay on your belt while you hold both grips for a motion.

## Gameplay and combat

- **The death cam - contributed by ptkk73:** when you die, the view lifts off
  your body and turns to the monster that killed you, following it if it leaves
  the view. The world turns gray and a pool of light picks out your killer. The
  death screen now shows centred in front of you. To keep the view where you
  fell, turn off **VR Settings > Comfort > Moving > Death cam > Lift and follow
  killer**.
- **See where hits come from - contributed by ptkk73:** when a monster or its
  missile takes your life, a soft red glow shows on the side the hit came from,
  mostly for hits from the sides and from behind. It is on by default: **VR
  Settings > Interface > Warnings > When hit > Hit direction glow**.
- **Potions stay on your belt during motions:** with both grips held for a
  motion or gesture, hands passing your belt no longer take a potion. To take
  two potions at once, put each hand at its potion first, then press both
  grips.
- **Red portals are easier to enter - contributed by ptkk73:** the red portal
  from Act IV to Harrogath and Tyrael's portals after Baal now work from close
  in front of them, like a town portal, instead of from one exact spot.

## Controls and interface

- **Loot beams for bases and class gear - contributed by ptkk73:** loot beams
  have their own page, **VR Settings > Interface > Loot beams**, with new
  filters:
  - **Sought-after white bases** for runewords, such as Monarchs and Threshers,
    ethereal ones included, with normal, exceptional and elite tiers to choose;
  - **Runewords only**, for socketed bases that fit a runeword;
  - **Class gear**: white and magic items for the classes you pick, such as
    wands for a Necromancer or pelts for a Druid.
- **NPC menus - contributed by ptkk73:** A confirms a merchant's or NPC's choice
  straight away, without moving the stick first, and the laser keeps working
  beside it, in the repair menu too. NPC dialogs no longer get cut off at the
  edge of the view when you look at them from an angle.
- **The identify cursor - contributed by ptkk73:** after you read a Scroll of
  Identify, the cursor and laser show the identify icon until you use it.
- **Voice casting help - contributed by ptkk73:** the Voice page has a **How to
  use** page on recording sounds and testing them. A new character no longer
  sees "microphone not found" before recording its first sound.
- **Diagnostics - contributed by ptkk73:** **VR Settings > Graphics >
  Diagnostics**, all off by default, can write a GPU crash report, log slow
  frames and show graphics memory, for players helping chase a crash or a
  slowdown.

## Visuals and stability

- **Cinematics play whole - contributed by ptkk73:** the act cinematics show
  centred on a curved screen in front of you at any resolution, no longer cut
  off.
- **Frame generation on OFXR Bridge 0.5.0:** Setup now installs OFXR Bridge
  0.5.0, a full release, in place of 0.2.1. It runs on the bridge's own pacing,
  and on SteamVR it ran without hitches or black frames in our test. Frame
  generation is still off by default: **VR Settings > Graphics > Frames > Frame
  generation**.
- **Two crashes fixed - contributed by ptkk73:** changing **Render resolution**
  in the game and pressing Apply no longer closes the game, and a crash when
  leaving a game, found in a player's crash report, is fixed.
- **Lighter low life and low mana effects - contributed by ptkk73:** the blood
  on your visor at low life no longer slows the game, no longer darkens over
  time, no longer hides the VR Settings wheel, and stays off the character
  screen. The low-mana Arcane Decay tint takes about a seventh of the time to
  draw.

## Updating

Download **D2R-PCVR-Setup-0.4.2.exe** for graphical installation, or
**d2r-pcvr-windows.zip** for portable setup. Close the game and fully exit Steam
first. Existing users should choose **Update / repair and keep calibration and
video settings**. Setup installs the updated voice helper and OFXR Bridge 0.5.0.
If you only copy the new plugin, VR Settings asks you to run Setup.

Setup includes **D2R VR Launcher 0.3.8**, which knows D2RLoader 1.4.1-beta: its
old warning that D2RLoader's files are not the reviewed ones is gone.

Coming from 0.4.0 or 0.4.1, your saves need nothing. **Coming from a 0.3
release, back up your saves first:** a character played under D2RLoader 1.4 is
saved in a format 1.3.1 cannot read. Copy your `Saved Games\Diablo II
Resurrected` folder somewhere safe before you update.

## Verification and known issues

Automated: the native Windows build and its tests pass, with the release notes,
identity and installer staging checks and the Setup suites. Setup's installer
code prepared OFXR Bridge 0.5.0's files from its release archive.

Tried in the headset on the development build (one PC, Steam Frame, SteamVR,
120 Hz, offline, D2RLoader 1.4.1):
- **Frame generation on OFXR Bridge 0.5.0** with NVIDIA optical flow: no GPU
  hang, no black freezes, and no SteamVR layer flashes in play.

This release's other changes were in that build, but not each tried in it.
Contributors tried their own work in their headsets: the death cam, the hit
direction glow, the loot beam filters, NPC menus and dialogs, the identify
cursor, red portals, cinematics, voice help, diagnostics and the visor and mana
effects.

Not yet tried in a headset:
- Setup 0.4.2 from start to finish;
- potions with both grips held, and taking two potions at once;
- the two crash fixes: the crash when leaving a game was fixed from a player's
  crash report, and the resolution change crash could not be brought back to
  check the fix.

Known issues:
- **The biggest fights** can still crash the game in rare cases, when the game's
  own upload memory runs out.
- **Multiplayer is experimental.** Let the first connection finish before you
  swing, and restart both games between sessions.
- **Battle.net remains experimental.**
- **A Paladin's shield whose shape could not be measured:** a weapon can sink
  40-60 cm into it before it is pushed back.
- **Frame generation is experimental.** Expect artifacts around moving monsters
  and during fast head turns.
- **Left-handed** is experimental.
- **By turns:** small bits of texture can flicker along some edges.
- **Virtual Desktop freezes:** the game freezes for about a tenth of a second
  every so often under Virtual Desktop. This is being investigated.

## Special thanks

Thanks to **ptkk73** for the death cam, the hit direction glow, the loot beam
filters, NPC menus, cinematics, diagnostics, voice help, red portals, the
identify cursor, two crash fixes and lighter visor and mana effects.

Thanks also to the player whose crash report found the crash when leaving a
game, to OFXR Bridge's author for 0.5.0, and to everyone testing, reporting bugs
and helping improve the mod!

D2R VR Unleashed is a mod by **monkeylashes**, with contributions from the
community. From v0.3.29 its source is under the Mozilla Public License 2.0;
releases up to 0.3.28 stay available under the MIT license.

## Downloads and links

- [Windows installer, portable ZIP and checksums](https://github.com/bearstonem/d2r-pcvr/releases/tag/v0.4.2-windows-preview)
- [Installation instructions](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.2-windows-preview/INSTALL-WINDOWS.md)
- [Controls](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.2-windows-preview/CONTROLS.md)
- [Full source comparison](https://github.com/bearstonem/d2r-pcvr/compare/v0.4.1-windows-preview...v0.4.2-windows-preview)
- [Project on GitHub](https://github.com/bearstonem/d2r-pcvr)
- [Discord](https://discord.gg/DmbFfJAnnm)
- [Support](https://ko-fi.com/bearstonem)

<!-- PCVR_IN_HEADSET_NOTES
release: v0.4.2-windows-preview
credits: ptkk73.
- DEATH CAM: the view lifts off your body and follows your killer - by ptkk73.
- The world turns gray and a light picks out your killer - by ptkk73.
- Death cam off: Comfort > Moving > Death cam > Lift and follow killer.
- The death screen shows centred in front of you - by ptkk73.
- A red glow shows the side a hit came from - by ptkk73.
- Hit glow: Interface > Warnings > When hit > Hit direction glow (on).
- Both grips held for a motion: hands passing the belt take no potion.
- LOOT BEAMS: their own page, Interface > Loot beams - by ptkk73.
- Beams for sought-after runeword bases by tier, and class gear - by ptkk73.
- A confirms NPC and merchant choices at once; the laser still works - by ptkk73.
- NPC dialogs stay in view from any angle - by ptkk73.
- After reading Identify, the cursor and laser show its icon - by ptkk73.
- Red portals to Harrogath and after Baal are easier to enter - by ptkk73.
- Cinematics play whole on a curved screen - by ptkk73.
- Voice: a How to use page, no false "microphone not found" - by ptkk73.
- Graphics > Diagnostics: GPU crash report, slow frames, memory - by ptkk73.
- Frame generation uses OFXR Bridge 0.5.0 (still off by default).
- Fixed: a crash when changing Render resolution in the game - by ptkk73.
- Fixed: a crash when leaving a game - by ptkk73.
- Lighter low life blood and low mana Arcane Decay effects - by ptkk73.
PCVR_IN_HEADSET_NOTES -->
