# D2R VR Unleashed v0.4.0 - Windows preview

A new minor version: the mod now runs on D2RLoader 1.4.0, and characters you
play on it can't go back to the 0.3 releases. This update also ends the
slideshow in busy fights and the full-view flash on the Steam Frame, and adds
the stash's Collection tab, new loot beam filters and aimed movement skills.

## D2RLoader 1.4.0

- **D2RLoader 1.4.0-beta:** Setup now installs it. On 2 December 1.3.1-beta
  was withdrawn upstream and its download began serving 1.4.0, so earlier Setups
  stopped at the checksum. This release is made for 1.4.0-beta.
- **Your saves move one way:** a character played under D2RLoader 1.4.0 is
  saved in a format 1.3.1 cannot read. See **Updating** before you install.
- **Control Flow Guard:** D2RLoader 1.4.0 does not start while Windows' Control
  Flow Guard (CFG) is off for it: the game closes at once with no message. When
  it is off, Setup shows a **Turn on CFG for D2RLoader** button (Windows asks for
  administrator rights). Your system-wide setting stays as it is.
- **A reminder to run Setup:** if the game folder was set up by an older Setup
  than the mod needs, the headset shows a notice once at start.
- **Setup retries downloads:** a stalled or dropped download is tried again and
  resumes where it stopped, instead of failing.
- **A Flatscreen shortcut - contributed by geekstreetstudios:** Setup adds a
  **Flatscreen** entry to the Steam library, for the Steam and Battle.net
  editions, to play the mod on your monitor.

## Performance

- **No more slideshow in busy fights:** with 20-55 monsters close by (the Bloody
  Foothills), the game used to fall to 5-6 frames a second. In testing the same
  fights held about 23-44 eye pairs a second, and the hitches every second or two are
  gone. The game no longer destroys and re-creates its upload memory every
  frame, and the second eye reuses work the first eye did.

## Stash - contributed by Kudlatytrue

- **The Collection tab:** a page in the game's style with three categories:
  - **Uniques**, by item type. Ormus' Robes has 5 entries, the Hellfire Torch
    one per class, Rainbow Facets one per element.
  - **Sets**, in four level ranges. Each set's tile counts the pieces you have.
    Point at a tile for the full-set bonus, or at a piece for its bonuses.
  - **Runewords**, recognised with the base they were made in, with filters by
    weapon group or item type.

  Put items in and take them out by hand. It is stored in 40 hidden shared
  pages; you see your own 5 ("Page N / 5").
- **The same controls everywhere in the stash:** the sticks move between tabs
  and scroll, LB / RB go through the shared pages, and gems, runes and crafting
  materials sort into their own tabs. A number pad sets gold amounts to drop,
  deposit or withdraw.

## Loot and items - contributed by ptkk73

- **Loot beams for charms, jewels and bases:** **Interface > Labels > Loot
  beams**:
  - **Magic finds** switches blue beams on for jewels, small, large and grand
    charms.
  - **Socketed bases** switches gray beams on for body armor, weapons, helms and
    shields with sockets, ethereal ones included.

  Each group has its own brightness, and all eight start Off. Each character
  keeps its own choices: select **Apply** while playing it.
- **Rune beams:** Off, High or All runes. **High runes start at** picks the
  lowest rune the High filter shows (El to Zod; Vex by default).
- **Pick up into the Horadric Cube:** hold Left Grip while you pick an item up,
  and it goes into your Cube if there is room.

## Combat and movement

- **Movement skill aiming - contributed by ptkk73:** **Gameplay > Combat > Skills
  and throws > Movement skill aiming** (Off by default). Choose a grip, then
  hold it to aim Teleport, Leap, Leap Attack, Blade Warp or Whirlwind at a
  marker on the ground. Where you can't land exactly there, you go as close as
  you can.
- **Every landed swing gets a reaction (Unleashed):** a swing the game's dice
  would have missed still lands its damage, as before. Now the monster also
  flinches and takes the swing's stagger or knockback.
- **Flails swing heavy:** the ball weighs as much as a real one. It swings
  less, dangles less and stops sooner, so it no longer floats like foam.

## Interface

- **Wrist orbs - contributed by ptkk73:** the wrist's life and mana orbs show
  how far a drunk potion will still refill them, and the life orb turns green
  while you are poisoned, as the game's own orbs do.
- **Entrances - contributed by ptkk73:** walk into a staircase, cave or any
  other entrance and press A. You no longer have to look straight at it.
- **Character and skill pages - contributed by ptkk73:**
  - the Advanced Stats button shows only on the Character tab, where it no
    longer covers skill descriptions;
  - its page scrolls with the pointer, the grip or the up and down buttons;
  - the markers for unspent stat and skill points show.
- **Menu frames - contributed by geekstreetstudios:**
  - the stone frame and title sit centred on the Multiplayer, Options and
    D2RLoader settings menus;
  - no black box darkens the main menu any more;
  - B closes Options without leaving the main menu stuck.
- **Wrist chat - contributed by geekstreetstudios:** new messages scroll into
  view once the list is full.
- **The laser stays - contributed by ptkk73** while you buy in bulk or use the
  X button in the inventory.

## Visuals and fixes

- **No more flash on the Steam Frame:** with SteamVR 2.19, the whole view
  flashed when you opened a spell wheel, looked around, moved or looked at the
  belt. The mod's panels now keep fixed places that SteamVR never has to
  remake. The leather hide stays under the inventory without flickering.
- **The ground hides what stands behind it:** from below the Harrogath steps,
  the NPC, corpses and props at the gate showed through the steps. The game
  never lets the floor cover a unit, which suits its camera above. In the
  headset the ground now hides them, as walls do. `[render] ground_hides_units`
  (on).
- **The Bloody Foothills fit together:** whole sections no longer stand about 6
  units above or below the ground next to them, so you don't step up onto them
  and drop back down. `[render] room_stitch_pieces` (on).
- **The flatscreen character select has its sky - contributed by
  geekstreetstudios.** The launch picks the game's own scene for flatscreen and
  the 3D one for VR.
- **No crash on death - contributed by ptkk73:** a crash shortly after dying or
  returning to town is fixed.
- **Multiplayer - contributed by geekstreetstudios:**
  - two players standing close together no longer swap heads and hands;
  - the game no longer asks to reconnect the controller after a portal or
    waypoint;
  - flatscreen players see a VR player's trigger attacks, then their hands again.

## Updating

**Back up your saves first.** Once a character is played under D2RLoader 1.4.0,
it is saved in a format 1.3.1 cannot read, so there is no going back to v0.3.36
with it. Copy your `Saved Games\Diablo II Resurrected` folder somewhere safe
before you update.

Download **D2R-PCVR-Setup-0.4.0.exe** for graphical installation, or
**d2r-pcvr-windows.zip** for portable setup. Close the game and fully exit Steam
first. Existing users should choose **Update / repair and keep calibration and
video settings**. Setup replaces D2RLoader 1.3.1 with 1.4.0-beta in your game
folder.

If the game closes at once with no window or message, turn on Control Flow Guard
for `D2RLoader.exe`. Setup offers to do it; the steps are in
[the installation instructions](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.0-windows-preview/INSTALL-WINDOWS.md).

An update keeps your saved settings. These new options start Off: the new loot
beam groups and Movement skill aiming. These are on after either kind of
install: the busy-fight fixes, the ground hiding units, and the Foothills fix.

## Verification and known issues

Automated: the native Windows build and its 321 tests pass, with the release
notes, identity and installer staging checks and the Setup suites.

Tried in the headset (one PC, Steam Frame, SteamVR, offline, D2RLoader 1.4.0):
- **D2RLoader 1.4.0:** the game starts once CFG is on for the loader, and the
  title screen, orbs, melee, hand spells and the inventory's tabs work.
- **The Steam Frame flash:** gone in play; SteamVR remade no layer after the
  first half minute.
- **Busy fights** in the Bloody Foothills with 40-50 monsters: 23-44 eye pairs a
  second against 5-6 before, and one hitch in a whole fight against 15 in 40
  seconds.
- **The Bloody Foothills** sections and **the Harrogath steps:** both fixed.
- **The stash and Collection tab**, played on the development build.

Contributors tried their own work in their headsets:
- the menu frames and Options, and the Flatscreen shortcut (Battle.net);
- the multiplayer fixes, with VR and flatscreen players together;
- the loot beam filters, entrances and movement skill aiming in long playthroughs.

Not yet tried in a headset:
- the reminder to run Setup;
- a missed swing's reaction and the heavier flail ball;
- the flatscreen character-select sky and the wrist chat;
- the leather hide under the inventory since its last fix;
- multiplayer on this release's combined build.

Known issues:
- **The wrist map's zoom** doesn't work yet under D2RLoader 1.4.0.
- **D2R VR Launcher 0.3.5** says D2RLoader's files "are not the reviewed
  1.3.1-beta ones". The warning is out of date: this release uses 1.4.0-beta.
  Play works; don't use the launcher's Repair for D2RLoader.
- **The biggest fights** can still crash the game in rare cases (seen once in
  testing), when the game's own upload memory runs out.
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
- **Kudlatytrue** for the stash's consistency overhaul and the Collection tab;
- **ptkk73** for the loot beam filters, rune beams, movement skill aiming,
  picking up into the Cube, the wrist orbs, easier entrances, the character and
  skill page fixes, the laser and the crash fix;
- **geekstreetstudios** for the multiplayer fixes, the Flatscreen shortcut, the
  menu frames, the flatscreen character-select sky and the wrist chat.

Thanks also to the players who reported the failing Setup after D2RLoader's
update, the stalled download, the Steam Frame flash and the busy fights, and to
everyone testing, reporting bugs and helping improve the mod!

D2R VR Unleashed is a mod by **monkeylashes**, with contributions from the
community. From v0.3.29 its source is under the Mozilla Public License 2.0;
releases up to 0.3.28 stay available under the MIT license.

## Downloads and links

- [Windows installer, portable ZIP and checksums](https://github.com/bearstonem/d2r-pcvr/releases/tag/v0.4.0-windows-preview)
- [Installation instructions](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.0-windows-preview/INSTALL-WINDOWS.md)
- [Controls](https://github.com/bearstonem/d2r-pcvr/blob/v0.4.0-windows-preview/CONTROLS.md)
- [Full source comparison](https://github.com/bearstonem/d2r-pcvr/compare/v0.3.36-windows-preview...v0.4.0-windows-preview)
- [Project on GitHub](https://github.com/bearstonem/d2r-pcvr)
- [Discord](https://discord.gg/DmbFfJAnnm)
- [Support](https://ko-fi.com/bearstonem)

<!-- PCVR_IN_HEADSET_NOTES
release: v0.4.0-windows-preview
credits: Kudlatytrue, ptkk73, geekstreetstudios.
- D2RLOADER 1.4.0: Setup installs it; 1.3.1 was withdrawn upstream.
- Saves are one way: characters played under 1.4.0 can't go back to 1.3.1.
- The game closes at once? Turn on CFG for D2RLoader: Setup has a button for it.
- A notice at start reminds you when Setup needs running again.
- Setup retries and resumes a stalled download.
- Flatscreen entry in the Steam library - by geekstreetstudios.
- BUSY FIGHTS: no more slideshow with 20-55 monsters, and no more hitches.
- NO MORE FLASH on the Steam Frame with SteamVR 2.19.
- The leather hide stays under the inventory without flickering.
- COLLECTION TAB in the stash: uniques, sets and runewords - by Kudlatytrue.
- Stash: sticks and LB / RB everywhere; gems, runes, materials sort themselves.
- A number pad for gold in the stash - by Kudlatytrue.
- LOOT BEAMS for charms, jewels and socketed bases, per character - by ptkk73.
- Set them: Interface > Labels > Loot beams > Magic finds / Socketed bases.
- Rune beams: Off, High or All; you pick where High starts - by ptkk73.
- Left Grip + pick up puts the item into your Horadric Cube - by ptkk73.
- MOVEMENT SKILL AIMING: hold a grip to aim Teleport, Leap and more - by ptkk73.
- Set it: Gameplay > Combat > Skills and throws > Movement skill aiming.
- Unleashed: a swing the dice would have missed still makes the monster react.
- Flails swing heavy, not like foam.
- Wrist orbs show a potion's refill, and green while poisoned - by ptkk73.
- Walk into an entrance and press A: no need to look straight at it - by ptkk73.
- Advanced Stats on the Character tab only, and it scrolls - by ptkk73.
- Unspent stat and skill point markers show - by ptkk73.
- Menu frames centred, no black box, B closes Options - by geekstreetstudios.
- Wrist chat scrolls to new messages - by geekstreetstudios.
- The laser stays while you buy in bulk or use X - by ptkk73.
- The ground hides people and objects behind it, as on the Harrogath steps.
- The Bloody Foothills' raised and sunken sections fit together.
- The flatscreen character select has its sky - by geekstreetstudios.
- No crash shortly after dying or returning to town - by ptkk73.
- Multiplayer: no body swaps up close, no reconnect prompt - by geekstreetstudios.
PCVR_IN_HEADSET_NOTES -->
