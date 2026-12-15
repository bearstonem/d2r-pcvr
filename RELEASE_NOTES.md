# D2R VR Unleashed v0.4.1 - Windows preview

A fix release for D2RLoader 1.4.1: Setup installs again, and the laser menu and
motion casts work under the new loader. The Assassin's martial arts now cast
from claw strikes, and arrows hit monsters above or below you. The wrist map's
zoom is back, and the floor map, the leather menu's walking, item comparisons
and the movement skill marker are fixed.

## D2RLoader 1.4.1

- **Setup installs again:** D2RLoader 1.4.1-beta came out on 6 December, and the
  download Setup 0.4.0 used for 1.4.0 began giving 1.4.1, so Setup stopped at
  its checksum. Setup now installs 1.4.1-beta from its GitHub release, which
  always gives that one version, so the next D2RLoader release can't break it
  the same way.
- **The laser and motion casts under 1.4.1:** with D2RLoader 1.4.1, a laser
  click closed the tabbed menu on the leather, and motion casts such as Blessed
  Hammer did nothing. Both work again. The mod still runs under 1.4.0 as well.
- **Control Flow Guard:** D2RLoader still needs it. With it off, 1.4.1 shows a
  window saying how to turn it on, where 1.4.0 closed at once without a
  message. Setup's **Turn on CFG for D2RLoader** button still does it for you.

## Combat

- **The Assassin's martial arts as strikes:** put Tiger Strike, Cobra Strike,
  Phoenix Strike, Fists of Fire, Claws of Thunder, Blades of Ice, Dragon Claw
  or Dragon Tail on a hand's trigger, and a landed claw swing casts it on the
  monster you hit. The charge-ups add a charge with each landed cast, up to
  three, and Dragon Claw and Dragon Tail release them. With a claw in each
  hand, Fists of Fire, Claws of Thunder, Blades of Ice and Dragon Claw hit once
  with each claw, as Double Swing does: the second claw's hit costs no mana.
  Your charges show as the game's spinning stars; **VR Settings > Effects >
  Armor > Assassin charges > Orbs** shows them as small orbs circling your
  forearms instead. Dragon Talon and Dragon Flight stay trigger buttons.
- **Arrows hit monsters above and below you - contributed by ptkk73:** arrows
  and bolts now hit monsters on stairs, platforms and lower floors, as in
  Travincal and the Arcane Sanctuary, where they used to always miss.

## Maps and interface

- **The wrist map's zoom is back:** with **Map view** set to Full map or Full
  top-down, the wrist's full map zooms again under D2RLoader 1.4.
- **The floor map keeps its north - contributed by geekstreetstudios:** turning
  no longer rotates the dungeon layout on the floor map. The player arrow turns
  to show which way your character faces.
- **No drifting with the leather menu - contributed by ptkk73:** with the
  leather menu open, your character stops when you stop moving.
- **Mercenary Advanced Stats - contributed by ptkk73:** the Advanced Stats
  button works on your mercenary's page too, and scrolls the same way.
- **Item comparisons stay in view - contributed by ptkk73:** comparing an item
  with what you wear no longer pushes the tooltips off the edge of the view.
- **The movement skill marker stays on the floor - contributed by ptkk73:** when
  you aim Teleport, Leap or another movement skill, the marker no longer shows
  on ceilings and walls, and it finds the floor better where floors are at
  different heights, as in the Arcane Sanctuary.

## Updating

Download **D2R-PCVR-Setup-0.4.1.exe** for graphical installation, or
**d2r-pcvr-windows.zip** for portable setup. Close the game and fully exit Steam
first. Existing users should choose **Update / repair and keep calibration and
video settings**. Setup replaces D2RLoader 1.4.0 with 1.4.1-beta in your game
folder, and installs the shaders the movement skill marker needs.

Coming from 0.4.0, your saves need nothing. **Coming from a 0.3 release, back up
your saves first:** a character played under D2RLoader 1.4 is saved in a format
1.3.1 cannot read. Copy your `Saved Games\Diablo II Resurrected` folder somewhere
safe before you update.

If you put the D2RLoader 1.4.0 ZIP in Setup's folder to get Setup 0.4.0
working, there is nothing to undo: Setup 0.4.1 downloads 1.4.1 itself.

## Verification and known issues

Automated: the native Windows build and its tests pass, with the release notes,
identity and installer staging checks and the Setup suites. Setup's own download
fetched and verified D2RLoader 1.4.1 from its GitHub release.

Tried in the headset on the development build (one PC, Steam Frame, SteamVR,
offline, D2RLoader 1.4.1):
- **The tabbed menu** stays open at laser clicks, and **Blessed Hammer** casts
  by motion.
- The log shows the town and mana voice lines and the wrist map's zoom set up
  again.
- **The Assassin's martial arts:** charges build, and Dragon Claw hits with
  both claws.

Contributors tried their own work in their headsets: the floor map, the leather
menu's walking, the mercenary's Advanced Stats, the movement skill marker, item
comparisons and arrows at different heights.

Not yet tried in a headset:
- Setup 0.4.1 from start to finish, and VR Settings' **Download and install
  D2RLoader** button;
- each martial art on its own, with one claw, and with attack speed bonuses;
- this release's combined build.

Known issues:
- **D2R VR Launcher 0.3.5** says D2RLoader's files "are not the reviewed
  1.3.1-beta ones". The warning is out of date: this release uses 1.4.1-beta.
  Play works; don't use the launcher's Repair for D2RLoader.
- **The biggest fights** can still crash the game in rare cases, when the game's
  own upload memory runs out.
- **Multiplayer is experimental.** Let the first connection finish before you
  swing, and restart both games between sessions.
- **Battle.net remains experimental.**
- **A Paladin's shield whose shape could not be measured:** a weapon can sink
  40-60 cm into it before it is pushed back.
- **Frame generation is experimental.** It uses a pre-release bridge. Expect
  artifacts around moving monsters and during fast head turns.
- **Left-handed** is experimental.
- **By turns:** small bits of texture can flicker along some edges.
- **Virtual Desktop freezes:** the game freezes for about a tenth of a second
  every so often under Virtual Desktop. This is being investigated.

## Special thanks

Thanks to these contributors:
- **ptkk73** for the leather menu's walking, the mercenary's Advanced Stats,
  the movement skill marker, item comparisons and arrows at different heights;
- **geekstreetstudios** for the floor map.

Thanks also to the players who reported the failing Setup after D2RLoader's
update, the player who asked for the Assassin's martial arts as strikes, and
everyone testing, reporting bugs and helping improve the mod!

D2R VR Unleashed is a mod by **monkeylashes**, with contributions from the
community. From v0.3.29 its source is under the Mozilla Public License 2.0;
releases up to 0.3.28 stay available under the MIT license.

## Downloads and links

- [Windows installer, portable ZIP and checksums](https://github.com/bearstonem/d2r-pcvr/releases/tag/v0.4.1-windows-preview)
- [Installation instructions](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.1-windows-preview/INSTALL-WINDOWS.md)
- [Controls](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.1-windows-preview/CONTROLS.md)
- [Full source comparison](https://github.com/bearstonem/d2r-pcvr/compare/v0.4.0-windows-preview...v0.4.1-windows-preview)
- [Project on GitHub](https://github.com/bearstonem/d2r-pcvr)
- [Discord](https://discord.gg/DmbFfJAnnm)
- [Support](https://ko-fi.com/bearstonem)

<!-- PCVR_IN_HEADSET_NOTES
release: v0.4.1-windows-preview
credits: ptkk73, geekstreetstudios.
- D2RLOADER 1.4.1: Setup installs it again, from its GitHub release.
- Under 1.4.1, a laser click no longer closes the tabbed menu.
- Under 1.4.1, motion casts such as Blessed Hammer work again.
- CFG off? D2RLoader 1.4.1 says so; Setup's button turns it on for the loader.
- ASSASSIN: martial arts cast from claw strikes; Dragon Claw and Tail release charges.
- With two claws, Fists of Fire, Thunder, Ice and Dragon Claw hit with each claw.
- Charges as orbs on your forearms: Effects > Armor > Assassin charges > Orbs.
- Arrows and bolts hit monsters above and below you - by ptkk73.
- The wrist map's zoom works again under D2RLoader 1.4.
- The floor map keeps its north; the arrow shows your facing - by geekstreetstudios.
- No drifting while the leather menu is open - by ptkk73.
- Advanced Stats on your mercenary's page too - by ptkk73.
- Item comparisons stay in view - by ptkk73.
- The movement skill marker stays off ceilings and walls - by ptkk73.
PCVR_IN_HEADSET_NOTES -->
