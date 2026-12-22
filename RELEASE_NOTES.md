# D2R VR Unleashed v0.4.3 - Windows preview

This update stains your weapons and shields with the blood of what you fight
and shows their wear, puts health bars and portraits on your allies and
summons, and lets you smash the Compelling Orb and Mephisto's Soulstone with
your own swing. Corpses and summons are easier to pick out, voice casting keeps
listening, and a graphics crash, the Virtual Desktop title screen and the end
of difficulty screen are fixed.

## Gameplay and combat

- **Weapon and shield stains - contributed by ptkk73:** fighting stains your
  weapons and shields with what you hit: blood, demon blood, undead grime or
  insect ichor, building up over a few hundred hits. Rub a weapon against your
  other hand or your gear to clean it, or let rain or a well wash it off.
  Weapons and shields also show their wear: scratches below 75% durability,
  chips below 45% and cracks below 20%. A repair clears both. Stains are only
  for looks and stay on each item between games. To turn them off: **VR
  Settings > Graphics > Environment > Weapon stains and wear**.
- **Smash quest objects - contributed by ptkk73:** swing Khalim's Will at the
  Compelling Orb in Act III, or the Hellforge Hammer at Mephisto's Soulstone in
  Act IV, to break it. The button still works too.
- **Corpses and summons - contributed by ptkk73:** corpse skills light up the
  corpse you aim at and pick it precisely, and your summons light up when you
  point at them. Neither gets in the way of aiming at monsters. Point at a
  Warlock's bound demon to see its name, life, modifiers and immunities. The
  Warlock's Consume, Engorge, Bind Demon and Death Mark take the right target.

## Controls and interface

- **Ally health bars and portraits - contributed by ptkk73:** green health bars
  show above your mercenary, party and summons, up to 8 at once with the one you
  point at first, and beside the wrist map, up to 24, with the game's own
  portraits grouping your summons under a count. The game's red bar still shows
  for the ally you point at. Choose which bars, where, and for which allies in
  **VR Settings > Interface > Labels > Ally health**. The choices are saved for
  each character.
- **Voice casting keeps listening - contributed by ptkk73:** voice casting no
  longer stops until you open the Voice page. It starts again by itself after
  you change the render resolution or frame generation, after a pause in the
  microphone, such as under Virtual Desktop, and after the voice helper closes.
- **Virtual Desktop start - contributed by ptkk73:** starting through Virtual
  Desktop no longer leaves you stuck at the title screen. A gets you past it,
  and the laser works on it from the start.
- **The view stays put at town edges - contributed by ptkk73:** walking between
  a town and the field no longer turns your view to face the entrance.
  Waypoints and portals still do.
- **The end of a difficulty - contributed by ptkk73:** the picture with the OK
  button after you beat a difficulty shows whole in front of you, and OK works
  with A or the laser.
- **Character creation and the Warlock - contributed by ptkk73:** the class
  name and description show again when you create a character, and the wrist XP
  bar works for the Warlock.

## Visuals and stability

- **A graphics crash fixed - contributed by ptkk73:** after the graphics driver
  recovered from a hang, the game could crash drawing particles, as in a
  player's crash report. It now skips them, and graphics resources stay alive
  until the graphics card is done with them.
- **By turns and frame generation - contributed by ptkk73:** switching **Eyes
  drawn per frame** from One by turns back to Both with frame generation on no
  longer leaves the view lagging behind.
- **Small fixes - contributed by ptkk73:** no black flash when the leather menu
  closes, and the wrist status row stays when blood covers your visor at low
  life.

## Updating

Download **D2R-PCVR-Setup-0.4.3.exe** for graphical installation, or
**d2r-pcvr-windows.zip** for portable setup. Close the game and fully exit Steam
first. Existing users should choose **Update / repair and keep calibration and
video settings**. Setup prepares the weapon and shield shapes for the stains
and the game's ally portraits and health bars from your game files. If you only
copy the new plugin, VR Settings asks you to run Setup.

Setup includes **D2R VR Launcher 0.3.8**, as in 0.4.2.

Coming from 0.4.0 or later, your saves need nothing. **Coming from a 0.3
release, back up your saves first:** a character played under D2RLoader 1.4 is
saved in a format 1.3.1 cannot read. Copy your `Saved Games\Diablo II
Resurrected` folder somewhere safe before you update.

## Verification and known issues

Automated: the native Windows build and its tests pass, with the release notes,
identity and installer staging checks and the Setup suites.

Contributors tried their own work in their headsets: the stains, cleaning and
wear, the quest objects, corpses and summons, ally bars and portraits, voice
casting, the Virtual Desktop start, town edges, the end of difficulty screen,
character creation, the Warlock XP bar and switching back from By turns.

Not yet tried in a headset:
- Setup 0.4.3 from start to finish;
- the graphics crash fix on the PC that crashed: the crash could not be brought
  back to check it.

Known issues:
- **Overhead ally bars** use the headset layers left over: with the visor
  blood, Arcane Decay, guard strain or hit glows showing, fewer of them show.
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

Thanks to **ptkk73** for every change in this release: weapon and shield
stains, quest object smashing, corpses and summons, ally bars and portraits,
voice casting, the Virtual Desktop start, the graphics crash fix and the menu
and camera fixes.

Thanks also to the player whose crash report led to the graphics crash fix,
and to everyone testing, reporting bugs and helping improve the mod!

D2R VR Unleashed is a mod by **monkeylashes**, with contributions from the
community. From v0.3.29 its source is under the Mozilla Public License 2.0;
releases up to 0.3.28 stay available under the MIT license.

## Downloads and links

- [Windows installer, portable ZIP and checksums](https://github.com/bearstonem/d2r-pcvr/releases/tag/v0.4.3-windows-preview)
- [Installation instructions](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.3-windows-preview/INSTALL-WINDOWS.md)
- [Controls](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.3-windows-preview/CONTROLS.md)
- [Full source comparison](https://github.com/bearstonem/d2r-pcvr/compare/v0.4.2-windows-preview...v0.4.3-windows-preview)
- [Project on GitHub](https://github.com/bearstonem/d2r-pcvr)
- [Discord](https://discord.gg/DmbFfJAnnm)
- [Support](https://ko-fi.com/bearstonem)

<!-- PCVR_IN_HEADSET_NOTES
release: v0.4.3-windows-preview
credits: ptkk73.
- WEAPON STAINS: fights stain your weapons and shields - by ptkk73.
- Rub a weapon on your other hand to clean it; rain and wells wash it - by ptkk73.
- Wear shows as scratches, chips and cracks as durability drops - by ptkk73.
- Stains: Graphics > Environment > Weapon stains and wear (on).
- Swing Khalim's Will to smash the Compelling Orb - by ptkk73.
- Swing the Hellforge Hammer to smash Mephisto's Soulstone - by ptkk73.
- ALLY BARS: green bars over allies and summons, portraits on the wrist - by ptkk73.
- Ally bars: Interface > Labels > Ally health, kept per character - by ptkk73.
- Corpse skills light up and pick the corpse you aim at - by ptkk73.
- Point at a bound demon to see its name, life and immunities - by ptkk73.
- Warlock: Consume, Engorge, Bind Demon and Death Mark aim right - by ptkk73.
- Voice casting starts again by itself after a pause - by ptkk73.
- Virtual Desktop: A gets you past the title screen - by ptkk73.
- Walking into a town no longer turns your view - by ptkk73.
- The end of difficulty screen shows whole; OK with A or laser - by ptkk73.
- Character creation shows the class name and description - by ptkk73.
- The Warlock's wrist XP bar works - by ptkk73.
- Fixed: a crash drawing particles after a graphics driver reset - by ptkk73.
- One by turns back to Both with frame generation: no more lag - by ptkk73.
PCVR_IN_HEADSET_NOTES -->
