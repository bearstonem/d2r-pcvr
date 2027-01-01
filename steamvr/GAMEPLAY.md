# Motion gameplay prototype

## Sorceress casting regression candidate (2026-10-13)

The tester reported a left-trigger Town Portal casting the right-trigger fire
spell, inaccurate fire-spell aim, and movement stopping during casts. The log
confirmed distinct native assignments (right slot 0: skill 36, left slot 4:
skill 219) and an installed spell resolver hook. Controller quick casts also
use the `0x1446c0 -> 0x143960` aim path; they need a final integer-target
correction there, independently of the existing `0x190440` resolver hook.
Only the aim caller gets this correction; movement callers retain their points.
Native VR casts bypass the legacy walk-learned direction calibration, and a
missing/stale rendered staff pose falls back to the casting hand's tracked aim.

The left and right trigger use the same native B button in different banks.
The candidate sends the alternate modifier alone for at least 50 ms and a new
published packet before allowing its button through. This sequencing happens
where the game polls the pad, so an XR/render hitch cannot skip the modifier
report. A release cancels the pending cast. This is a candidate fix for native
input ordering, not yet confirmed in a headset.

**Movement lock remains unresolved.** Keeping locomotion input present does
not bypass the native cast state/animation gate. This candidate does not claim
to enable walking through spell animations. Live native-path inspection and
offline headset checks are still needed for all three reported symptoms.

## Two-hand wheels source candidate (2026-10-13)

The current source replaces the single held wheel with two toggled hand wheels.
Click either stick, then use the opposite laser and trigger to edit that hand's
five slots. Trigger assignments are persistent; face shortcuts are temporary.
The character's native controller assignments persist the ten bindings across
weapon sets. Right A retains Interact when its native slot is basic/unassigned;
an explicit spell assignment replaces it. Native duplicate-binding rules apply.

The left trigger assignment now owns supported bow gestures and physical Smite.
Right trigger still grabs the bow string; away from the string it uses its own
assignment. The Weapon skill gestures VR setting disables those skill gestures
without removing button casts. Unsupported melee skills remain button-only.

Physical Smite keeps its native input pulse alive for 180 ms so the left-hand
alternate-bank preparation (50 ms at the game consumer) can finish before the
button disappears. Native Smite completion cancels that pulse immediately;
assignment, equipment, menu and tracking cancellation remain in effect. Other
weapon gesture pulses retain their original duration. A regression fixture
combines XR report timing with 25 Hz native pad polling across 160 scheduling
combinations; the former 65 ms pulse loses the button edge in all of them.
The longer pulse passes those cases; live shield-contact verification is pending.
Each hand has its own aim pose and optional skill indicator (off by default). Left casts cannot inherit
an equipped right-hand wand/staff shaft. Simultaneous input is serialized with
release gating, not delayed until another cast finishes.

Movement and turning remain available while the wheel owns combat input.
The Inventory, Map and VR Settings utility tabs replace displaced shortcuts;
native menu navigation and motion-disabled fallback controls remain available.
See [CONTROLS.md](../CONTROLS.md) for the current layout. The older controls and
installed-build reports below are historical and do not describe this candidate.
This candidate is not installed or headset-tested; the inherited aim/movement
fix also does not establish uninterrupted movement through native animations.


Right-handed OpenXR controls for offline D2R. The owner verified the live native
bow string/draw and two-hand aiming, then verified revision 4 free-swing melee
on 2026-10-09. A new **physical basic-arrow build is installed for testing**:
immediate native firing on release, a frozen two-hand 3D trajectory, corrected
projectile ownership/speed, timestamp-matched held bow poses, and swept contacts.
The first flight test showed arrows originating above the player. A mesh-only
transform correction is installed; its code/geometry checks pass, and the owner
will test its visual result later. See [../HANDOFF.md](../HANDOFF.md) for the
latest installed build and runtime status.
The current Windows preview includes these implementations. See
[INSTALL-WINDOWS.md](../INSTALL-WINDOWS.md) for the release and current
[Quest verification](QUEST_TESTING.md) for headset coverage.

The **installed development build** adds a radial spell
wheel, native-state belt and wrist gauges, shoulder weapon swapping and a handheld or
pinned quest page. Detailed headset checks for these interactions remain pending.
The controls below describe this build. [INTERACTIONS.md](INTERACTIONS.md)
separates completed code from the full target design.

The **2026-10-11 source candidate** adds motion input for selected Amazon bow
skills, an active-skill indicator, independent left-wrist shield attachment and
contact-triggered native Smite. It was installed for the owner's offline testing
in both existing Steam/Battle.net VR copies on 2026-10-12, with DLL hashes checked
and calibration/settings/saves preserved. The owner's first headset test confirmed
the ACTIVE marker and Smite icon, but physical Smite did not register while button
casts worked. The motion hook had failed activation. A function-directory fix now
activates it in live Steam/Battle.net main-menu checks. The owner subsequently
verified Paladin shield bash working on Steam Frame with SteamVR streaming and
Steam 3.3.93787; logs record 14 completed native Smite casts. Amazon skills and
the broader scenario checks below remain pending.

The build also adds an **in-headset VR settings panel**.
Hold **Left Grip and press Left Y**, or select **VR SETTINGS** in the wheel.
The shortcut also works with motion combat disabled. Use the right laser and
trigger; **Right B**, the shortcut again, or **Close** dismisses the panel.
Point at a row for a moment to see its help on the card under the rows. Point
at one of a row's choices, such as Eyes drawn per frame or Lower detail at
edges, and the card explains that choice.
The owner verified panel visibility and laser/tab interaction after the
October 9 Proton layer-conversion fix. Apply/cancel and broader input-ownership
checks remain pending.

Spell casting remains **equip, point, pull right trigger**. Directional spells
now use the visible wand, staff, scepter or orb shaft; other equipment uses the
right-hand aim. Native selected-target snapping and aim assist are suppressed
only while resolving an owned directional cast, including quick-cast shortcuts.
Projectile targets follow the sampled aim even while walking backward or
strafing. They use the current native player position and world-space weapon
direction, without the legacy walking calibration; the final target is corrected
even when the native movement path skips the usual attack-point helper.
The controller's press/repeat command is corrected again after its second
selected-unit lookup, before native command validation. This override changes
only the current local directional cast's target, without changing native
action flags, costs or cadence. Resolver, final-command and missile-creation
diagnostics distinguish the requested aim from what native creation receives.
The owner confirmed separate trigger spells now work, but reported fire-spell
direction sticking between quarter turns even after the final-command correction.
Missile logs and native validation identified the cause: the previous 60-cell
aim point exceeded the server's 50-cell limit on each axis except near diagonals.
The aim point now sits 40 cells away, leaving movement margin and preserving all
headings. This changes the heading reference, not native projectile lifetime or
travel range. The corrected range still needs headset validation.
While a trigger skill or quick-cast shortcut is held, locomotion stays on the
native controller stick instead of the legacy direct-walk reinjection path.
Legacy aim modes cannot replace that stick or hold stand-still Shift during a
VR skill cast. The owner reports that casting still stops character movement;
this input fix does not remove the game's animation/state restrictions.
Teeth keeps its native fan, centered on the weapon's horizontal direction.
Ground placements, buffs and corpse-only skills keep native targeting
(unless VR Settings > Gameplay > Targeting turns the aim rules on; see the Targeting page below). Summons go where the casting hand points (docs/grip-aim-indicator.md).
A corpse a hand points down at for a corpse skill (Corpse Explosion, Raise Skeleton, Revive,
Find Item...) is found by its body as drawn, and outlined there. The game keeps a corpse at
the spot the monster stood on, and the body can lie to one side of it
(`steamvr/corpse_bodies.h`). A body not seen yet, or still falling, goes by that spot.
Host tests and native signature/table checks pass; this aim correction still
needs a headset check with Teeth. Immediate hand-origin **3D** spell flight/contact
remains pending: missiles still use the native ground plane, animation, effects,
spread/homing, mana, charges and casting cadence. Spell gestures are excluded.

Revision 4 matches controller input to the rendered weapon's timestamp and uses
that pose's world placement, fixing missed contacts during fast motion. Its
synthetic timing regression passes, and the owner reported **"works great"** in
Steam Frame on 2026-10-09 after the sword comparison. Other weapon categories and
creature sizes still need checks.

Fresh installs enable motion controls in `GAME/mods/D2R-PCVR/d2rloader/plugins/d2r_pcvr.ini`:

```ini
[gameplay]
motion_controls=1
```

Settings reload live. Set to `0` to return to the previous button controls.
The installer also enables fixed foveation and leaves eye tracking off. Release triggers/grips
when changing modes. Keep the game focused as before; native game menu laser
clicks still require it. The new mod settings panel handles clicks locally.
Eye-tracked foveation, centered projection and label fixes are retained.

## Controls

Both controllers and the headset must be tracked. Their physical positions and
orientations drive gestures in room space; turning the camera/head alone does
not generate melee velocity. This guide is written for a right-handed player.

**Left-handed.** VR Settings > Controls > Hands > **Left-handed (experimental)** mirrors everything, so read
every "right" below as your left hand, arm, shoulder, wrist, controller, stick, trigger or grip and every
"left" as your right: the weapon and the menu laser in the left hand, the shield, the held menu, the wrist HUD
and map on the right, the buttons and sticks exchanged, and every class motion as its mirror image (a motion
described with the right fist is done with the left, toward the other side). In the headset the words are
already turned round: VR Settings, the Controller guide, the wheels and the MOTIONS page name the hand that
does each thing. Every weapon kind is mirrored too: a bow is held in the right hand and drawn with the left,
a crossbow, staff, spear, polearm or two-handed weapon is led by the left hand. Details: [Left-handed play](../CONTROLS.md#left-handed-play-experimental).
With **Sticks stay right-handed** (under Left-handed, shown while it is on) the sticks are not exchanged: read
"left stick" and "right stick" as written (the left stick walks, the right stick turns, runs / walks, shows
loot names and zooms the maps), and Walk direction: Controller follows the left controller. A stick's click
stays with its hand: each hand's wheel opens from its own stick ([Sticks stay right-handed](../CONTROLS.md#sticks-stay-right-handed)).

| Action | Control |
|---|---|
| Open tabbed character menu | Left primary face button (Left X / Frame Left A); inside menus this is native X |
| VR settings and controls reference | Left Grip + Left Y; also **VR SETTINGS** at the bottom of the wheel |
| Spell wheel | Hold Left Y; raise/turn left palm toward you; aim right-hand laser at a wedge and click trigger |
| Assign wheel skills | Hold Left Y → **EDIT SKILLS** → choose a slot → choose a learned skill; **CLEAR SLOT** removes a binding |
| Basic attack / bow on right trigger | Click **BASIC ATTACK** in the wheel center; release the selection trigger first |
| Selected skill / spell | Point right hand and press trigger; supported bow skills also use draw/release as described below |
| Selected Amazon arrow skill | Draw and release once for the native skill; Multiple Shot emits its fan, Strafe requests its native volley |
| Selected Smite with a shield | Swing or thrust the left shield through an enemy; keep right trigger released |
| Cast without opening the wheel | Each hand casts its own skills, aimed with that hand: trigger, two face buttons, and same-hand grip + face button for two more ([hand skill layouts](../CONTROLS.md#hand-skill-layouts)) |
| Melee swing / thrust | Swing the equipped melee weapon through a creature, including with a skill selected; no grip, trigger, or preselected target |
| Button attack / crossbow | Weapon combat mode, right trigger; with a crossbow the right trigger is Attack whatever its slot holds, except a bow skill (below) |
| Nock bow | Bow equipped: bring right hand to string and hold right trigger; no left grip required |
| Draw and shoot | Pull string hand back at least 12 cm (28 cm total separation), then release trigger |
| Throw a javelin, throwing knife or axe | Any javelin, throwing knife or throwing axe equipped in WEAPON mode, right trigger bound to Attack, Throw or nothing: hold right trigger, make a deliberate throwing motion, release to throw along the hand's motion. The game's own Throw fires the weapon's own missile and consumes its quantity; a knife flies point first, an axe tumbles end over end. With a javelin, Poison Javelin, Lightning Bolt, Plague Javelin or Lightning Fury on the right trigger (or loaded from a face button, like the bow quiver) rides the throw: the skill's own mana, damage and effects. A Barbarian with a throwing weapon in each hand and Double Throw on the right trigger (or loaded) throws with both hands: the left trigger throws the left weapon, and each throw is one native Double Throw of that hand's weapon. Trigger-free jabs and swings stay available |
| Throw a trap or bomb | An Assassin's Fire Blast, Shock Web, Blade Sentinel, sentry or wake on the right trigger: press it and the game's own bomb or trap model appears in the hand; a sigil in the skill's color shows on the floor where the throwing hand points (Teleport's arc from the controller), following the hand while it is held out in front and slow, and staying put through the wind-up and the throw; over a monster (within 2.5 cells) it sits on the monster. Throw and let go, and the native cast lands on the sigil, on that monster if it has one, within the skill's reach. With no sigil shown (the hand never held out in front, or the floor unknown) the cast lands where the throw's own arc meets the floor, as before (the throw picks the spot only). With Bottle physics on, the arc is traced through the physics world as you let go, so a wall, a table top or a prop stops it and the cast lands there; running carries the throw either way. A quick press casts where you point; held still for a moment, the native cast holds and repeats as before. Weapon skill gestures Off keeps the trigger native |
| Throw a gas or oil potion | A stack of throwing potions (Rancid, Choking or Strangling Gas; Oil, Exploding or Fulminating) in either hand, that hand's trigger bound to Attack or Throw: press it, throw with the hand that holds the potion and let go. It is aimed by the same sigil as a trap, from the hand that holds it; with a potion held ready in each hand, each has its own sigil. With Bottle physics on, the potion leaves the hand as its own bottle (the game's model) and flies in the physics world, sent on the arc that ends on the sigil at the speed it was thrown, until it first touches the floor, a wall, a table top or a prop; there it shatters. The game's own Throw goes as the bottle leaves the hand, aimed where that flight lands (the same physics world's trace), and its potion flies hidden, so the native gas cloud or blast follows the shatter there, within the game's reach. Off (or without the cached model) the game's own Throw lands the potion where the arc meets the floor; running carries the throw and Thrown weapon lift raises it. A quick press or a still hold throws as before. The potion hand never swings as a melee weapon. The two hands work alike: the main hand throws the potion in the right weapon slot, the off hand the one in the left slot (the other way round when left-handed). A potion that is your only weapon is also armed by the other hand's trigger when only that one holds Attack or Throw; the potion's hand still makes the throw. An off hand potion beside a weapon or a second potion in the main hand needs Left Hand Throw on the off trigger, as Attack and Throw there throw the main hand's; without it that potion keeps the native button. The log says which path each hand takes (`Frame potion hands:`) and which hand and trigger made each throw (`Frame toss:`). Weapon skill gestures Off keeps the triggers native |
| Cancel active grab/draw | Right B; release inputs before starting again |
| Physical belt potion | Reach to an original 3D bottle on the front belt and hold **Right Grip** to grab; left-hand grip also works |
| Drink | Keep grip held, bring the bottle's opening to your mouth and tip nearly horizontal for 0.25 seconds; release to return an unused potion |
| Drop the empty bottle | Open your hand after drinking: the bottle falls, bounces and rolls on the floor (visual only); hit it with your weapon or shield to knock it away |
| Heal the mercenary | Toss a held Health, Rejuvenation, Antidote or Thawing bottle (release mid-swing, at least 1.4 m/s) so it lands within 4 m of your mercenary's feet (it walks on while the bottle flies). It shatters on landing (with bottle physics, where it first touches a wall, table, prop or the floor); a miss leaves the potion on the belt |
| Swap weapon sets | Reach the swap hand over either shoulder and press its grip; the right hand, or the left with VR Settings > Controls > Hands > Left-handed on. Hip anchors are removed |
| Recalibrate body and eye height | Stand in a **T cross**, nothing pressed and no potion in hand, for 2 seconds: both controllers buzz while you hold it, then the calibration prompt opens ([BODY_CALIBRATION.md](BODY_CALIBRATION.md)). Not in Seated play. Vibration off: the prompt opening is the only cue |
| Health/mana | Check the back of your left wrist, or choose **Palm** in **VR Settings > Interface > Wrist > Life and mana** and hold your left palm upward in front of you briefly. No button required; automatic alerts are off by default |
| Show all nearby loot labels (Alt) | Hold the **right stick down** to hold the native Show Items action; let go to restore normal drop/hover labels. Push it **up** to toggle running / walking. Neither while you look at the wrist / palm map, or point the right controller at a floating map: they zoom it instead. Listed in **VR Settings > Guide** |
| Explored minimap | Hold Left Y ? **MAP** in the bottom tabs; point right laser + trigger. **SPELLS** returns to skills; releasing Left Y closes the menu |
| Chat (multiplayer games) | Either wheel → **CHAT**, only in a hosted or joined multiplayer game: the game's chat on the wheel, typed with the VR keyboard (point at its input line, trigger); point at it and squeeze grip to take it off the wheel and keep it in view. The game's own client mode decides (0 offline, 5 / 7 TCP/IP; the getter verified by its bytes, as for Offline difficulty); `Frame chat: client mode N - ...` logs each change. Single-player and offline games have no CHAT tab and the other tabs close up; a chat open, pinned or typing closes when the game stops being a multiplayer one |
| Zoom the minimap | Look at the wrist / palm map or the wheel's MAP tab; right stick up zooms in, down zooms out. No run / walk toggle or loot labels meanwhile; left / right still turns, except during a zoom push; looking away returns the stick. Pointing at a floating map zooms it the same way |
| Floating map | Point the right controller at the raised wrist map (or roughly at it) and squeeze **Right Grip**: a copy of the map comes off the wrist in your hand. Move and turn it any way, push the right stick forward / back to send it out (up to 3 m) or pull it in, then let go: it stays there, facing you. While you hold it, the right stick does not turn you. Grab it again any time by pointing at it. Squeeze both grips (either order) while pointing at it and spread or close your hands to make it bigger or smaller. Let go of it next to the raised wrist map to put it away. It shows while you look toward it; Save and Exit or a new game puts it back on the wrist. With no copy out, pointing at the raised wrist map shows a small grab sign beside it and a glow on its border (**VR Settings > Interface > Wrist > Map grab hint**) |
| Zoom a floating map | Point the right controller anywhere on the floating map and push the right stick up to zoom in, down to zoom out; the area grows and shrinks with the map. The wrist map zooms as before, by looking at it; both show the same picture, so they zoom together |
| Quest journal | Open the native tabbed game menu with Left X / Frame Left A, then select Journal. The duplicate wheel entry is removed |
| Journal controls | Right laser + trigger uses native page controls/act tabs; Right B follows native back; Left X performs native X |
| Inventory drop / sort | Native X (Quest Left X / Frame Left A) / press and hold right stick click; right-stick click no longer swaps in gameplay |
| Walk / snap turn | Sticks; paused while wheel or journal is open |
| Inventory menu / height reset | Left grip + left stick click / VR Settings > Comfort > Body > Height and arm span > Set eye height |

Dropped-item names use **VR Settings > Interface > Labels > Loot name size**: **45%** by
default, adjustable from **20% to 150%** in five-percentage-point steps.
Apply saves `[hud] labels_size` in `d2r_pcvr.ini` and updates it live; existing
saved sizes are preserved. Text, dark backing bounds and click targets scale
together; item-quality colors are preserved. Holding the **right stick down**
holds the native **Show Items (Alt)** action, with a short vibration when the
hold starts. All nearby loot labels stay shown while the stick is held, using
the game's native Alt range rather than a VR aiming or pickup radius. Let go to
restore normal labels for newly dropped or hovered items. Pushing the right
stick **up** does nothing unless **Stick toggle** is On (walking and run speed are VR Settings > Comfort > Moving >
Movement speed). Its sideways pushes keep turning: a push counts only when mostly
vertical, and from then until the stick is back near the centre it turns
nothing. It does not work while a wheel, menu or VR Settings is open; a stick
still held when they close must return to the centre first.
Release the combo before casting or starting a grip interaction again.
Use it outside menus and wheels, with no potion or holster interaction active.
Normal right-stick clicks still toggle the wheel; native menu hold-to-sort stays
available. Menus, tracking/focus loss, leaving VR or changing character release
the command. Release the trigger before starting a fresh hold after an interruption;
there is no saved toggle or automatic resume.
The game's native item/filter rules apply. Inventory tooltips and monster labels
keep their styling.

**Choosing which item Interact picks up (native VR).** VR Settings > Interface > Labels >
Names and bars > **Loot pick**: On (default) or Off. With several items on the
floor, Interact (right A by default) takes the item you point at rather than the
game's nearest one. Hold your main hand (the right; the left with VR Settings > Controls > Hands > Left-handed on)
out, at least 12 cm from your head measured level, and point at an item: the item nearest
the spot where the hand's ray meets the floor is chosen, within 1.5 cells of that
spot and up to 40 cells from the hero. Lowering the arm (6 cm nearer) lets the
item go. Between two items side by side the current choice stays until the other
is a quarter cell nearer, and out to 130% of the 1.5 cells. The hand keeps
pointing while the mod's motion controls pause for a moment in the world (an
interaction starting, a slow frame); in game menus, VR Settings and the skill
wheel it does not, and with the map open only while motion controls are on. If
no item is pointed at, the game's own target is used, including doors, chests,
waypoints and NPCs. A pointed item comes first: pointing at the loot at a chest's
foot picks up the loot.

Your own corpse is taken by its body. The game goes by the spot you stood on when
you died, and the body can lie to one side of it. Point at the middle of the body
(within 1.5 cells, in the pick-up reach) and Interact takes the corpse, unless an
item lies nearer the hand's ray. Standing within 2 cells of the body is enough
when there is nothing else to interact with, also with Loot pick Off. The game's
own spot still works. In your own games only (offline or hosted). While Interact
would take the corpse, its body lights up: brighter, with a faint rose tint and no
line round it. Nothing lights up while the corpse is out of reach or another
target comes first.

The pointed item's name shows even where the game would show none: while you
point at it, the mod holds the game's Show items for that one name and hides the
others, which come back when you lower the arm. Holding the right stick down
shows every name, as before. A pointed item within the pick-up reach (4 cells by
default) is drawn with a thin rim in its rarity color (white normal and runes,
gray socketed or ethereal, blue magic, green set, yellow rare, gold unique, orange
crafted), a dark shade of that color behind the name, and the name at 180% of
its size. Farther away the rim is red, the box stays the game's own and the name
is at 130%: A does not pick that item up and the hero does not walk to it; the
game's nearest item is not taken instead. Doors, waypoints and NPCs the game
targets keep working. Step closer or point at a nearer item. Each rim pulses
gently. With no item pointed at, the item the game itself would pick up (if any)
shows the same look. With A set to attack only, the game's "Interact" prompt
keeps naming its nearest item while the rim shows the pointed one; Interact still
takes the pointed one. The item list comes from the hero's rooms, the walk the
Kurast sewer entrance search uses; it has no line-of-sight test, so an item just
behind a wall can be chosen and the hero walks around to it. The reach is INI
only:

```ini
[interactions]
loot_pick_reach_cells=4 ; 0 = no limit (A walks to the chosen item), up to 40
```

Desktop play is unchanged.

The minimap and compass form one navigation display on your left hand.
**VR Settings > Interface > Wrist > Map and compass** offers **Wrist** (default),
**Palm**, **Wrist or palm**, or **Off**. Click **Apply** to save. Both appear and hide
together, independently of health/mana. When both displays share a hand face,
navigation sits above the vitals; otherwise it sits directly at the hand anchor.
The wheel's **MAP** tab remains available even when navigation is **Off**.

**Zoom:** while the wrist or palm map is shown and you look at it (its center
within about 22 degrees of where your head points; it holds until about 30, so a
glance at the edge does not flicker), the right stick's up / down zooms it:
up zooms in about your hero, up to 4x; down zooms out to 1x, the whole native
map, where it stops. Only a mostly vertical push zooms, and during it left /
right does not turn until the stick is back near the center. A light tick marks
each quarter step (faster as it zooms in), a firmer one either end. While you
look at the map, right stick up / down does nothing else (it does not toggle
running or show loot labels); left / right still turns. Wrist, palm and the
wheel's **MAP** tab share one zoom, and the stick zooms the MAP tab the same way
while you look at it. It is not saved: every new game starts at 1x, so a player
who has forgotten the control still sees the whole map.

**Full map:** **VR Settings > Interface > Wrist > Map view** = **Full map** or **Full top-down**
shows the game's full (Tab) map on the wrist instead of its corner map, in the same
two views. 1x is the game's widest zoom (0.125); up zooms in to 16x, redrawn by the
game closer as you go so it stays sharp. It is a screen-sized window around your
hero, not the whole level, and it is not drawn in your view while the wrist shows it or a floating map is out and you look toward it.

**Floating map:** point the right controller at the raised wrist map (or within about 15 degrees of its edge) and squeeze
**Right Grip** to pull a copy off the wrist; the wrist keeps its own map, and the copy always shows what
**Map view** shows. Held, it follows your hand in every direction; the right stick forward / back sends it out (up
to 3 m) or pulls it in, and does not turn you while you hold it. Let go and it stays there in the room, turned to
face you. Point at it and squeeze Right Grip to move it again. Both grips within a quarter second, either order,
with either hand pointing at it, size it: spread your hands to grow it, bring them together to shrink it (10 to
150 cm); it moves with your hands, keeping its place between them. Bring it back to the raised wrist map (a light
buzz) and let go to put it away. It shows while you look within about 30 degrees of it. **VR Settings > Interface >
Wrist > Floating map background** (100%, solid, by default) lets the world show through the floating map's background: at 0%
only the walls, the gold arrow, markers and names show, all still solid. Its border shows only while you point at it (or hold it). The wrist map stays solid and framed. While a copy is out, a
light buzz tells you when your aim is on a map you can take, and pointing anywhere on the floating map and pushing
the right stick up / down zooms it (the wrist map zooms as before, by looking at it; both show the same picture).
Every place you can point at on the floating map grows and shrinks with it: the zoom area is the map itself, and
a grab takes it a little past its edges: a share of its size, up to about 15 degrees past them. A load
screen in the same game keeps it where it is; Save and Exit or a new game puts it back on the wrist. With no copy out, the wrist map and the
stick work as before; a Left Grip pressed while you point at the raised wrist map reaches the game up to a
quarter second late, in case Right Grip follows.

**Grab hint:** with no copy out, point the right controller at the raised wrist map (within the same 15 degrees
that a pull takes) and a small controller sign appears beside the map on the pulling hand's side: it squeezes its
grip and slides away, the map's border glows, a glow reaches out toward your hand while it slides, and the
controller ticks once. It hides 5 degrees past the band. After three pulls in a game only the glow shows; a new game
starts over. **VR Settings > Interface > Wrist > Map grab hint** turns it off; the pull works the same either way.

The label above the compass shows your current **act (I-V)** and **area name**,
including named dungeon floors. It follows the same wrist/palm placement and
visibility as navigation, and updates when you cross a boundary or use a waypoint
or portal. Area names use the game's current language. While location data is
unavailable, the label says **Location unavailable** instead of retaining the
previous area. The label and compass can still appear while map capture is unavailable.

A slim bronze **compass** sits above the minimap. Its fixed
center marker shows your facing direction; **N** is the top of the native map,
with **E/S/W** and diagonal bearings around it. Physical turns, stick turns and
recenter use the same orientation as the stereo camera. Looking straight down
retains the last reliable horizontal head direction so the bearings do not flip.
Wrist placement uses the watch gesture. Palm placement uses the same deliberate
palm-up hold and casting guards as health/mana below. Both navigation elements
hide while a wheel or menu is open; low-resource alerts never summon them.
The compass shows direction only; it does not add destination or quest markers.

**VR Settings > Interface > Wrist > Life and mana** offers **Wrist** (default),
**Palm**, **Wrist or palm**, or **Off**. Click **Apply** to save. Palm mode puts the
health/mana and XP display just above your left palm: raise it in front of you,
turn the palm upward toward your eyes, and hold for a quarter second. Release
the left trigger and grip; casting with that hand hides the display. Lower or
turn your hand to hide it. Losing left-hand tracking or opening a menu hides it
and requires a new deliberate hold. Navigation has its own location setting, so
you can keep health/mana on the wrist and navigation in the palm, or vice versa.

**VR Settings > Interface > Wrist > Life and mana tilt** adjusts the angle of the hand-mounted
health, mana and XP display from **-60 to +60 degrees**, in **5-degree steps**.
Positive values lean its top edge toward you; negative values lean it away.
Click **Apply** to save and use the angle immediately. **0 degrees** restores
the original angle and is the default for existing profiles. The panel pivots
around its center on both Wrist and Palm placements (including Either).
Navigation keeps its own placement, and low-resource popups continue to face you.

**VR Settings > Interface > Wrist > Skill cooldowns** (On by default; Vin's idea from
the Discord ideas channel, 2026-11-05) puts up to three dimmed skill icons between the
orbs while those skills recharge, each one's color sweeping back until it is ready.
Glyph and motion casts of a recharging skill are refused (the refusal buzz and a grey
trail), and a light tick on that hand says when it is ready. The game thread reads the
server's own timers every 200 ms (`steamvr/skill_cooldowns.h`): each skill's own delay
(Skills.txt `localdelay`, stat 359 per skill in state 185's stat list) and the shared
delay (`globaldelay`, state 121, the Werewolf and Werebear shapeshifts), with the game's
use check deciding which skills are blocked. Log lines start `Frame skill cooldowns:`.

**Low health / mana alerts** is a separate toggle, **Off** by default. Leave it
off for gesture-only vitals. Opting in adds a brief popup near your view and
left-hand vibration below 25% health or 10% mana in spell mode. Location **Off**
suppresses these alerts too. Palm placement and gesture comfort still require
headset testing on Quest and Index controllers.

Native OpenXR gameplay hides the original flat bottom toolbar (health/mana
orbs, belt and skill buttons), including with older `hud.hide=0` profiles or
legacy camera settings that would otherwise draw it back into the view. This
is automatic and does not change your INI. Native inventory, dialogue and
other menu panels remain available; desktop/legacy camera HUD preferences
still apply outside active headset gameplay. Labels and tooltips outside the
toolbar strip remain visible. Verify both eyes and the game's different UI
safe-area sizes when testing this fix in a headset.

The game's message lines (chat, terror zone changes, "Diablo Invades
Sanctuary" and whatever else it prints in that list) are not drawn at the
left edge of your eyes. They show on a small dark panel with a bronze rim,
below the middle of your view and to the left, which stays with your head,
fades in and out and is only as big as its lines. A line stays as long as
the game keeps it, and the newest at least 8 seconds. The panel is hidden
under menus, VR Settings and the wrist chat. Its place and times are the
constants at the top of `message_panel.h`.
**VR Settings > Interface > Menus > Message panel** (`[hud]
message_panel`, On by default) turns it off; the lines then show where the
game draws them. **Configure**, beside that switch, opens a card that chooses
what the panel shows, for every character: **Chat** (`message_chat`, On: what
players write, whispers too), **Game info** (`message_game_info`, On: terror
zones, Diablo's invasion, players coming and going and every line nothing else
claims) and **Hero quotes** (`message_quotes`, Off: what your character says
of places, quests and dead bosses). Your character's short refusals ("I can't",
"Not in town", "Not enough mana") are spoken but never shown. A change counts
for new lines. `message_lines.h` tells the kinds apart: refusals and quotes by
the game's string keys, so in every game language, bare or behind the speaker
the game names ("Sorceress says: Not in town."), and chat by its form (a
name, a colon, the words; the game's whisper and shout forms).

Quest updates and level-ups no longer hang in front of your eyes. In the
headset the game's notification box ("Quest has been updated", "You've
leveled up") is hidden, and its message appears on a small card in the room
instead: about a metre ahead where you were looking, a little below eye
level. Each card stays put for 3 seconds; a level-up shows its skill-point
and stat-point cards one after the other. The text is the game's own, in its
current language. The hidden box keeps its native timing. Cards wait while
an opaque menu or VR Settings is open and are dropped after 10 seconds.
Placement, readability, and whether ≡ still opens the quest page while the
hidden box is up still need a headset check.

The Map tab preserves your selected spell and uses the native explored areas
and markers. Choose the left or right corner minimap layout in game options;
full-screen automap capture is unsupported. When neither the wrist nor the Map
tab needs it, the native map returns to its prior visibility. The wrist retains
health, mana, level and XP progress with the wrist minimap turned off.

### Inventory, conversations and trading in VR

The tabbed character menu (inventory, character, skill tree, quests, options
and every other tab, with its dialogs and a cube opened from the inventory) is
held in your hand instead: see "The menu on leather" below. The other native
in-game menus share a room-anchored surface in front of you. The stash, trade,
merchant and waypoint surfaces (and a cube beside the stash) use one opaque
black background in both eyes. Dialogue and journal panels retain the world
backdrop, including any enabled sky, fog and cave ceiling effects. Opening an
NPC conversation or continuing its speech keeps those effects visible; entering
a merchant, stash or waypoint retains the shared black management background.
NPC choices and story text retain the complete native canvas, using the same
fitted surface and laser coordinates on all supported controllers. Their
placement stays fixed when speech ends and choices return. The previous
widget-based magnified crop was removed because it cut off choices after a
VR resize. Setup installs the game's own layouts of the choices and the speech at
1.5 times their stock size (`install.py`, `npc_dialog_layouts`), so the game draws
them larger and sharp.
Inventory/equipment, NPC
choices and speech, shops, stash, cube, waypoint, skills and character panels
retain D2R's original artwork, text, prices, grids and tooltips. Inventory and
shop panes keep their native relative positions; hovering a comparison tooltip
does not resize or move the surface. The quest log retains its handheld/pinned
placement. Title and character-selection screens keep the existing flat panel.

Talking to an NPC stops you. Press A on an NPC while walking and you stop at
the press: the left stick is let go for that moment (the game's own stop, as
when you release it) and A reaches the game 50 ms later, so the conversation
opens with you standing. Once a conversation is up the game takes no walk at
all, so the hero used to carry on to the point the stick had set, round the
NPC where it did not block the way. A on items, chests and doors, and A while
standing, are as before. Log: `vrcam: NPC talk: A on an NPC while walking ...`
(developer builds also log how far you moved after the conversation opened).

| Native panel action | Control |
|---|---|
| Open the tabbed character menu | Left primary face button during gameplay; native X in menus |
| Hover, select, pick up/place, drag | Right laser + right trigger; native click/drag behavior |
| Context action (native right-click) | Left Grip + Right Trigger while pointing; action depends on the item and panel |
| Native menu navigation | Sticks or face buttons; triggers and grips map LT/RT/LB/RB in native navigation |
| Native Ctrl modifier | Hold left trigger while clicking |
| Native Shift modifier | Hold right grip while clicking |
| Push / pull the panel | Point at it, hold right grip and move that hand toward or away from you; release to leave it there |
| Back / close | Right B, or the native close button |

Game menus push and pull only: the panel moves nearer or farther by exactly
the hand's travel toward or away from it, between 0.40 m and 1.50 m, and
ignores sideways, vertical and turning movement. It starts only when the right
laser is on the panel and the hand travels 3 cm toward or away before any
click, so a still grip followed by a trigger click stays a native Shift-click;
a trigger squeezed while moving does nothing until released. The laser and
clicks follow the moved panel. Every in-game and main/title menu reopens at
that distance until the game is restarted or **VR Settings > Interface > Menus > Menu
distance** is changed. The handheld quest log keeps its left-grip placement.

### Cinematics on a screen in the world

The game's cinematics (the logos and the intro, the act videos, the ending, and
the main menu's Cinematics) play on a curved screen in the world, like a VR video
player's (`[cinema] curved=0`: flat; flat anyway where the runtime has no cylinder
layers or under Wine): placed straight
ahead at eye height as one starts, 5 m away and 6 m wide (about 62 degrees
across, the whole film in view; the owner tried 12 m at 3 m on 2026-11-12 and
found it too big and too close), with the film's own 16:9 shape, black around it, and still while you
look round. Both eyes see the same picture on it, so it stands at its distance
like a real screen. The game's sound plays as it does on the desktop. F11 places
the screen in front of you again. Hold the game's skip button (or press it, as
the game asks) on the controllers to skip; the laser shows only while pointed at
the screen, and grabbing does not move it.

D2R draws a cinematic as an interface widget and draws no world meanwhile.
MoviePlayerWidget fits the film, centred, into the size the engine's canvas query
gives it. Native, that is the physical window, so the film lay at the window's
size in the top left of the VR picture and was cut off wherever the window is
bigger than the picture (owner 2026-12-12: a 2560x1440 window over a 1536x1536
picture lost the film's right 40%; the game never drew it). The mod answers the
movie's two size calls with the interface's 16:9 band, as it does the interface
(`VR_RESOLUTION.md`), so the film fills the band at the top of the picture and the
screen shows that band. On the curved screen, `width` is the length of the arc
and the screen's axis stands through your eyes where it was placed, so every part
of the film is the same distance away; the laser follows the curve. Meanwhile: in a game
the headset used to show no picture at all while one played (the picture went
to one eye's slot and the other never came). The mod tells a cinematic from the
game's own interface messages: `MoviePlayerMessage` `Play` starts one;
`Cinematics` `MovieComplete` or `Close`, `MoviePlayerMessage` `Cancel` or
`PlayLooped` (the title screen's loop, a menu), a movie panel closed, every
panel unloaded or a front-end navigation ends it. In a game, the world drawn
again for 0.75 s (2 s after the start) also ends one whose end message was
missed, and nothing lasts past 12 minutes. No game build or code bytes are
assumed. `[cinema] enabled=0` in `d2r_pcvr.ini` leaves cinematics as they were;
`distance` and `width` (metres) set the screen. Logs: `Frame cinema:`.

After the last video of a difficulty the game shows a picture with an OK button
(`EndScreenPanel` in a classic game, `EndScreenPanelExpansion` after Baal). It is a
panel in front of you against black, as wide in the view as the cinema screen;
press A, or point the laser at OK and pull the trigger. Before, it was drawn over
the top of each eye, cut off, with the black world below it (owner 2026-12-21).
OK leaves the game without closing the panel, so the HUD being unloaded or the
main menu opening ends it. Logs: `Frame panels: the end screen`.

### The menu on leather

Reach your **left hand over your left shoulder** and grip (as if pulling a
rolled hide from a pack) to open the tabbed menu; Left Grip + left stick click
and the wheel's INVENTORY open it too. It comes up pinned to a stretched animal
hide (the one drying on the Rogue Encampment's farm racks, read from your own
game at install) strapped to your left hand, and the world stays in view all
round it: no black backdrop. You hold the hide at the menu's left edge; its
neck and legs reach past your fist. The hide follows the hand whether or not
you hold the grip, until the menu closes (Right B, its close button, putting it
**back over your left shoulder** - reach there and grip again, the way it came out - or
anything that closes the native menu); then it is gone. Putting it away leaves it open
while an item is on the cursor (log: `Frame leather: put away over the left shoulder`). Below the menu's hint row sits a
small stone **Advanced Stats** button (three gold bars), the same one the room
panel shows when the leather is off: laser + trigger sends the game one View
press, a button VR controllers lack (log:
`Frame panels: Advanced Stats button - View sent to the game`). On the Character page, offline,
a stone **Reset Skills & Stats** button sits in the lower right: one pull asks **Confirm?**, a
second has the game reset every stat and skill point. The mod makes one Token of Absolution in a
free inventory square and uses it at once, so the game's own reset runs; a token the game does not
consume (a Classic character) is removed again (log: `Frame respec: ...`). Right B goes to the game first,
so a cube, a dialog or the options pages still step back one at a time; a press
the game leaves unanswered for a quarter of a second, with only the menu and
its pages open and nothing on the cursor, closes the menu (the log:
`gamestate: B on the leather went unanswered by the game ...`). The right laser and every native
control work on it as on the room panel, Left Grip + Right Trigger included
(the left grip is free while the sheet is strapped on). The **left stick walks** and the
**right stick turns** while the menu is held (Leather or Menu only), as in
play (neither moves the menu's controller cursor). Under the menu the walk is the game's own
walk toward a point a few cells ahead; letting go of the stick stops the hero at once, on the
next cell on his way, also when the menu shuts as you let go, and a stop the game did not take
is sent again (log: `vrcam: walking with the tabbed menu on the leather: stick let go - the hero
went on ... cells`); the right laser and the face buttons
work the menu (the right stick is all turning while it is held). An item picked
up with the laser (a click, as ever) and then **clicked outside the menu** - a trigger pull off
the menu's art, on or past the hide - drops to the ground, as in flat D2R: the mod presses the
controller menu's own Drop (X) for the item held (logs: `Frame panels: item let go outside the
menu - X ...`, then whether it dropped; a pull off the menu that did not drop says why). The **life / mana / XP panel comes with it**,
above the menu (unless its VR Settings location is Off); the minimap does not (the game's map
is never kept open under a menu). Nothing else is drawn over it: quest and level-up cards wait until it
closes, and the wrist and palm displays themselves are hidden while a menu is open, as before.

The menu's 16:9 band is on the hide, on the middle of its body, and the
game's translucent dim under the menu is taken out of it, so the hide shows
round the menu's own art, as is the panel's faint black drop shadow. Below
the band the rest of the game's canvas is shown too, clear but for what runs
past the menu's foot: the tooltip of a skill or item low on the menu (with a
skill's synergies) carries on over the hide instead of being cut off at the band. The hide
itself goes to the headset premultiplied: nothing of its rectangle shows round
it. The game also leaves the world unpainted behind its opaque menu panel (one
draw stamps the panel's rectangle into the scene's stencil); while the leather
is out the mod binds a copy of that draw that writes no stencil, so the world
behind the hide is whole (log: `Frame leather: the game's menu stencil stamp
found ...`). Opening the cube from the inventory
keeps it on the leather; the stash, merchants, trade, gambling, imbue, hiring,
waypoints and NPC talk keep the room panel. While the sheet is held, the left
hand's own weapon or shield is hidden, as with the quest log. With **Left-handed** on it is all the
other way round: the sheet is held in the right hand by the menu's right edge,
the right hand reaches over the right shoulder to take it out or put it away,
and the left controller's laser works on it.

**VR Settings > Interface > Menus > Menu distance** carries **Hold menu** on its right half:
**Leather** (the default), **Menu only** (the same menu held in your left hand with
no hide: the fist holds the menu's own left edge, and the shoulder reach, walking
and the Advanced Stats button work the same) or **Off** (the tabbed menu in front of
you against black as before, with no shoulder reach). It applies at Apply.

The installer cuts the hide out of the game's own colour map
(`act1_town_farming_pelt_hanging_b`) into `d2rloader\plugins\d2r_vr_leather`
(`prepare_leather.py`); it is never shipped with the mod. Without that cache the
menu sits on a painted stand-in hide. Settings, live in `[interactions]`:

```ini
[interactions]
leather_menu=1      ; Hold menu: 1 Leather, 2 Menu only (no hide), 0 Off (the room panel, no shoulder reach)
leather_menu_width=0.57  ; the menu across, metres (0.30 to 0.90); the hide is sized round it (about 0.83 m)
leather_tilt=0      ; degrees leaned back toward you from the quest log's angle (-45 to 60)
leather_world=1     ; 0: the old black backdrop behind the leather (if the eyes disagree)
leather_backdrop=0  ; 1: keep the game's translucent dim under the menu on the hide
```

The log notes `Frame leather: the game's hide, ...` (or `... the painted
stand-in`) once at start, `Frame panels: tabbed menu on the leather, left hand
(...)` when it opens and `Frame leather: menu band ...` when the part of the
canvas on the hide changes. Still needs a headset check: whether the world behind matches
in both eyes (on 2026-10-09 the transparent tabbed-menu background differed
between eyes, which is why the room panel went black), readability at arm's
length and tooltips near the band's lower edge. The cube from the inventory
shares the tabbed menu's band (fixed after v0.3.29, where it showed cut off).

The VR Settings panel is grabbed like a real window with the same right grip:
the point you grabbed stays on the end of the laser. Moving the hand without
turning it slides the panel 1:1 (up, down, left, right, nearer, farther);
tilting the controller up/down or turning it left/right swings the panel
around your hand by the same angle, but it never rolls. Tilt stops at 60
degrees and the panel stays 0.40 m to 1.50 m from your head.
It reopens in the same place relative to where you face until restart.

Sticks/face buttons select native menu navigation without an idle laser stealing
focus. Release native controls and deliberately move the ray across the surface
to return to laser input. Dragging retains pointer ownership. All player-facing
Quest and Frame mappings are in [CONTROLS.md](../CONTROLS.md).

For the native quick-drop shortcut, point at an inventory item, hold **Left
Trigger**, then click **Right Trigger** (Ctrl-click). With inventory alone this
requests a ground drop; vendor/stash contexts instead sell/transfer. The modifier
is wired; this particular action still needs headset verification.

D2R handles all moves, equips, purchases, sales, prices and confirmation dialogs.
The menu button opens the native tabbed container directly; inventory, character,
skills and other pages are selected through its tabs. Back is no longer needed
to reach that container from a detached inventory page. If the game starts in
keyboard/mouse mode, the same button requests controller mode first and waits
for the native layout switch before opening the tabs; no thumbstick click is
required.
No item or save data is edited by this presentation layer. Keep the game window
focused. Movement and combat input are suspended while a panel is open; the world
continues rendering and follows the game's own pause rules. A trigger held on
entry must be released before clicking. Briefly missing the surface during a
drag retains the held button; tracking/focus loss releases it. If native UI
capture or conversion is unavailable, the existing flat menu is retained.

Laser input retains an already active controller layout. Native UI pointer
events and hover updates temporarily use mouse widget behavior on the dispatch
thread; rendering and nested panel-open messages keep the actual input mode.
All laser UI events are consumed, including clicks on empty panel space. A
separate map-click guard blocks gameplay clicks while menus own input. Queued
button releases stay protected briefly after a menu closes; ownership expires
after VR relinquishes the pointer. The adapter requires matching native input
signatures. Desktop input outside VR retains automatic layout switching.
Native item operations with this routing still need an in-game check. The SDR
UI texture is converted from sRGB to linear light with coverage preserved for
the XR panel. Its original resolution is retained. A verified final composite
uses only the world image in both eyes while the shared menu layer is visible;
the native UI texture is not cleared underneath the game's compositor.

The build and GPU conversion/input tests cover this implementation. First
in-headset checks of menu placement, tooltips and native item operations remain
pending.

### In-headset VR settings

The panel opens in front of the headset and stays in room space. A rail on its
left lists **Presets** (grayed out for now: presets come in a later update) and eleven pages; **Guide** and **What's new** open from
the links at its top right. Point the right laser at anything to read about it
on the help card under the rows, and pull the trigger to press. A number (cm,
m/s, %, degrees, distances) has a bar: grab its value and drag left or right,
or step it with - and +; it stops at its ends. A short list shows every choice as a
chip: one press picks. A longer list, and a color, shows its value between < and >,
which step and go round from the last choice to the first; pressing the value opens
all the choices over the page (colors as a grid of dots with By range or Off above):
one press picks, and pointing away, pressing outside it or Right B closes it unchanged. Every control takes a
press anywhere in its row's height. Changes stay a draft until
**Apply**; **Close** with a draft asks first (Discard, Keep editing, or Apply and
close). A changed row's card offers **Undo** and **Default**, and **Reset page**
sets the page's rows back to their defaults, with **Undo reset** for 6 seconds.

| Page | Contents |
|---|---|
| Presets | Coming in a later update: the tab is grayed out and its card says so. Each preset will set only the rows it lists |
| Gameplay > Combat | Motion combat, swing and stab speed to hit, skills on your moves (melee skills on a landed strike, Smite on a bash, arrow skills on a release), skill icons on weapons and thrown weapon lift |
| Gameplay > Targeting | Whether skills go to the aimed monster, spell aim assist, keeping spell shots level, aiming a staff along the arm, aiming with your view (the eyes' 17-degree tunnel, the hands within 30 degrees of your head, a raised hand aiming alone) with **Eyes** (Aim with your eyes) beside it on a headset that shares eye tracking, the arrow path line, where ground skills land (the game's aim, where you point or the aimed monster) and landing circles. Every option that changes how a cast aims is Off (Game's aim) by default, except Spell aim assist (Strong) |
| Gameplay > Shield | Bash speed to hit, the guard strain shadow (On or Off), and where a held shield sits on the forearm: along, out and across (all 0 by default), wrist turn and roll |
| Gameplay > Monsters | Offline difficulty, monster sight range and the smarter mercenary with **Commands** beside it |
| Gameplay > Physics | Rolling bottles, knockable props, pushable bodies, and monsters' and townsfolk's heads turning to you |
| Comfort > Moving | Smooth turning with its snap angle or turn speed, and movement speed |
| Comfort > Body | Seated play, **Height and arm span** (**Calibrate body**, **Set eye height**) with the **T cross to calibrate** switch under it (standing only), and the belt's height and reach |
| Controls > Hands | **Walk direction**, **Left-handed (experimental)** (mirrors the hands, buttons, sticks, menu laser, wrist HUD, held menu, class motions and the words that name them), **Sticks stay right-handed** under it while it is on (the left stick still walks and the right one turns; Off by default), **Stick toggle** and button names |
| Controls > Vibration | Overall vibration and separate melee, short melee taps, bow draw, bow/throw release, spell, loot/potion/menu and alert strengths; **Feel it** on a row's card |
| Interface > Wrist | Life and mana location and tilt, skill cooldowns between the orbs, map and compass location, map view (Isometric, Top-down, Full map or Full top-down), turning the map with you, buffs and companions |
| Interface > Menus | Menu distance with **Hold menu** beside it (Leather by default: the tabbed menu on a hide in your left hand; Menu only: no hide; Off) and item details delay |
| Interface > Labels | Loot name size with **Loot pick** beside it and health bars |
| Interface > Beams | Rarity, rune, magic-find and base filters, including tiers and Runewords only, and the **Corpse beam** (On by default) |
| Interface > Outlines | The aimed monster's outline: its strength, which hands show it, and each hand's outline color (By range or one color, shown as a swatch) |
| Interface > Warnings | The low life and mana alert, heartbeat, blood on the visor and wiping it, and Arcane Decay's low mana warning with its fade, starting level and strength |
| Graphics > Performance | Eyes drawn per frame (Both / One by turns, One by turns by default), render resolution (Headset size by default), lower detail at edges (Off / Fixed / Eye tracked) and its edge detail reduction, terrain and scenery distances with **Big objects** beside Scenery distance (600 by default). Under them, the readout: the actual VR source size, a Defer GPU wait button while frames wait for the GPU, warnings while the game's Vertical Sync is on or its anti-aliasing is not FXAA, each second's frame rate and where the frame's time goes, whether the CPU's part fits the headset's frame, and the game's own graphics options |
| Graphics > Frames | Eyes drawn per frame on top, the same setting as on Performance; frame generation (experimental: Off / FidelityFX / NVIDIA, grayed on One by turns with a line saying why, with what OFXR Bridge is doing under its label), NVIDIA's flow quality and scale while NVIDIA is chosen, and the same readout, where Defer GPU wait has its button |
| Graphics > Optimization | **Effects quality** (Full to Max speed, Medium by default), **Proximity effect optimization** (far effects with less detail: Off / Light / Medium / Heavy, Light by default), **Lens culling** (Off by default, levels 1 to 8: the edges your lenses hide are not drawn; choose a lower level if you see black edges, and Off for streams and videos) and **Culling optimization** (one switch, Off by default: skips models and shadows outside your view and does less work for the eye not drawn), and **Memory saver** (Off by default, frees about 500 MB of graphics memory on any card; turning it On or Off may freeze the game for a while), with the same frame times under them |
| Graphics > Environment | Outdoor sky, distance fog with its **Fog distance** beside it while the fog is on (where it is complete, 100-1200 units, 600 by default), dungeon ceilings with **Torches** (Dungeon torchlight) beside them (the game's own torches and braziers lighting the dungeon around them; Off by default, as finding them scans the game's memory every 1.5 s), the experimental Sorceress spell glow on hands (Off by default) and the torch club's flame (On; its light stays when it is off), **Additional effects** with a switch each for **Weapon stains** (the wear too) and **Kill effects** (both On by default), and **Echo** (Game's own / More / Strong, More by default): how loud the game's own echo of the place is. |
| Guide | Left/right controller reference for movement, menus, melee, bow, spells, potions and game menus, in the button names Controls > Hands > Button names chooses |
| What's new | The last published release's notes, read-only; a long release pages them, 12 lines a page, with **Previous** and **Next** |
| More | Shown (a band link with a count) only while a setting has no place in the menu yet, such as one added since the menu was last sorted: its own label and help, 8 rows a page. A setting like that whose ini section has an owner page (sky, fog, ceiling and torch: Environment; render and stereo: Performance; haptics: Vibration; hud: Menus; bow: Targeting; turn: Moving; calibration: Body) shows in that page's New section instead, while the page has room |

Pages show only the rows that can apply to the character the panel is open
for. Another class's rows are left out:
- spell glow on hands is the Sorceress's;
- Ground skill aim and Landing circles are for the Sorceress, Assassin, Druid and Necromancer;
- the arrow path line is the Amazon's, or any class's with a bow in hand;
- staff aim is the Sorceress's and Druid's, or any class's with a staff in hand.

**Skills go to the aimed monster** offers Spells, Bow skills or Both to an
Amazon. Other classes see **Spells go to the aimed monster**, On or Off, and
keep the Amazon's bow skills choice. Guided Arrow is handed the aimed monster
whatever this says, Off included, so it homes on it (owner, 2026-11-08: "that's
the whole point of this skill"); with no monster aimed it flies as before. The
target scan runs while a bow is ready with Guided Arrow as its skill. Charge too
(owner, 2026-11-09): it runs to the aimed monster whatever this says, and where
it is pointed with none aimed; the scan runs while a Paladin plays. Rows that only matter with another
row's choice also stay hidden until they do:
- Outlines shown and both hands' outline colors while Monster outline is Off;
- Landing circles while Ground skill aim is Game's aim;
- Aim with your view until the outline, Skills go to the aimed monster or
  Ground skill aim on Monster is on, and Aim with your eyes beside it only on
  a headset that shares eye tracking;
- Edge detail reduction while Lower detail at edges is Off;
- the snap angle or smooth turn speed of the turning mode not chosen;
- the standing belt drop while seated;
- Wipe blood by hand without blood on the visor;
- Fog distance while Distance fog is Off;
- NVIDIA flow quality and NVIDIA flow scale (under Frame generation) unless Frame generation is NVIDIA;
- Defer GPU wait once it is On (the menu only turns it on).

Frame generation's rows are the exception: while Eyes drawn per frame is One by turns they stay on
Graphics > Frames, grayed, with a line saying why, and Eyes drawn per frame sits above them.

Each setting has its own row: the left and right hand's outline colors are
separate rows. Some settings sit on the right of the row they belong to, such as
Menu distance's **Hold menu**, Distance fog's **Fog distance** and Scenery
distance's **Big objects**. **Stick toggle** has its own row on Controls > Hands.
A switch there flips on a press; a distance's box opens the list of its values.
The title and
character screens show every class's rows.

**Big objects** (Graphics > Performance > Draw distance, beside Scenery distance; 600 by default; experimental)
keeps the game's own trees, houses and walls drawn past the object draw
distance. The game stops drawing every model - houses, props, monsters - once it
is farther from you across the ground than the object draw distance. With Big
objects a model's distance grows with its size, its height or half its width,
thirty times over, up to the setting (300-1000 units or Off, `[render] big_radius`): a
20-unit tree stays drawn to 600 units, while a stone or a tuft of grass keeps the
object draw distance. The game builds models only in the rooms it keeps, so
Terrain draw distance 3 or more is needed for anything to show farther (6 by default). It costs
frames where there are many big models, in forests and towns.

**Joined dungeon rooms** (`[render] room_stitch`, on by default). D2R gives each
room its height when it builds it, lined up with one already-built neighbour:
yours if you stand next to it, otherwise whichever gives the largest height.
From the game's own camera a room's height is invisible (it slides the room
along the line of sight). In first person, every border it did not line up
with was a step, with the next room hanging above or below over a black void.
Rooms are built up to six rooms out, so that was most of them. Now each room
lines up with its built neighbour nearest the room you are in, so floors join
along the way you come. Stairs and slopes inside rooms are untouched, and
monsters, missiles and items follow on their own. Where a level loops back on
itself (a drop with no stairs that you can also walk round to), one step
remains, on the far side of the loop. 0 = the game's own pick.

Outdoor levels are built of premade pieces, each placed as one model over several
rooms (`[render] room_stitch_pieces`, on by default). When you enter a room whose
border with the next one does not meet, the game places that piece again at a
new height, but writes it down for only one of its rooms; the borders checked
afterwards went by the old height of the others, so whole sections of the Bloody
Foothills stood a step above or below the ground next to them. Now every room of
a piece takes the height the piece is placed at, and a piece's height is matched
to neighbours of other pieces only. 0 = the game's own bookkeeping.

Added indoor fog defaults to **Off** for new profiles, preserving the game's
own lighting and effects, including Tyrael's wings. Outdoor fog keeps its
existing setting. There is currently no indoor-fog toggle in VR Settings.
Existing saved `[fog] caves` choices are preserved when updating. The River
of Flame gets no added fog either, though it is open air: its lava's own glow
and haze stay the game's. `[fog] no_fog_areas` lists such areas by biome name
(`act4_lava` by default; empty puts the fog back there).

**VR Settings > Controls > Vibration** tunes vibration for different controllers. Each strength
ranges from **0% (Off) to 200%**, in **10% steps**, with **100%** as the default.
Overall vibration multiplies the category strength: 50% overall and 50% bow draw
produce 25% of the original draw amplitude. The controller's maximum amplitude
still limits strong pulses. **Short melee taps** is **Off by default**: weapon
impacts use a 90 ms tap to make contact easier to feel during fast swings;
shield impacts retain their 45 ms tap. Both use the controller's preferred
frequency. Turn it On for the original 10 ms / 180 Hz tap on either hand.

Pointing at a strength row shows **Feel it** on its help card: a sample of that
action at the strength shown, unsaved edits included, on the hands the action
uses in play. A test is a sample, not a simulated gameplay action.
**Apply** saves and updates gameplay feedback; **Close** asks before it drops unsaved edits.
Muting a category stops its active vibration; Overall Off stops both controllers.
Bow draw covers string proximity, nocking, pulling and full draw. Bow/throw release
covers shooting and throwing. Melee covers weapon and shield impacts. Interactions
cover loot, potions, holsters and menu feedback. Resource alerts still require
**Interface > Warnings > Low life and mana alert** to be enabled for automatic warnings.

Supported independent hand spells now give one brief pulse on the casting hand
after a spell successfully creates its projectiles. A volley gives one pulse,
and a refused cast gives none. Feedback is discarded when stale, inactive or from
another character session. The **Spell casts** setting controls this pulse.
Settings are stored under `[haptics]` as `strength`, `melee`, `bow_draw`,
`bow_release`, `spells`, `interactions` and `alerts`; missing strength keys default
to 100. `[haptics] short_melee=0` selects the longer tap; `1` selects the short tap.

**Hit feel by target** (in the Short melee taps row as **By target**, `[haptics] hit_patterns`,
On by default) makes a weapon hit feel like what it struck. Each is a short sequence of
pulses on the usual vibration path, so **Melee hits** and **Overall vibration** scale every
step, and the rhythm differs as well as the pitch because some controllers ignore pitch:

| Struck | Feel | Pulses (strength / ms / Hz, at ms after contact) |
| --- | --- | --- |
| Flesh (any living monster, demons included) | one long thud | 0.95 / 90 (45 on the left hand) |
| Bone: skeletons, zombies, mummies (the game's low undead) | three short clicks, each weaker | 0.95 / 25 / 240 at 0, 0.55 / 20 / 240 at 45, 0.35 / 20 / 240 at 85 |
| Spirit: ghosts and wraiths (flying high undead) | a soft swell, nothing solid | 0.22 / 40 / 60 at 0, 0.40 / 60 / 60 at 40, 0.18 / 50 / 60 at 100 |
| Container: a pot, urn, barrel or crate that breaks | a crack, then a long low crumble | 1.0 / 35 / 170 at 0, 0.40 / 110 / 70 at 45 |
| Shield block | one tap | 0.95 / 45 |
| Parry | two sharp ringing taps | 1.0 / 20 / 250 at 0, 0.60 / 35 / 250 at 50 |

The monster's kind comes from the game's own monster record (the undead and flying flags);
it names no stone or metal, so none is invented, and walls are not felt because weapon
contact with a wall is not detected. Short melee taps keeps each rhythm with every step cut
to 10 ms / 180 Hz. Off gives every hit the single tap. The log's `Frame haptics impact:
surface=...` line (once a second per surface) names what was struck, the pattern and the
monster's flags.

**Felt heartbeat** (**Interface > Warnings**, in the Heartbeat starts at row as **Felt**,
`[haptics] heartbeat`, On by default) beats in both controllers with the low-life heartbeat:
a lub (0.30 strength for 45 ms at the first step, to 0.80 for 60 ms below 10% life) and a
softer dub (0.20 / 35 ms to 0.55 / 45 ms) about a third of a beat later, at the sound's own
tempo (77.5 beats a minute at the first step with the default start, 115 below 10%). It starts
at **Heartbeat starts at** (60% when that is Off), winds down as the sound does, and
beats on after the visor is wiped. It stops at once in a menu, VR Settings or body calibration and when
you die. **Low life and mana alerts** and **Overall vibration** scale it; a weaker beat
never cuts a landed melee tap short. The sound keeps its own clock, so the two share a tempo but
are not locked beat for beat. The log's `Frame haptics heartbeat: started ...` and `stopped
(...)` lines mark it, with a `beating` line every 5 seconds.

Click **Apply** to save changed values to `mods/D2R-PCVR/d2rloader/plugins/d2r_pcvr.ini` and
reload them live. Closing without Apply discards pending edits. The first Apply
creates `d2r_pcvr.ini.before-vr-menu`; later saves retain that original backup.
Unrelated INI entries are preserved. A conflicting external edit reloads the
current values instead of overwriting them. Reset eye height is immediate and
does not require Apply. The Guide is a reference, not a binding editor.

Movement and combat inputs are blocked while the panel is open; **the world
continues running**. Release held triggers/grips before resuming gameplay. The
settings laser never sends a native game click. The panel remains accessible
when motion combat is off and from the title/character screen while XR is active.

Eye-tracked shading requires runtime support, permission and valid gaze. Missing
gaze uses full quality; unsupported VRS also renders at full quality. The menu
does not change runtime privacy permissions. DLSS, textures and shadows stay in
the game's **Options → Video**. **VR render resolution** selects the game's
source size independently of the physical monitor. See [resolution settings
and testing notes](VR_RESOLUTION.md). There is no control rebinding here.

First headset check: open/close from the shortcut, then from the wheel; visit all
six tabs and reset height; cancel an edit and confirm it is discarded; Apply
a turn-mode change and confirm it persists on reopening; disable motion combat
and reopen with the shortcut; switch foveation off/fixed/eye tracked and check
clarity and gaze status. Confirm no menu click attacks, drinks or swaps a weapon,
including a held trigger across closing or tracking loss. Also check native
inventory/journal controls after closing. Synthetic previews and automated
tests do not establish headset readability, laser alignment or stereo behavior.

To assign skills without a gamepad, hold **Left Y**, point at **EDIT SKILLS**
and click the right trigger. Choose any of the eight wheel slots, then choose
an available skill from the icon list. **PREVIOUS/NEXT** changes pages;
**CLEAR SLOT** removes the chosen binding. Keep Y held during editing, release
the trigger between clicks, then use **DONE** or release Y when finished.
Right B cancels. Editing blocks movement and combat, and choosing a skill does
not cast it. Only a confirmed native readback shows **Assigned**.

The catalog contains the character's learned and item-granted active abilities;
passives and unlearned skills are excluded. The Town Portal scroll/tome sources
use the game's combined controller shortcut. Edits target the current native
weapon-set binding bank. D2R applies its normal duplicate-slot rules (assigning
the same skill can clear its previous slot) and saves bindings normally.
If equipment, session or the selected slot changes before applying, the edit is
refused; choose the slot again. Headset assignment/persistence checks remain pending.

The wheel uses the eight existing native controller assignments: **B, X, Y, RB**
and four **LT +** variants. The wheel reads saved controller bindings even after
mouse/keyboard menu input; assigned icons begin loading before the wheel opens.
The native binding stays visible above every skill icon, including while editing.
All four **LT +** slots can be edited with the same slot → skill picker; the skill
picker title names the chosen native binding. The native controller UI can also
assign these slots. Names come from the game; unreadable assignments show Unknown. A known
unassigned slot is disabled. A lit slot indicates a present assignment, not a
promise that mana, charges or cooldown permit casting. Native spell icons come
from the local game cache, except Kick: its game icon is an empty plate, so it
uses new art embedded in the mod (`assets/kick-icon.png`). Charge/cooldown
counts remain pending. Slots run clockwise from the upper-right segment.
Equipment icons follow the live weapon
sets and next potion in each belt column, including potion tiers. Empty slots
show no item icon. The generated stone-and-bronze frame supplies background and
selection highlights; native icons keep their original art. Selecting closes
the wheel and latches it until Y is released;
release the selection trigger before casting. **BASIC ATTACK** restores the basic
right-trigger attack or physical bow controls. Free melee swings remain
available with a skill selected, pausing during casting, menus or potion handling.

There is no left-trigger quick-cast layer. Each hand casts its own wheel
skills, aimed with that hand: its trigger, its two face buttons, and the same
hand's grip plus a face button for two more. Hold the input for the native
repeat/channel behavior; release it to stop. The slots, the native gamepad
bindings behind them and what happens when both hands cast at once are in
[hand skill layouts](../CONTROLS.md#hand-skill-layouts).

Equipping a different melee weapon or bow selects weapon mode. Javelins,
throwing knives and throwing axes swing with the right trigger released and
throw by hand with it held (see the controls table above).
Full 3D spell projectiles, reliable terrain-aware destinations and spell-family
adapters remain pending behind the same simple point-and-trigger control.

The belt displays the native next item in each column using its original 3D
model and mipmapped texture, including all five healing/mana tiers and both
rejuvenation tiers. Stock it through the native Inventory panel. Bigger equipped
belts supply extra rows behind the same four grab positions, up to four items
per column; the count includes those reserves. The next native item appears
after consumption. The wheel uses/grabs existing contents rather than assigning
items. Bottles stay upright at the waist and follow the held grip
in six degrees of freedom. A 90-degree local pitch correction keeps grabbed
bottles upright in either hand; drinking checks use the same corrected opening.
Reach highlights the nearest occupied slot; a grab
moves that bottle off the belt into the hand without consuming it. Empty columns
have no bottle. A refill/reorder cancels an unspent grab. The held model keeps its
captured identity even after automatic refill. It darkens only after the
native item disappears. A request, grab haptic or mouse click is not proof of
consumption. A refused attempt never automatically retries. Confirm HP/mana and
belt changes in the first test. Success feedback is brief and a grab consumes
at most once. Weapon swaps similarly wait for the observed equipment set.

A Health, Rejuvenation, Antidote or Thawing bottle released with a deliberate throwing motion,
away from its belt slot, flies on a ballistic arc and lands on the world floor.
Its launch velocity is 1:1 with the hand: the fastest controller velocity the
OpenXR runtime reported in the last 0.12 s before the grip opened (pose
differences only when the runtime reports none), capped at 20 m/s, plus your
own speed through the world when running or walking (measured from the
player's position frame to frame, smoothed over 0.1 s; a waypoint, portal or
other jump faster than 10 m/s is not counted). Running never turns a slow
release into a throw: that still depends on the hand alone. Once released
it is in the world: its arc is integrated in world metres from the release frame,
against the floor height under the player at release, so walking, turning or
recentering afterwards never carries it along. With bottle physics on
(`[interactions] bottle_physics`, the default) the bottle flies as a body in the
same Box3D world as the dropped bottles and the level's props, spinning with
your hand's last turn. It stops at the game's walls, can land on a table or
shelf surface, knocks props it reaches, and lands wherever it first touches
anything. Your own weapons and fists never touch it. If the physics world
cannot take it at that moment (another floor while props are still moving),
it flies the arc above; with bottle physics off, it always does.

The landing point is checked on the game thread against the live, non-hostile
hireling. Within 4 m of its feet (`MercThrowReach`; 1.5 m until 2026-11-12), the UI thread presses the column's native
belt key while the belt's own "give to mercenary?" query (the check Shift+belt
uses) answers yes for that one press only, so the native mercenary use, voice
line and rules apply. It is confirmed by the item leaving the belt. If that
query cannot be answered (hook unavailable or its native gate set) nothing is
pressed, so a throw never becomes your drink. A miss, a dead or absent
mercenary or a changed belt sends nothing and the potion stays belted. Every
landing plays the game's own glass-break sound (`object_glass_break_1`, whose
native group picks one of three variants and its HD version) at the player, and
a confirmed feed plays the game's own `healing` overlay (overlay.txt row 26) on
the merc through the native set-overlay call. Slow releases still return the
bottle; mana and stamina potions are never thrown. The log records each
landing's hireling class and distance (`Frame potion toss:`).

**Emptied bottles.** Letting go of a bottle you have drunk from no longer makes
it vanish: it leaves the hand with the hand's speed and turn and falls into the
world. It bounces and rolls on the floor under the player and stops at the
game's walls and closed doors near it, as a [Box3D](https://github.com/erincatto/box3d)
rigid body (a cylinder the model's height and width). Up to six lie in the
world; each goes after 20 seconds, or once you are 12 m away. This is purely
visual. Nothing is sent to the game, and an emptied bottle has no item behind
it. The floor is the one under you when you let go, flat like the floor
thrown potions land on, so stairs and slopes are not followed. Walls are the
game's wall cells (the same missile-barrier test as physical arrows), sampled
on the game thread around the bottle every half second and standing 6 m high.
Like the belt, the bottles draw over the scene with their own depth, so
monsters and walls do not hide them. Swords, other melee weapons, fists and
the shield knock them about: while physical melee is active, the same posed
capsule it tests creatures with moves through the physics world, pushing the
bottles it meets, and a hit gives that hand a light tick (the melee haptic
strength applies). Slow pushes roll a bottle; a hard swing sends it flying.
The shield uses a thinner capsule than its creature test. A warp or recentre
moves a weapon without sweeping it through bottles. `[interactions]
bottle_physics=0` (VR Settings > Gameplay > Physics > Roll and break bottles: Off) restores the old vanishing bottle, and thrown potions fly the old arc. The log notes each release (`Frame dropped bottles:`)
and wall sampling every ten seconds while bottles are in the world.

**Knockable props.** The level's own small props within 3 m (cups, plates,
bowls, vases, jugs, bottles, books, skulls, baskets, pails, stools, chairs,
barrels, sacks and about 80 more kinds) join the same physics world. Each stays
where the game placed it until a weapon, fist or shield passes within a
centimetre of it (a hand with no weapon, including the off hand, pushes as a
fist), or a dropped bottle or another prop reaches it. It then falls, bounces
and rolls, and freezes again where it rests. The game draws its own model
there, with its shadow, until the area loads again. The installer catalogues
these props from your game files (`d2r_vr_props`), and the plugin matches each
one by its level-preset id and position, so nothing else is ever moved. Tables
and shelves are their bounding boxes: a prop pushed off a shelf's back falls
through the cabinet. Inside a room or building (a mantle or ledge that is part
of it), the surface ends 3 cm past the row of props on it. A prop on another
prop (a cup on a plate) falls when that one is knocked away. At most 12 move at
once; a new weapon hit then freezes the one moving longest. This is purely
visual. VR Settings > Gameplay > Physics > Knock over small props (`[interactions] prop_physics`) turns it off; see [knockable
props](../docs/KNOCKABLE_PROPS.md). The log notes each weapon knock (`Frame
props: knocked a cup ...`) and a summary every ten seconds.

**Props have weight.** Each knockable prop weighs what its kind and size say
(a cup 0.2 kg, a chair 10, a barrel or a sack of grain 50-60), and your weapon
strikes with its own weight: 0.9 kg for a fist or dagger to 5 kg for a great
maul, and up to three times that in a full, fast swing. A cup flies off a
tap. A barrel stays put for a tap, rocks or slides a few centimetres from a
full sword swing, and falls over from a maul. A heavy prop stops the weapon's
body in the physics, which then slips through it; the drawn weapon follows
your hand as before. The hand feels a light tick from light things and a
hard knock and a low thud from heavy ones. A rolling bottle bounces off a
heavy prop without moving it. VR Settings > Gameplay > Physics > Props have
weight (`[interactions] prop_heft`, on by default) turns it off: every prop is
then pushed aside at the weapon's speed, as before. See
[weight](../docs/KNOCKABLE_PROPS.md#weight).

**Spells reach objects.** Your own spell missiles break the pots, urns,
baskets and barrels they pass, as arrows do, and push the small props and
dropped bottles in their way: along a bolt's flight, outward from a Fire
Ball's or a Glacial Spike's burst and from a Nova's ring. A spell cast from
the hand ends at the container it hits, as an arrow does; one the game flies
(Charged Bolt, Nova, Teeth and the rest) breaks what it crosses and flies on.
An exploding barrel explodes as when a weapon breaks it. Props move only
within the 3 m they are known in. `[interactions] spell_impacts=0` turns it
off; see [spells that reach objects](../docs/SPELL_IMPACTS.md). Not yet
tested in a headset. The log notes each one (`Frame spell impact: ...`).

**Pushable bodies.** In first person with Motion combat, your weapon, shield
or fist pushes the monsters, mercenaries and townsfolk it meets. Each
monster or townsperson within 3 m (`[bodies] radius`, 1.5-8 m) is given a body of capsules, one on each
of its larger bones (sized from its model's own per-bone boxes, learned once
per model). A weapon coming within 60 cm makes that body a ragdoll in its
own Box3D world: springs at the joints hold the animated pose between its
limbs, and a spring holds its hips to where the animation has them. A struck
limb swings away at its joint, the body leans or is shoved back (at most
30 degrees a limb and 10 cm for the body), then both spring back into the
game's animation. Each weapon or fist pushes with limited strength, so light
limbs give way and heavy bodies resist; a landed hit adds a kick. A body
whose animation has held still for a second (a corpse) is never pushed. The ragdoll follows the animation as it plays, so a
monster that runs or attacks does not lag behind it. Purely visual: where a
monster stands, its hits and your attacks are unchanged. Up to six bodies
move at once; one back on its animation with no weapon near for 1.5 s is let
go. VR Settings > Gameplay > Physics > Pushable bodies (`[interactions] body_physics`)
turns it off. A body beyond the radius costs only a look-up of its place, and is
then left alone for as long as it would take to come within the radius closing at
15 m/s (at most 2 s): each look is about fifteen guarded reads, each a system call
(a player lost 10-15 fps to them in Lut Gholein with frame generation, 2026-11-01). The log names each model's limbs once (`Frame bodies: <model>
- N limbs of M bones`), the first push each second, and a summary every ten
seconds, ending with the skeleton hook's cost: its calls for bodies, those beyond
the radius and its milliseconds a second.

**Heads turn to you.** In first person, each monster, mercenary, summon and
townsperson within about 7 m turns its head to your real head: where your
eyes are in the room, standing, crouching or leaning, not the hero's spot on
the floor. The head (with a third of the turn taken at the neck) goes up to 70
degrees to either side of where the body faces, 40 up and 30 down, and eases
there in about a quarter of a second; step behind a body (past about 105
degrees) or beyond the range and it eases back to the game's animation. A body
that has fallen over is left alone. The head is found once per model from its
bones' names (`head_bind_jnt`, `head`, `head_main_00_M_JNT` and the like) and
its bind matrices; a model with no such bone (a hydra, a bone wall) is left as
the game poses it. Purely visual: the turn is made in the pose just before it
is drawn, so who a monster attacks, where it walks and its hit box are
unchanged, and pushable bodies bend from the turned pose. VR Settings >
Gameplay > Physics > Heads turn to you (`[gameplay] look_at_you`, On by
default) turns it off. The log names each model's head once (`Frame look-at:
<model> - head ..., neck from ..., turns against ...`) and, every ten seconds a
head was turned in, a summary ending with the hook's own cost (`Frame look-at:
ten seconds: head turns=... hook N ms a second`).
Two things are told from the pose alone, with no game unit read: which way a
model faces (its bind pose is taken to face the model's +z, as the heroes'
do) and whether it is dying (a body falling over stops being followed).

**Hurt merc.** During VR gameplay the local hireling's life is sampled on the
game thread every 200 ms with the same native stat call as the wrist vitals.
Below 50% life it is tinted with the game's own `red` state (states.txt row 91,
a colour shift with no stats) through the native toggle-state call, so the game
syncs it like any other state. The game shows only the highest-priority tint
(cold 100 and poison 95 would hide red's 70), so a hook on the native colour
update applies red's own colour shift last, only on a hireling that has it; a
chilled or poisoned hurt merc still shows red. The tint clears on recovery, on death (the corpse
too), for a rehired or resurrected merc, and within about 1.5 s of leaving VR
gameplay; desktop and flat play never sample or tint. The log records each
change (`Frame merc:`).

The 18 cm bottle's opening must be within 10.5 cm of the mouth while tipped for
0.25 seconds; bringing only the controller center to the face does not count.
Release grip to return an unused bottle. The installer extracts the models
locally; if the cache cannot load, labeled flat previews remain available.
Bottles render as stereo first-person geometry with their own depth buffer;
world/arm occlusion, transparent liquid simulation and native scene lighting
are not implemented in this pass. The physical interaction awaits headset testing.

Holsters represent complete native sets I/II, including shields and quivers;
they do not move arbitrary inventory items. Native set inference still requires
a test with empty/identical sets. Item labels currently show base item codes.
Hands carrying a bottle/book hide the associated weapon; stow hides both.
These are presentation changes only. Combat is suspended while an interaction
owns input, and resumes after release.

Optional live configuration (metres below/forward/from the estimated torso):

```ini
[interactions]
seated=0
t_cross_calibrate=1
navigation_location=0
vitals_location=0
vitals_tilt=0
critical_alerts=0
waist_below_eyes=0.65
belt_forward=0.26
hip_width=0.28
holsters=1
bottle_physics=1
prop_physics=1
prop_heft=1
spell_impacts=1
body_physics=1
leather_menu=1
leather_menu_width=0.57
leather_tilt=0
leather_world=1
leather_backdrop=0
```

`vitals_location` and `navigation_location`: `0` Wrist, `1` Palm, `2` Either,
`3` Off. Older profiles without `navigation_location` start at Wrist if either
legacy `wrist_map` or `wrist_compass` is enabled, or Off if both are disabled.
An explicit navigation location takes precedence over those legacy switches.
`vitals_tilt` is the health/mana/XP panel's tilt offset in degrees, clamped to
`-60` through `60`; a missing or nonfinite value uses `0`.

Seated mode raises the waist anchors. The belt and hip holsters follow tracked
position and horizontal facing every frame, including while hands are lowered
or holding a bottle. Pitch/roll do not tilt the belt; a nearly vertical gaze
retains the last reliable heading. A held bottle follows its hand and returns to
the current waist position when released unused. Holster pulls are measured
relative to the body so turning/stepping with a hand at the hip does not draw a
weapon. The body frame uses the headset; there is no independent torso tracker
or free-form anchor editor. The journal uses a UI-only copy rather than capturing the world
inside its page. If the UI layer/rectangle/format/copy is unavailable it retains
the ordinary menu surface. Only the quest page is spatial in this candidate;
other menus retain their existing panel. Compositor quads have no scenery/hand
occlusion and the bottle art is a functional placeholder.

### Interaction candidate test order

1. Confirm the installed bow-height correction separately if desired; the new
   candidate includes it too. Keep `free-swing4-20261009-023651` as the verified
   melee rollback. Do not overwrite an active game DLL.
2. Check wheel names against native assignments, select a skill, and keep the
   trigger held: selecting must not cast. Release, then point/press to cast.
3. Use utility set I/II and then grip/pull each hip holster. Confirm the native
   equipment and set label, including an empty set. Check stow/draw.
4. Grab/cancel a bottle; then drink with room for healing/mana. Confirm one item
   consumed, correct next bottle/count after refill, and no accidental attack.
   Try quick-use and a refused/full-health potion without an automatic retry.
5. Check wrist values against the native character screen. Test seated reach if
   needed. Brief warning cues should not become a permanent HUD.
6. Open Journal, turn your head, use a native act tab, pin/regrab, close/reopen.
   The world must remain stereo and clicks must land on the visible page.
   Keep the desktop game focused for injected pointer clicks.
7. Regression: inventory, creature labels, melee, bow, recenter, tracking loss
   and return. No held input should cause a delayed drink, swap, cast or hit.


## Motion weapon skills and shield attachment (2026-10-11 candidate)

Select a supported skill on the wheel, release the selection trigger, then use
the weapon's familiar motion. The gold **ACTIVE** border/badge identifies the
persistent selection independently of the hovered wedge. Weapon-side indicators
are off by default; enable **VR Settings > Gameplay > Combat > Skill icons on weapons**
and Apply to restore them. When enabled with the wheel closed, a small native
skill icon follows the weapon hand. Its name and action hint
appear briefly on change, or while busy/unavailable. Quick casting temporarily
shows its own icon and **QUICK CAST** cue, then restores the persistent choice.
These indicators show assignments and observed actions, not invented mana or
cooldown readiness.

For bows, supported skills are **Magic Arrow, Fire Arrow, Cold Arrow, Multiple
Shot, Exploding Arrow, Ice Arrow, Guided Arrow, Strafe, Immolation Arrow and
Freezing Arrow**. One deliberate draw/release sends one short native skill-button
press. Multiple Shot keeps the game's fan, Strafe keeps its automatic targeting,
volley count and sequence, and elemental/Guided arrows keep native effects and
homing. On a face button, Multiple Shot, Guided Arrow and Strafe load like the
quiver's arrow skills (#364): the press casts nothing, every following draw and
release sends that button's native press, and pressing it again returns to basic
arrows. Drawing farther does not multiply damage or arrow count. A fresh trigger
press away from the string keeps point-and-trigger casting; moving into the
string while that press is held cannot also nock an arrow. Quick casting remains
point-and-trigger. Unknown skills and crossbows retain their native fallback.

Selected bow skills retain **native animation**, mana, ammunition, charges and
attack cadence; a rejected input cannot also fire a basic arrow. Strafe's busy cue
follows an observed native sequence after a physical release; it does not
estimate readiness.

**Multiple Shot's fan follows the draw's up/down aim** (owner, 2026-11-08: "it
just goes straight planar"). The release still presses the skill natively, so the
game pays one mana cost, plays the attack and makes its fan of `multipleshotarrow`
missiles, as many and as spread as the skill level gives. The release's pose is
armed (`bow_flight.h` `FanVolley`): the local fan the server makes in one tick,
within 1.2 s of the release, is adopted into the basic arrow's physical flight.
Each arrow keeps the game's heading for it, takes the release's pitch, origin
and draw, and then flies, hits and stops as a basic arrow does: swept 3D bodies,
walls and the launch floor, one native hit per monster per arrow (several arrows
of a close fan can each hit one monster, as natively), the game's damage. Its
HD definition is the basic arrow's, so it draws as one. The client's own flat
fan, made by the same animation, is retired once the server's fan is adopted; a
release that is refused or finds no fan leaves the game's fan as it was. The
skill takes `multipleshotarrow` even with an item's magic or explosive arrows on
the bow. Each drawn volley logs `Frame bow volley: N fan arrows adopted, pitch P
deg, spread S deg (L to R from the release), T ms after the release; the client's
flat fan retired R of W, refused F`, or `Frame bow volley: no fan within 1200 ms
of the release ...`. Multiple Shot cast by a trigger press away from the string,
Strafe, Guided Arrow and the crossbow's `multipleshotbolt` keep the game's flat
flight. The flights' monster lookup walks the game's monster list once per server
tick for all of them, rather than once per arrow.

The equipped left shield now follows its authored bind-pose relationship to the
tracked wrist, including wrist rotation, instead of an attack/walk animation's
attachment or the main weapon's adjustment. In native first-person VR, reaching
beyond the model's normal arm length extends the shield arm to follow the
controller. The palm, fingers and shield retain their size; bringing the hand
back restores normal arm proportions. Extension is bounded at twice the arm's
current length for extreme tracking/calibration errors. Contact uses the same
final shield pose. The owner verified this adjustment in the combined developer
build; individual class/shield combinations were not specified.

**Forearm twist and shield position (2026-10-21).** With the hands turning
with the controllers, the forearm takes a share of the hand's twist about its
own length, so sleeves and bracers follow the wrist. The shield is placed in the
arm's own frame, built from joint positions only (elbow, wrist and the index and
little-finger knuckles), never from a bone's axes, which each class's bind pose
lays differently: on the Paladin the old "Up" moved the shield sideways off the
arm. **VR Settings > Gameplay > Shield** now means the same directions on every class:
**Grip offset** slides the shield along the forearm, + toward the elbow and -
toward the hand (-10 to 40 cm), **Out** moves it away from the arm on the
shield's side (the back of the hand, or the palm if the bind pose hangs it
there) and **Up** toward the thumb (-30 to +30 cm each), in 1 cm steps scaled by
the model's forearm; all 0 by default (the original position when Shield follows is
100%); about 3 / 2 / 2
cm suits a buckler and large shields need more (`[gameplay] shield_grip_cm`,
`shield_out_cm`, `shield_up_cm`). The posed shield is also the guard pose that
blocking, parrying and bashing read, so the shield blocks where it is shown.

**Shield follows** sets how much the shield turns with the wrist
(`[gameplay] shield_follow_pct`, 0-100 in 10% steps, default 50%; the row reads
"0% Forearm" and "100% Wrist" at its ends). 0 straps the shield to the forearm, so a wrist bend leaves it still; 100 turns it
with the hand, the original wrist attach. The blend is a slerp between the two,
so it is smooth at every value. Twisting the forearm turns the shield at every
value.

A resting roll then turns the shield about the forearm: **Shield roll**
(`[gameplay] shield_roll_deg`), default 0 (the attach's own facing), -180 to +180, snapped to
5-degree steps; positive turns the face from the back of the hand toward the
little finger. With the usual near thumb-up grip, 0 seats every class's shield
on the outside of the forearm; +90 suits a controller held palm down (the face
outward instead of lying on the forearm like a tray), while with the thumb up it
lays the shield flat under the wrist.

The side of the forearm the shield is on (for Out only; the wrist stop is unchanged) is
decided from the bind pose (the same every frame), never from the live bones:
read from the live bones, it flipped when the shield's bone sat near the
forearm's line, and the shield jumped across the wrist.

**Steady shield.** The controller's own tremor shook the shield about as much as
the hand (about 1-2 degrees and 1.6-1.9 cm a second of back-and-forth while held still,
at every Shield follows), so the placed shield ignores changes under 1 degree
and 1.5 mm (`vr/shield_steady.h`). The dead zones are soft: past them only the
excess passes, so the shield never jumps at their edge, and any real move goes
through in the same frame. (A smoothing filter tried first trailed behind when
walking side to side, then snapped back.) Rotation and position are separate;
a pause over 250 ms restarts it. There is no setting. The guard pose blocking
reads is this bone, so blocking uses the steady shield. `Frame shield steady: on`
is logged once.

`[debug] shield_trace=1` (off by default)
logs the held shield's pose chain at 5 Hz, and at once when it jumps:

`Frame shield trace: t=1234567 face=35 hand=(-21.0,-38.5,-30.2|12,-35,80) wrist=(-19.8,-41.0,-27.5|10,-33,78) elbow=(-24.1,-48.7,-3.0|5,-20,70) seat=(-3.0,6.1,2.0) shield=(-15.9,-43.1,-31.8|-80,10,15) side=back stop=0 follow=50% roll=0 bend=24 turn=3.2deg`

Everything is in model space from the eye, so a body turn or a level load no
longer reads as a flip. A new world placement (snap turn, recenter, level), the
first trace frame after the shield or arm appears (or its bone or skeleton
changes), and a gap of over 0.5 s with no trace frame (a level loading) each
restart the jump check, so spawning never prints a JUMP.

- `t`: milliseconds (GetTickCount64); ` JUMP` after it marks a line written
  early because the shield turned over 20 degrees in one frame.
- `face`: the yaw the controllers are placed with in model space, degrees.
- `hand`: the tracked left controller's grip point, model space from the eye,
  cm (at the user's scale), then its heading, pitch and roll in degrees.
- `wrist`, `elbow`: the model's hand and forearm bones, the same way.
- `seat`: the shield's attach bone from the wrist in the arm's frame (along,
  out, up), cm. It moves with Grip / Out / Up, not the wrist or the roll.
- `shield`: the shield's attach bone (after the steady shield's dead zones), model space from the eye, and its angles.
- `side`: the side of the forearm the shield is on (`back` of the hand or
  `palm`); `stop`: degrees of wrist bend the shield stop held back.
- `follow`, `roll`: the settings in use; `bend`: degrees between the forearm and
  wrist frames (the bend shield_follow_pct splits);
  ` (wrist attach)` when the hand has no knuckle bones and the original wrist
  attach is used unmoved.
- `turn`: the shield's turn since the previous line, degrees - a flip shows as
  a jump toward 180.

With **Smite** selected, an energetic
left-arm swing or thrust that intersects an eligible creature requests one native
Smite against that creature. A stationary shield cannot bash; one continuous
stroke requests at most one bash, and a deliberate reversal/settle rearms it.
**VR Settings > Gameplay > Shield > Bash speed to hit** controls this gesture in both melee
modes (default 2 m/s; 0.75-10 m/s in 0.25 steps; `[gameplay] shield_bash_speed`).
A bash needs 12 cm of net tracked hand travel within 200 ms and must meet the
selected speed at contact. Wrist rotation alone cannot arm, power or rearm a bash;
shield size therefore cannot amplify wrist twisting into an attack. The contact
sweep covers only the current fast interval, not earlier slow approaches.
Applying a new bash speed invalidates old queued/posed contacts. Native skill
selection, mana costs, trigger casts, blocking and parries are unchanged.
Native reach, walls, resources, animation/cadence, damage, stun and knockback
remain authoritative. Left-hand haptics acknowledge native acceptance, not proof
of positive damage. Physical blocking and parrying are described under melee rules below.

Contact casting activates only when the native Smite implementation is identified
from the audited attack/throw dispatch table, an exact bounded entry in the game
image's exception directory and a decoded call to the native target accessor. The
loader's OS unwind lookup did not validate that entry in the first installed build,
silently disabling physical Smite. Discovery now reads the game directory directly.
If activation fails, an expanded **TRIGGER ONLY** cue explains that shield bashing
is unavailable; the native trigger fallback remains available. Tracking loss,
menus, recentering, equipment/assignment changes and quick casting cancel physical
preparation and invalidate its target. Shield collision uses an approximate capsule
around the attachment; fit across shield shapes and detailed contact behavior still
need headset checks. Logs separately report hook/pose/input readiness, energetic
shield sweeps, cast requests and native completion/refusal.

Windows build, gesture/contact/pose regressions and the UI preview pass (39 checks).
The owner confirmed ACTIVE/Smite cues and reported failed physical Smite in the
first build. The corrected hook activates in live Steam 3.3.93787 and experimental
Battle.net 3.3.93847 main-menu runs; no character was entered for those checks.
On 2026-10-12 the owner verified physical Paladin shield bash working with Steam
Frame / SteamVR streaming on Steam 3.3.93787. The direct-launch session logged 15
contact cast requests and 14 native completions, with zero reported native refusals,
between 14:26 and 14:29 PDT. Completion counters do not measure damage; the working
combat result is owner-confirmed. The Steam library shortcut crashed before plugin
loading, so this test used a direct SteamVR launch. Remaining offline checks outside
town:

1. Amazon: compare Multiple Shot's arrow count/ammo/mana and Strafe's volley/cadence
   with native trigger casts; test elemental and Guided effects, repeated draws,
   short/cancelled draws, empty quiver and insufficient mana.
2. Paladin: confirm shield fit while translating/rotating the wrist, then test
   Smite swings, thrusts, backhands, stationary overlap, misses and walls. Compare
   costs, damage, stun and knockback with trigger Smite; check one bash per stroke.
3. Change assignments and weapon sets, open menus/settings, recenter and interrupt
   tracking during preparation and native wind-up. Check for delayed/duplicate
   actions, stuck skill buttons and correct recovery.
4. Check ACTIVE versus hover, closed-wheel icon/readability and temporary quick-cast
   restoration. Recheck ordinary 3D arrows, free sword swings, inventory and frame
   pacing. Repeat shield-fit checks with several shield shapes.

## Room-scale

You move freely in your room, and the left stick moves the whole room with the
hero: his spot in the game is the room's centre. The camera is the hero plus
your head's offset from the tracking origin, 1:1, and the drawn body stands
under your tracked neck (skeletons.cpp), so a step, a lean or a reach moves you
and your body without moving the hero. F11 and Calibrate body put the room's
centre back under you.

A snap or smooth turn turns the room about your head, as in other VR games
(`steamvr/room_scale.h` TurnAboutHead). Before 2026-11-08 it turned about the
room's centre, so a step away from it made every turn throw the view sideways.

Log lines: `Frame room: you stand N m from the hero's spot` (every 5 s while
over 25 cm), and `Frame room body: last 5 s the body stood under your neck in
N of M poses (farthest N eye heights ...)`, written while you stand away from
the centre or a pose is refused as over 3 eye heights.
## Room follows you

**VR Settings > Comfort > Body > Room follows you** (`[gameplay] room_steps`, On by
default since 2026-11-08; the right half of Seated play's row, hidden while
Seated play is on) is room-scale: as you move in your room, your hero's spot in
the game follows you, so monsters, your mercenary and spells meet you where you
stand. Without it the hero never moved with the headset: the camera is the hero
plus your head's offset from the tracking origin, so a step left the game's
hero, and every monster's target, at the room's centre.

`steamvr/room_steps.h` measures your neck (the eyes turn about it, so looking
down or turning your head is not a step) against the hero's spot. Past 20 cm,
held 100 ms, it pushes the left stick partly toward you, so the game's own walk
moves the hero and its collision stops him at walls and monsters. While he
walks, `View` moves the tracking origin by exactly the distance he covered, so
the camera stays at your real head and the hero catches up underneath. He covers
about 4 m/s, so the push ends early by the distance he will coast (closing speed
x 50 ms, at most 15 cm) and otherwise inside 7 cm; the origin keeps following for
300 ms while he stops on the game's grid. Pushed 0.6 s while he walks under 3 cm
is a wall: the push stops until you step 15 cm elsewhere. A jump of more than
0.75 m in one view (teleport, waypoint, another area) is never followed, and
leaves the wall behind: the view is built twice a pair, back to back, so speed
per wall-clock time misjudged walking. The hero's position is never written.

The origin follows only what pays your step off (`Chase::Follow`): a move that
leaves you no farther from the hero is taken whole, any other only by its part
toward you, never past you. A Leap is no jump by distance (25 cells, about
10 m, in 0.75 s is 0.1-0.25 m a head view), and before 2026-11-12 a Leap, a
Whirlwind or a Charge while the follow was on was followed as a walk: the
origin flew with the hero, the camera stayed where he took off, and only a
reload put it back (a player: "a sort of broken 3rd person view ... I ended up
outside the walls while my actual character was inside"). The game moving the
hero now moves the camera with him.

Paused, with no push and no origin follow: a grip or trigger held, the bow
drawn, a native cast, a Leap or Leap Attack from its cast through its take-off
(600 ms) and while the hero's model is in the air (150 ms past each such pose),
a hand moving faster than 1.2 m/s (a swing, for 0.4 s), the real left stick, a
menu, wheel, the held menu or VR Settings, and Seated play. A head moving faster
than 1.5 m/s (a lunge) starts nothing. F11, Calibrate body and a world load
re-anchor it where your head is.

A watchdog keeps the view on the hero whatever else goes wrong: standing 1.5 m
or more from his spot for 1.5 s (through any pause but a menu), with no walk of
his closing on it faster than 0.3 m/s, the room is put back under you, as F11
does: the camera returns to the hero. Room follows you keeps you within a step
of him, so a gap that size is a view come off him, not a step owed.

Log lines: `Frame room steps: on`, `walking after your step, N m from the hero`,
`stopped N m from the hero (caught up | blocked | <pause>)`, `paused (<why>)`
(at most every 2 s while a step is owed), a one-second summary while it works
(with the metres the hero moved away from you, not followed),
`the hero moved N m in N ms ... the origin stays` for a jump, and `the view had
come off the hero - you stood N m from his spot for N s (<why>); the room is put
back under you` for the watchdog.

## What is physical and what is still native

Hand/weapon presentation and input gestures use tracked 6DoF poses. The bow
aim uses the line from the drawing hand through the bow hand. Release freezes
its full position and direction in world space; later head/hand motion cannot
steer an arrow already in flight.

Free-swing melee replaces gesture-to-button attacks. It sweeps a capsule on the
final posed weapon attachment between frames, tests creature body capsules, and
invokes native basic-attack damage for the actual contacted unit on the loader's
authoritative game thread. No controller A press, selected target or attack
animation delay is involved. A contact can hit each creature once per stroke;
settling or a deliberate translation/rotation reversal permits another stroke.
A tracking discontinuity drops that motion and requires 80 ms of fresh coherent
poses; continued swinging can recover without holding the hand still. Strength
is judged over recent motion, so small windups cannot lock out later slashes. Swing
contacts require a coherent 18 cm excursion within 120 ms and at least 12.0 m/s of
estimated motion at contact, including follow-through. The estimate combines hand
translation with blade-axis rotation, capped by tracked hand rotation; twisting a
shaft in place does not power a hit. The sweep follows the rotating blade’s arc
between the latest poses without replaying earlier unpowered brushes when a
stroke arms. Shield/Smite uses its separate hand-travel threshold below. Swing speed
is adjustable under **VR Settings > Gameplay > Combat > Swing speed to hit**
(minimum 1.5 m/s, no upper cap, 0.25 steps, default 12.0). Apply saves
`[gameplay] melee_hit_speed` and updates the detector live; changing it clears
the previous stroke. Swing travel remains 18 cm.

**Thrusts** use a separate forward-motion check in both Unleashed and Classic.
Push toward the posed weapon tip for at least 12 cm within 200 ms, with at least
85% of the hand's travel along that axis. Default forward speed is 2.0 m/s,
adjustable under **VR Settings > Gameplay > Combat > Stab speed to hit** from 0.75 to
10 m/s in 0.25 steps (`[gameplay] melee_thrust_speed`). Apply updates it live
and cancels the previous stroke without changing the swing-speed preference.

**Melee reach** (VR Settings > Gameplay > Combat, `[gameplay] melee_reach_cm`, 0 to 50 cm
in steps of 5, default 0) grows each monster's body capsule by that much in
every direction for weapon and fist contacts (`melee_contact.h` `Reach`), so a
stroke passing that close beside it still touches. The shield keeps the body as
measured, so a raised guard near a monster does not bash. Native line collision
still refuses a hit through a wall. Apply updates it live.
The axis comes from the final weapon attachment and its matching tracked grip,
including weapon adjustments and two-hand posing; controller-forward alone is
not assumed to point along the blade. Contact uses the latest swept capsule,
without replaying earlier low-speed brushes. Holding or slowly advancing a
blade inside an enemy does not keep dealing damage. Pulling back at least 8 cm
rearms a quick jab without counting the withdrawal as another stab. Thrusts
share the same per-creature stroke deduplication and Classic hit/cadence rules
as swings. Automated traces cover 36–144 Hz, dagger/sword/spear lengths,
repeated jabs, pullbacks, jitter, settings changes and invalid axes; physical
headset testing of the new thrust detector remains pending.

Physical controller translation/rotation supplies energy, so walking or turning a stationary weapon
into an enemy does not cause damage. Right trigger remains an explicit native
button fallback and suppresses simultaneous physical contact attacks.

Confirmed weapon impacts request a single 90 ms haptic tap; shield impacts keep
their 45 ms tap. Both use 95% base amplitude and the runtime's preferred
frequency on the next XR input update.
**VR Settings > Controls > Vibration > Short melee taps** opts into a 10 ms / 180 Hz tap;
it is Off by default, and both melee Test and real impacts use the selected pulse.
Overall and Melee impacts strength scale its amplitude. Events are consumed once
rather than held during overlap. A dedicated timer
explicitly stops the vibration at its deadline even if rendering stalls; pulse
replacement, focus loss and session shutdown cancel pending stops safely.
Weaker incidental cues cannot replace a still-active melee pulse. New impacts,
stronger cues and deliberate settings previews can replace it; mute and explicit
cancellation still stop it immediately.
Weapon hits target the right controller; shield bashes target the left. Each
controller has its own OpenXR vibration action and binding, shared by pulse
start and stop, to avoid depending on a shared action's hand filtering.
While motion controls supply focused VR input, the mod suppresses the game's
XInput pad-0 rumble (including native stop requests) so it cannot compete with
OpenXR feedback. Those gamepad motor channels represent low/high frequency,
not VR hand ownership. An existing desktop rumble is cleared once on takeover;
desktop play, other gamepads and expired VR input pass through normally. The
game's saved rumble preference is unchanged. Native rumble suppression and
weapon/shield output requests are logged to distinguish overlapping feedback
from reversed controller routing. Physical confirmation remains necessary.
Exact feel and frequency support depend on the controller/runtime and need
headset validation. Existing saved melee speed choices remain unchanged.

Collision volumes are currently **approximations**, not skinned mesh hitboxes:
weapon category determines length/radius on the final attachment; native monster
footprint and legacy artwork height determine its body capsule. Generic class
support is implemented, but specific weapon axes, small creatures, bosses and
sloped ground need headset checks. Basic contacts use the main hand; the candidate
adds selected Smite shield contacts. Barbarians with two melee weapons and
Assassins with two claws also support independent left/right physical swings
and thrusts; see
[physical dual wield](../docs/BARBARIAN_DUAL_WIELD.md). Physical shield blocks
and parries are below; other classes' off-hand weapon strikes remain future work.
Dual-claw contacts are basic attacks unless a trigger holds a martial art: the
charge-ups and Dragon Claw or Dragon Tail cast on a landed claw strike (Melee
skill strikes, below). Release both triggers for independent left/right physical contacts.

Physical weapon contacts also break attackable pots, urns, baskets and barrels
in either melee mode, including with either Barbarian weapon or Assassin claw.
The game handles loot, traps and explosions; ordinary button interaction/kicking remains
available. These contacts do not consume creature hit/recovery/cleave state.
See [physical breakables](../docs/PHYSICAL_BREAKABLES.md) for scope and validation.

Only a confirmed physical contact overrides legacy melee grid reach. Native
line-of-sight, hostile relationship, creature life state, damage, elemental
resistances/immunities, criticals, leech, procs, durability, death and XP still run.
**Melee rules.** Melee is Unleashed only since 2026-10-23: `[gameplay]
melee_rules` is ignored and no longer in VR Settings. The Classic rules below
describe code that stays until it is removed. The two modes for physical swings
and trigger/button melee were:

- **Unleashed** (`0`, the default): every weapon contact strikes each
  creature once per stroke. No to-hit, block or dodge roll and no attack-speed
  gate (the `contact_hits` policy). Instead, attack rating and attack speed scale
  how hard a physical swing lands:
  - **Attack rating** (`ar_damage`, 1): damage x the native to-hit chance (5-95%,
    attack rating, defense and level penalty), read where the game's hit check
    passes it on. `ar_damage_floor` (0) keeps that % of damage at zero chance.
  - **Recovery** on a fixed attack cycle (Cal, 2026-10-30): the native attack
    cycle (class, weapon, IAS, WSM, skill speed and slows) is a fixed rhythm. A
    stroke one full cycle or more after your latest full-cycle attack is a full
    hit: full damage, on-hit effects, a strike skill's cast, and it starts the
    next cycle. A stroke before that is in between: it never moves your next
    breakpoint, carries no on-hit effects, and with `swing_recovery_damage` (1)
    its damage is x the share of the cycle since your previous stroke of any
    kind, to the power `swing_recovery_curve` (2), at most 1. So one extra swing
    at half a cycle adds 25% of a hit, and fast flailing adds about 2% a swing;
    the full hits keep their pace either way. `swing_recovery_grace` (100 =
    none) gives an in-between stroke full damage from that % of the cycle, never
    a full hit's effects. Every creature one stroke reaches shares the stroke's
    factor. (Before 2026-10-30 every stroke restarted the cycle, so flailing
    pushed every breakpoint back.)
  - **Cleave falloff** (`cleave_falloff`, 25): each further creature one stroke
    lands on deals that % less than the one before, never below `cleave_min` (25):
    100%, 75%, 50%, 25%, 25%... 0 turns it off. Creatures count in the order
    the game resolves them, which follows the blade frame to frame but not
    within a single frame. A riposte is still a clean hit (no falloff) and
    counts as one of the stroke's creatures.
  - **Weapon heft** (#443; VR Settings > Gameplay > Combat > Weapon heft,
    `[gameplay] weapon_heft`, 0 by default): a heavy weapon needs a long stroke of
    the hand before it meets the monster for a full hit (`weapon_heft.h`). Monsters
    have no physical bodies and every hit must stay one native attack, so weight is
    a rule, not a physics weapon, and the drawn weapon never lags the hand. A
    weapon's weight (0..1) is its kind - one-handed swords, axes, maces and scepters
    0.40, two-handed ones 0.80 (in one hand or both), spears, polearms and staves
    0.70 - plus 1% per point of WSM, at most 20 either way; daggers, claws, wands,
    orbs, thrown weapons and fists weigh nothing and always hit whole. It needs
    weight x 40 cm of the hand's brisk travel (steps at 1 m/s or faster, tracking
    space) since the stroke's path began - after a pause, a reversal or a reset
    (`melee_contact.h` `Sweep::travel`) - so turning the wrist or drifting the hand
    slowly adds nothing. A shorter stroke's damage is x travel / need, at least 30%,
    measured at each contact and multiplied into the same share as recovery and
    cleave (a great maul needs 40 cm, a two-handed sword 32, a crystal sword 16, a
    long sword 12). Only how hard the contact lands changes (a strike skill cast
    on it included, as with cleave); on-hit effects and the attack cycle are as
    without it. A riposte stays clean. When dual wielding, each blade
    uses its own weapon; the left blade's two-handed flag is not known, so it
    weighs as one-handed. The log's `Frame weapon heft:` line (twice a second while
    it judges contacts) gives contacts, full and lighter ones, the mean and lowest
    share and the current weapon's need; `[debug] melee_trace=1` adds
    `heft=` and the hand's travel to each traced contact.
  - **On-hit effects** come only from a full-cycle stroke (the breakpoint, a
    full cycle after the latest full-cycle attack on the one shared clock: both
    blades when dual wielding (2026-10-30; the beat is the two weapons' native
    dual-wield cycles on average, 2026-11-03, whichever blade lands it) and a
    shapeshift form's two claws),
    and only on the first creature that stroke lands on.
    That covers life and mana leech, Life Tap's heal (a Life-Tapped monster
    heals you only from such a stroke), critical and deadly strike, crushing blow,
    open wounds, freeze, slow, knockback, flee, blind, prevent monster heal,
    defense lowered per hit and chance to cast on striking or attack (curses
    included). Every other contact still lands its scaled damage, with no
    on-hit effects. `swing_recovery_grace` does not shorten the wait. A riposte
    always carries them; an unknown cycle counts as full. Elemental damage is
    damage (scaled like the hit), its effects (chill, freeze) follow the
    would-have-hit gate below, and on-kill effects are unchanged. Poison and
    burn are on-hit effects (Cal, 2026-10-30): they don't stack, so a stroke that
    carries on-hit effects applies them whole (native rate and length) and every
    other contact applies none. The game's
    own roll sites are checked at start (`Frame on-hit gate:`); a part not
    found stays native. `[debug] melee_trace=1` adds `onhit=1/0` to each
    traced contact. `Frame leech:` (every build, while you hit with life or
    mana steal) counts your melee hits with steal: those this gate or the
    would-have-hit gate switched off, those the game's own leech ran on and the
    mana and life it gave, any it never reached, and swings whose hit carried
    no steal although the hero has it.
  - **Would-have-hit gate:** a contact's effects other than its damage also
    need the swing's native roll to have hit (below, *Would-have-hit gate*),
    so a full-cycle stroke at 60% attack rating chance carries them about 60%
    of the time, as natively. `would_hit=1/0` (-1: not gated, e.g. a riposte)
    ends each `melee_trace` contact line.
  - **Hit reactions** (owner, 2026-11-09; VR Settings > Gameplay > Physics >
    Struck monsters; `[gameplay] hit_stagger` and `hit_knockback`, both 1 by
    default; `hit_reactions.h`): the game makes a struck monster flinch only when
    one hit takes a large share of its life, so most solid strokes drew nothing.
    A stroke that carries its reactions (the next item: full cycle, first
    creature) now also carries its **force**: how committed the hand's
    stroke was (its brisk travel, full at 35 cm) x (50% + 50% of the weapon's
    weight, `weapon_heft.h` Weight, read whatever Weapon heft is set to) x the
    stroke's damage share. At 0.5 the monster **staggers** (the game's hit
    recovery): a committed fist, dagger or claw stroke, or 60-70% of a sword's.
    At 0.8 it is **knocked back** (the game's knockback, away from the hero):
    only weights of 0.6 and up reach it, so two-handed swords, axes and mauls,
    spears, polearms and staves. Both are result flags of that stroke's own
    damage record: no extra damage, attack or roll. The same monster staggers
    at most every 1.2 s and is knocked back at most every 2.5 s; act bosses never
    react, uniques and champions only stagger, a monster with no knockback
    animation only staggers, and a killing blow is left alone. One log line per
    reaction, `Frame hit reaction: monster ... knocked back|staggered ...`, and
    at most one a second for a reaction asked for and not taken. Not built: the
    knockback's direction following the swing (the game pushes away from the
    hero) and corpses falling along the blow.
  - **Monster reactions and the stroke's share** (Cal, 2026-10-30): a monster
    flinches only when it should. A stroke without on-hit effects (not a full
    cycle, a cleave follow-up, a trigger hit inside a swing's cycle) lands its
    scaled damage but the monster does not react: no hit recovery, knockback or
    soft-hit reaction, and Lightning Enchanted's on-hit bolts don't fire. A
    swing the native roll would have missed lands its damage too, and since
    December 2 (owner: such a hit "gets no reaction") the monster reacts to it
    as to one that hit: the game's own flinch, the stroke's stagger or
    knockback, and with them Lightning Enchanted's bolts. It loses only a
    weapon's knockback proc, with its other on-hit effects (the would-have-hit
    gate below). An arrow or throw that would have missed still draws no
    reaction. A monster's Thorns aura and Iron Maiden
    cursed on you return a % of the damage the stroke actually dealt (its
    recovery x cleave share), on every such stroke. Your weapon wears with a
    stroke's first creature only, at the native chance times that stroke's
    recovery share (a half-recovered stroke: half the chance). Ripostes, arrows,
    throws and skill hits count whole. Checked at start (`Frame stroke share:`).
  - **Melee skill strikes** (CONTROLS.md): a hand armed with a strike skill
    (the Druid's Maul, Feral Rage, Rabies, Fire Claws, Hunger and Fury; Bash, Stun, Concentrate, Berserk, Sacrifice, Vengeance, Conversion, Zeal,
    Power Strike, Impale, Charged Strike, Lightning Strike and Poison Dagger; the Assassin's Tiger Strike, Cobra Strike, Phoenix Strike
    and Dragon Tail) casts it natively on a full-cycle stroke's first landed
    contact, inside that contact's scaling and on-hit gate; every other contact
    stays a basic attack. Classic casts on every paced contact. Dual wielding
    (2026-10-30), the cast swings the primary weapon (the rendered right one)
    whichever blade struck, as native single-weapon skills do; a basic attack
    swings the blade that struck. Developer
    builds log `Frame melee skills:` (armed contacts, casts, refusals by
    reason) and add `strike=<skill> cast|basic_strike` to `melee_trace` lines.
  - **Double Swing and Frenzy** (Cal, 2026-11-03; `strike_skills.h` `DualCast`):
    dual strike skills, with a weapon in each hand. One cast is one swing of
    each blade. A full-cycle stroke with either blade casts it on the creature
    it struck (mana, use check and start function once) and lands hit 1 with
    that blade's weapon. The other blade's first landed contact before the
    cast's beat ends lands hit 2 with its weapon, on whatever it struck: whole,
    with its on-hit effects, no second mana. No second contact in time: hit 2
    is forfeited, so a cast never lands more than native. Natively the do
    functions (70, 9) pick hit 2's creature themselves from the animation
    sequence; here each blade's contact runs only the part after the target
    choice (Double Swing `567070` + the melee resolve `44B2B0`; Frenzy the
    resolve and, on a hit, its speed state `566D60`), under that blade's
    weapon. The beat while one is armed is the skill's own cast: the 20-frame
    dual-wield sequence timed on the right-arm weapon, Double Swing with the
    +50 attack rate its start gives it (Frenzy's charges add theirs as they
    build), which fits Cal's native Baal measurement (2026-11-03: 436-447 ms
    and 600 ms ramping to 472-483 ms with a 20 IAS Phase Blade and a 40 IAS
    axe). With no native sequence to end it, that +50 outlives our cast by up
    to a second; for 1.2 s after one each arm keeps its earlier attack rate,
    so it never times a swing. `melee_trace` tags the
    hits `cast 1/2` and `cast 2/2`; developer builds log `Frame dual strikes:`
    (casts, hit 2 by the other blade, forfeited, not run).
  - **The Assassin's claw duals** (2026-12-08; `strike_skills.h` `ClawDual`):
    Fists of Fire, Claws of Thunder, Blades of Ice and Dragon Claw run the
    two-claw Dragon Claw sequence natively (seqnum 16, a hit with each claw).
    With two claws they are dual strike skills as above: hit 1 is the cast,
    hit 2 the other claw's next landed contact in the beat, each the skill's
    own do function (35 or 46) called on the creature that claw struck, with
    that claw. The beat is the 16-frame claw sequence (`attack_speed.h`
    `ClawSequence`, not measured natively yet). With one claw a cast is one
    hit. The charge-ups add a charge on each landed hit (up to 3); Dragon Claw
    and Dragon Tail release them. Starts 23 and 25 are one function in D2R
    (the used skill's claw count back to 0, no target check), compared as the
    other entries are. Owner's headset test 2026-12-08: charges build, Dragon
    Claw hits with both claws.
  - **Fury and Zeal** (Cal, 2026-10-25; replaces the swing flurry; rev2
    without the native mode, which rooted the hero): the casting stroke runs
    the skill's start and one do 13 hit (count 1) on the struck creature.
    The mod then lands the cast's other hits itself (`strike_skills.h`
    `Sequence`, `melee.cpp` `SequenceHit`), one do 13 call each, at the native
    sequence's rhythm measured from native casts (rev4): Fury 4/9 and Zeal 1/2
    of the attack cycle (160 ms at 360, 280 ms at 560; 500 ms cycle if
    unknown), up to 20 ms early to meet the game update, the next timed from
    when the last was due, each on the nearest other live hostile within 3.5
    cells and in sight (else the previous one; none ends the cast). do 13
    still checks native melee range and picks its own creature in reach if
    needed. The hero never enters the skill's mode, so movement stays free.
    Those hits are the cast's own (rev3): the trigger rules' recovery factor
    and on-hit gate don't apply to them (attack rating still scales them, and
    the would-have-hit gate still holds back effects a miss would not have).
    Each is still the latest attack later swings are measured from (rev5), and
    a full-cycle one, so strokes while it runs stay recovery-scaled basic attacks; a game/form change or death ends it. Developer builds log `Frame melee sequences (Fury, Zeal):`
    and trace `cast 1/N` on the casting stroke and
    `sequence skill=... hit k/N target=... after N ms` for the rest.
  - **Zeal's light** (Cal, 2026-10-26; `steamvr/zeal_light.h`): every Zeal
    hit flashes the Den of Evil's light (Missiles.txt `DenOfEvilLight`, row
    287; HD `missiles/light_beams.json`) at the struck creature's cell,
    created as a client-only visual through the bow preview's path
    (`projectiles::CreateVisual`): no server missile, packet, attack or
    damage. The hits: the casting stroke, the cast's later hits (the creature
    do 13 really struck) and Zeal held on the trigger. rev2 (Cal: "they didnt
    come and go with the hits. Quick fade in/fade out"): a beam per hit, its
    range (params flag 0x8000, +0x5c) `[gameplay] zeal_light_frames` (2-25,
    default 6 = 240 ms, before the next hit at a 560 ms cycle) instead of the
    native 300, then the particle's own fade. A client-made missile is not
    removed when its range runs out (rev2 test: the beams stayed), so rev3
    hands each to `bowvr::RetireVisualAt`: the bow's client tick kills it at
    its time, as it retires its own preview (`Frame timed visuals:`). rev4
    (Cal: the light appeared about a second late; the effect's spawner has a
    first spawn delay): while a hand's trigger skill is Zeal (seen within 3 s)
    `[gameplay] zeal_light_pool` beams (default 6, 0-10) are kept lit at the
    hero's cell, their visual root dropped 100000 units below the world in the
    bow's transform hook (`bowvr::StageVisual`, as the hidden potions); a hit
    shows the longest-lit one by moving its root onto the creature's cell (2
    render units a cell; the effect and spotlight inherit it), then retires
    it. None lit: a new beam, late, as rev3. The pool is let go 15 s after
    Zeal was last armed. Logs `Frame staged visuals:`. rev11 (Cal, Cave: the
    lights were late and several showed in sequence for one hit): beams lit in
    the previous level or rooms left behind never reach the client tick that
    retires them, so their 12 slots filled; every other pool beam was then
    refused a slot, retired at once, and its visual outlived it as a stray
    light at the hero's cell. Now the pool's lit beams are let go on a level
    change and once the hero is 20 cells from where they were lit, a slot whose
    retirement is 2 s overdue is free (as is a retirement wait in the 16-slot
    timed list), and the pool makes no beam without a free slot (`no free
    slot=` on `Frame zeal light:`). rev5 (Cal: "fade out
    when they go away and not just suddenly turn off"): removing a missile
    ends its visual at once (natively too), and the effect's fade input
    (`__a_Fade`, its material's MonsterFade) is never driven for missiles, so
    a shown beam leaves by its root transform before it is retired:
    `[gameplay] zeal_light_exit` 1 rises 30 render units into the sky
    (default), 2 sinks as far into the ground (its soft edge fades at the
    floor), 3 shrinks every entity's basis, 0 none; over `zeal_light_exit_ms`
    (default 250, 0-1000), eased. rev6: a beam whose unit is gone (retired,
    or a hidden one ended natively after ~12 s) kept rendering for a few
    frames un-hidden at the hero cell it was lit at, a stray lit beam after
    each hit; its entities now stay hidden 1.5 s after the unit, and hidden
    ones are retired (still hidden) after 8 s and lit anew. rev7 (Cal: "I
    just dont want it ever generating from behind my player. It just ends up
    looking like a flash of light in my visor"): the Den light slants (its
    spotlight sits at local 12, 20, -9.96 above its foot), so each shown beam
    is yawed about its root until that side points from the hero toward the
    creature: the light comes from beyond it. Children are turned too unless
    they already take the root's turn (told from the spotlight's offset).
    `[gameplay] zeal_light_turn` trims it (degrees). rev7's log: the children
    follow the root's turn. rev8 (Cal: "Its still not always behind the
    enemy. I want it behind the enemy at different angles"): the beam's foot
    stands `zeal_light_behind` cells (default 1.5) beyond the creature from
    the hero, at a random angle up to `zeal_light_spread` (default 60, max
    90) degrees either side of straight behind, and its light is turned to
    come from that same side (`zeal_light.h` `Behind`). One hit seen twice within
    120 ms makes one beam; at most 8 show at once. `[gameplay] zeal_light`
    (default 1). Developer builds log `Frame zeal light:`, `Frame staged
    visuals:` and `Frame timed visuals:`; with `melee_trace` each beam's cell.
  `Frame swing damage:` in the log reports scaled hits and the last factors.
- **Classic** (`1`): native attack rating, monster defense, block and the
  level penalty decide each attack, and attack speed paces them (below). A rolled
  miss uses up the attack, as a missed swing animation would.

Missile hit checks (arrows, missile spells) keep `contact_hits` in both modes. In
Unleashed your arrows and throws then follow the contact rules: attack rating
against the monster's defense scales each projectile's damage at the life write
(`ar_damage`; no recovery penalty), and the would-have-hit gate decides its other
effects. `Frame shot damage:` counts scaled hits. Classic: full damage, as before.
In Unleashed your trigger/button melee (a melee hit check outside a physical
swing: the trigger's basic attack or melee skill, Smite from the trigger or a
shield bash) is a stroke like a swing (2026-10-24): it lands, attack rating scales
its damage at the life write (`ar_damage`), the would-have-hit gate decides its
other effects, and it shares the swings' fixed cycle. It is full when a full cycle
has passed since your latest full-cycle swing on any hand, and then starts the next
cycle; otherwise it is in between, scaled by the time since your latest landed swing
(as a swing's). Every later swing is measured from it as well as from its own
clocks, so mixing trigger attacks with swings is never faster than swinging. Trigger
hits never count against each other: the native animation already paces them, and
a multi-hit cast (Zeal, Fury, Whirlwind) keeps its later hits. Smite always hits
natively, so it skips attack rating and the would-have-hit gate and only shares the
recovery. **Melee skills deliver natively (Cal, 2026-10-26):** a hit of a melee
skill outside a physical swing - a trigger-held cast, Smite, a Fury or Zeal cast's
later hit - is whole: no recovery factor and its on-hit effects, however recently
you swung (the hero's used skill is past Skills.txt's basic rows 0-5). Attack
rating still scales it (as every Unleashed hit, Cal's choice A: the same average
as native's hit-or-miss roll, without whiffs) and the would-have-hit gate holds back
the effects a miss would not have. It still stamps the trigger clock, so swings
right after it stay recovery-scaled: Unleashed only keeps swings from slipping in
between a skill's own casting windows. A swing that casts a strike skill is a
full-cycle stroke's first contact, so it is whole too; a riposte adds its bonus to
it. The trigger's plain Attack keeps the trigger rules above. `button_cycles` in
`Frame melee:` counts trigger hits; developer builds log `Frame trigger melee:`
(hits inside a swing's cycle; `skill hits left whole=`) and `Frame trigger melee
damage:` (verdicts, scaled hits), and `melee_trace` adds a `trigger target=` line
per hit (`skill hit: whole` for skills). Classic: unchanged.
In Classic, button melee keeps native monster block only where the game checks
block inside its hit check; `native block/dodge in melee` in `Frame combat:`
confirms it. Every weapon contact with a hostile creature taps the controller once
per stroke and creature, whether the attack then lands, misses its roll or is
refused by attack speed; damage, not the tap, reports the outcome.

**Attack speed** (Classic melee rules) restores the basic
attack's native pace without its animation. A resolved attack, hit or rolled
miss, starts the character's normal-attack cycle; contacts before it ends are
refused, and a stroke attacks only one creature. The cycle uses D2's own formula (`attack_speed.h`): class and
weapon class (Weapons.txt `wclass`) set the animation length, item IAS reduces
it with the usual diminishing returns, and the weapon's speed modifier (WSM)
lengthens or shortens it, so IAS breakpoints apply to swinging as they would to
clicking. Whiffs, refused contacts and native rejections never start the cycle.
`missed` in `Frame melee:` counts attacks whose to-hit roll failed.
Trigger/button melee shares the cycle: each of its native melee hit checks
starts it (`button_cycles`), so alternating trigger attacks with swings is no
faster than swinging. A trigger attack started right after a swing is still
paced only by its own native animation. This needs the combat hooks, which
`contact_hits=1` (the default) installs.
Skill speed and slows (Fanaticism, Frenzy, Burst of Speed, chill, Decrepify) come
from the unit's attackrate (ItemStatCost 68, which already subtracts the main
hand's WSM; `attack_speed.h` `SkillSpeed`); the forms' own cycle is below.
Dual wield (2026-10-30, `attack_speed.h` `DualFrames`): native D2 merges the
swinging weapon's stat lists before timing the attack, so each stroke reads the
hero's item IAS and attackrate under that weapon's own scope (the other
weapon's IAS does not count), and both weapons run at their averaged WSM (D2R
2.4's fix of the old left-arm offset). Natively the attacks alternate weapons, so
the shared beat both blades are on is the two weapons' cycles on average
(2026-11-03, `DualBeatMs`), whichever blade lands it: swing in any order and
favour either weapon, but never faster than native dual wield. The log reports
`Frame dual wield speed:` per arm and `Frame dual wield beat:` (both arms and the
shared beat) when their inputs change, and `native speed strokes=`/`unknown=` on
`Frame dual wield:`; an unknown read keeps the UI thread's per-arm cycles (averaged
WSM), averaged the same way. Double Swing, Frenzy and Double Throw sequences are not read yet. An unknown class or weapon class (including
classes outside the original seven) leaves the cycle unknown, which does not
gate hits. Unleashed restores unlimited free-swing contacts. The log
reports the cycle inputs (`Frame melee attack speed:`) and refused contacts
(`too_soon`, `extra_targets` in `Frame melee:`). `[debug] melee_trace=1` adds one
`Frame melee trace:` line per native attack and per refused stroke, with the
time since the previous landed hit; landed hits are never closer than `cycle`.

### Bow bash

**VR Settings > Gameplay > Combat > Bow bash** (#443; `[gameplay] bow_bash`, 0
by default; beside Weapon heft) lets the bow itself push a monster back: swing
the bow in your left hand into it, the string not drawn and both triggers
released, and it staggers so you can step back and aim. The game's basic attack
with a bow fires an arrow, so there is no native melee attack to borrow; the
bash uses the same native hit recovery a perfect parry gives (below: the game's
GetHit event handler, a mode change), so it deals **no damage**, spends no arrow
and gives no experience or loot. Any class with a bow; crossbows are not
included yet.

- The bow is a capsule on the left weapon attachment: its grip at the
  attachment's origin, its limbs 55 cm each way along the attachment's +Y (about
  1.1 m tip to tip, 6 cm thick; `bow_bash.h`). The left hand's melee engine
  sweeps it with the usual stroke rules: Swing speed to hit and Melee reach
  apply, walls block, and only hostile monsters count.
- One bash every 1.5 s, whichever monster; the same monster again after 3 s; act
  bosses (MonStats primeevil, as the parry gate reads it) never stagger. A
  monster already in its hit recovery, or one the game cannot stagger (no GetHit
  mode, such as Griswold), is refused. Only a landed stagger starts a wait.
- Each stroke judges each monster it touches once: a tap in the bow hand, then
  one log line, `Frame bow bash: staggered monster ...` or `Frame bow bash:
  refused monster ...: <reason>` (with the time left for a wait). `bow_up` on
  that line is the bow's limb axis against straight up: near 1 for a bow held
  upright, which checks the capsule's axis in a headset.
- Drawing the string, a held trigger, a menu or the wheel ends the bash lane;
  a stroke sampled just before drawing is dropped.

### Flails

A flail strikes with its head (a player with two flails, 2026-11-19: the hits
came from the shaft). The game files flails under maces, and a mace's 65 cm
contact capsule ended partway up the chain. A flail's capsule is 90 cm
(`weapon_reach.h`, `FlailLength`): past the ball's centre as the game's model
has it in a Barbarian's hand (0.76-0.91 m for a player whose eyes are 1.5-1.8 m
up), and mostly to its far side with the capsule's 6.5 cm half width. Each hand reaches by the item in
that hand, so two flails, a flail and a sword, or a flail and a shield each get
their own reach with nothing to set (Melee reach grows every monster for every
weapon). The flails are the five items the game gives a flail's model: Flail,
Knout, Scourge, Khalim's Flail and Khalim's Will. The capsule stays straight
along the handle: the head flies out that way in a swing, which is when it hits.
Weapons collide (below) keeps a mace's 65 cm for a flail: its chain gives way.
Log: `Frame flail reach:` as a hand takes a flail up or puts it away.

**The chain swings** (`[hands] flail_chain`, 1 by default; looks only). The
game's flail models carry a chain of bones from the top of the handle to the
ball, which the game moves with each class's own animation of it; with the arm
on a controller that pose stayed fixed in the hand whichever way it turned. In
first person the chain hangs from the handle and swings with the hand
(`flail_chain.h`; `vr/skeletons.cpp` PoseFlailChain), laid back on the item's
own bones after the game poses them, as the bow's string is. Only the player's
own held flail is moved; each hand's flail swings on its own.

The first version (2026-11-19) never moved a chain in the game (owner,
2026-11-24: "Flail Weapons are not flailing around"). It found the rig, but
read the item's place through the bow's matrix check, which refuses any number
over 10000; the game's world coordinates are larger than that nearly
everywhere (that session stood at 10305, 10403), so every pose was left to the
game (`unusable` in the ten-second line). The item's place is now read as it
is, and the chain is simulated about the item's own place, so it keeps its
precision anywhere in the world.

The chain is its joints and the ball's centre, under gravity, the ball 200
times a link's weight (a steel ball of about a kilogram on 5 g links), in
substeps of about 2 ms. Every substep the links are pulled exactly back to
length by one solve of the whole chain at once, weighted by mass: the ball's
weight swings the chain and pulls it straight behind it, and the light links
ripple and fold when it comes back toward the hand. A link bends on the next by
up to 60 deg (the ball on the last one by 90 deg). The chain stays out of the
handle, the player's head (13 cm about the eyes, smaller with the hand at the
face), the floor and, with Khalim's three chains, the other balls. A swing
about the hand halves in 0.7 s and is still after about two (the arm steadying
it), and nothing swings about the hand faster than 10 m/s: nobody swings a
kilogram of steel faster, and a controller, weighing nothing, is flicked far
faster. Each bone is turned to its link
from its last pose, so nothing flips as the chain passes where the game's pose
had it pointing the other way; its twist about the chain is held within 60 deg
of hanging straight. The ball's size comes from the game's models: its centre
sits a fifth of the chain's length past the last joint, and its radius is the
same.

The weight until 2026-11-29 was 25 to 1, the swing halving in two seconds and
no limit about the hand (the owner: "they fly and dangle around like they are
made out of foam"). The 18 links then weighed 42% of the whole, so the chain
flopped and whipped the ball round like a light bob on a rope: a slightly shaky
hand folded the chain to 43% of its reach and swung the ball 35 deg, a strike
folded it to 49% and left it dangling for nearly four seconds, and the owner's
session had the ball at 12 to 35 m/s about the hand. Now the same shaky hand
keeps the chain at 91% and swings it 12 deg, a strike keeps 79% and is still
in two seconds, and the ball reaches 10 m/s at most.

The chain steps once a game frame. Both eyes of a stereo pair are drawn from one
game frame, and the game poses the item once in each eye's pass; the first
pose steps the chain and lays its bones, the second lays the very same bones
again (owner, 2026-11-25, of the chain stepped once an eye: "almost like their
depth is off, or left and right eye is off"). The game's own record of the
item's place is a frame behind at the first eye's pose and current at the
second's; the bones are laid on the item, which both eyes draw in the same
place, so both see one chain. The frame is vrcam's game draw (`gamedraw::Now`:
the serial of the draw call that holds a pair's two passes, or the one pass
when eyes go by turns).

The game's rigs: Flail, Knout and Scourge share one skeleton (23 bones, one
chain of 18); Khalim's Flail has three chains of 14 (51 bones), Khalim's Will
three of 12 (45). A flail taken up hangs straight down at once. A snap turn
carries the chain along as it hangs and swings; a teleport, a load or a pause
of over 0.1 s carries it on the item as it was; another item or size hangs it
afresh. `0` leaves the game's own animation.

Log: `Frame flail chain:` the setting; once for each held flail, its rig and
the chain it swings (`the held flail's rig - 1 chain(s) of 18 links (0.38 m to
the last joint, ...)`), or why the game's animation keeps it (`- left to the
game's animation: <reason>`); if a flail is in hand for 5 s and no posed
skeleton was the player's own flail, one line why; and while a flail is posed,
every ten seconds its poses, the game frames it was posed in, its steps (one a
frame: `1.00 a frame`), the poses laid again for the other eye and how far the
item's place as read moved between a frame's eyes, fresh starts and carries,
what was left to the game and why, the ball's fastest about the hand, its
widest swing from hanging and the links' worst stretch. Fixtures:
`flail-chain-test`.

### Weapons collide

**VR Settings > Gameplay > Combat > Weapons collide** (`[gameplay]
held_collisions`, 1 by default; the right half of Melee reach's row) keeps the
player's own held items from passing through each other (owner, 2026-11-11). A
sword swung across the body stops at the shield on the other arm and slides along
its face; two weapons, one in each hand, stop at each other. Your real hands cannot
be stopped, so the **drawn** pose gives way: the hand that yields is drawn off its
controller by the smallest push that separates the two items, and eased back to
the controller when they part. Pure logic and its fixtures: `held_collision.h`,
`held_collision_test.cpp`; the skeleton hook (`vr/skeletons.cpp`, HeldCollide)
applies it.

- **Shapes.** A weapon is a capsule from its grip along its attachment's +Y, the
  melee contact's lengths (28 cm daggers, claws and orbs, 38 cm wands, 65 cm the
  rest, a flail's handle too) and a 3 cm radius (a blade's half width; the melee capsule is padded for
  reach, this one is not). The shield is the box of its rendered mesh, the same
  bounds the physical guard measures, held in its attach bone's frame so later
  poses carry it; its half thickness is kept between 1 and 4 cm. Until the mesh has
  been measured the shield does not collide (`shield unmeasured` in the log).
- **Who yields.** Weapon against shield: the weapon's hand, all of it. Two weapons:
  the push is split between both hands, most (up to 85%) to the hand that moved
  faster into the touch; two hands meeting evenly split evenly.
- **The push.** Each item is carried from the last drawn pose by its controller to
  where it would be drawn now, so the push is worked out from the real hands and
  never feeds on itself. The weapon is kept out of the shield's face it lay off
  just before it touched, and a fast swing that went through within one frame is
  followed in 2 cm steps, so it is stopped at the face it came from, not pushed
  on through. Weapon against weapon, the blades rest a blade's width apart.
- **The cap.** A push never exceeds 60 cm (`held::Cap`; 12 cm, then 40 cm, until the owner's
  2026-11-12 headset sessions). Deeper than that the two pass through
  each other: the hand eases back and nothing pushes until they are clear, so an
  item is never held far from its hand. With the hand pulled back, the push eases
  out with a 33 ms time constant (95% gone in 0.1 s), not a snap.
- **Clank.** A first touch closing at 0.5 m/s or more clanks in both controllers:
  a sharp tap and a short ring, stronger up to 3 m/s, on the Melee hits strength.
  A resting touch is silent; one clank at most every 0.12 s.
- **Sound: only a hard knock.** The game's `[gameplay] held_collision_sound` (default
  398, block_weapon_1, the block's metal clank; 0 is silent) plays at the hero with
  a clank of 3 m/s or more (`held::KnockSoundSpeed`, the strongest clank's speed), at
  most once every 0.5 s (`held::KnockSoundGap`), through the same path as the block
  sound. A resting, sliding or grinding touch never sounds, since it never clanks.
  The solver decides it with the clank (`Output::sound`), so the fixtures check it.
  - **Why (owner, 2026-11-24).** "Leave the weapon collision in but ... reduce the
    times that it makes a sound ... it takes a certain force to hit each other
    before it makes a sound." It played with every clank of 1 m/s or more. In the
    owner's 15 dev sessions of 2026-11-17..23 (a Paladin's scepter and shield),
    203 touches made 128 haptic clanks, 1-5 in every ten seconds of a fight. Each
    one of 1 m/s or more also sounded; the log did not count those.
  - **Why 3 m/s.** The logs counted clanks, not their speeds. The value comes
    from what the melee code takes as a real strike: a stab or a shield bash needs
    2 m/s of hand speed, and a blade's contact point moves faster than the hand. It
    is also the middle of the 153 weapon-on-monster touches the same sessions
    logged (`Frame bodies: pushed a monster (right hand, X m/s)`, Box3D's approach
    speed, 1 m/s and up): half were 3 m/s or more. A swing that clips the shield
    at full force still sounds; a brush does not.
  - **Why 0.5 s.** About one swing: the Paladin's 560 ms per landed hit there. A
    blade chattering on the face, or a flurry, makes one sound.
  - **Unchanged.** The buzz, the push and the touch, and the walls' and the
    floor's sound (still from 1 m/s, Weapons hit walls).
- **What hits.** Melee contact, the shield guard and Smite, the Assassin's claw
  guard, the dropped bottles and small props, and the pushable bodies all read the
  drawn skeleton, so they all meet the corrected pose: what you see is what hits.
  The real controllers still give a swing its speed (stroke detection, Weapon heft
  travel), and the guard reads the real shield hand for its height and parry swing
  (the shield's hand never yields to a weapon). A fist (no weapon) is left out.
- **Left out.** A bow or crossbow (the hands meet to draw and nock), two-handed
  grips (a staff, spear or polearm, a two-handed sword in both hands, a crossbow
  held as a staff, the support hand on a shaft), a throw armed or a trap or bomb
  held to toss, a potion in a hand, an empty or fist hand, a Druid form, an item put
  away, an untracked controller, menus, the inventory, VR Settings, a hand's wheel
  and the leather menu. Left-handed play swaps the arms: the left hand's weapon
  yields to the shield on the right arm. An Assassin's two claws collide like any
  weapons; crossed, they rest a blade's width apart, well within the claw guard's
  32 cm, so the crossed-claws block still works (a fixture checks it with
  `guard::Crossed`).
- **Log.** `Frame held collisions: on|off (VR Settings > Combat > Weapons
  collide)` when the setting changes; `Frame held collisions: weapon-shield - the
  right hand's sword yields to the shield on the left arm` (or `weapon-weapon
  ...`, or `none, not colliding (<reasons>)`) when what the hands hold changes; and
  every ten seconds with touches, `Frame held collisions: N contacts
  (weapon-shield A, weapon-weapon B), deepest X cm, pushes capped C, haptic clanks
  H, sounds S (a knock of 3.0 m/s, 0.5 s apart), fastest touch V m/s; ...;
  excluded: <reasons>`. The fastest touch is the quickest first touch's closing
  speed in those ten seconds, which is the evidence for tuning the knock.

### Swing sound

A physical swing runs no native attack animation, so the game never played its
swish. `[gameplay] swing_sound` (1 by default, 0 is silent) plays it at the hero
when a swing reaches `swing_sound_speed` (12 m/s by default, 1 or more),
once per strike, whether or not anything is hit. It never
changes what hits: that is Swing speed to hit, with its own threshold. Pure logic
and its fixtures: `swing_sound.h`, `swing_sound_test.cpp`.

- **Which sound.** The game's own `sounds.txt` groups, so it picks the variant and
  its volume sliders apply: 262 for a weapon in one hand, 280 for two-handed weapons,
  staves, spears and polearms, 292 for their fast stab. The game's sound call takes
  no volume, so these are its quiet swishes (108-142 of 255); the large one-handed
  (268), stave (274) and one-handed stab (286) groups are louder.
- **Never doubled.** A strike that casts a skill (Frenzy, Double Swing, Zeal ...)
  runs no attack animation, so the game adds no swing sound; a skill's own cast
  sound (Zeal, Sacrifice, Impale) still plays when it lands. While a trigger or
  button attack's animation runs, the game sounds it and this stays silent. Two
  weapons swung within 0.1 s of each other make one swish.
- **The hand coming back.** For 1 s after a strike, a swing back against it is
  silent, unless it is a quarter faster than the strike (which was then only the
  wind-up). Quick cuts to and fro therefore sound one way only.
- **Speed.** The melee engine's own measure, so it compares with Swing speed to hit:
  the controller's travel plus the drawn weapon's turn at its length, in tracking
  space, so walking, stick turns and rolling the weapon make no sound. A claw counts
  as at most 0.45 m long here, however far it hits.
- **Left out.** Fists, bows, crossbows, a Druid form, the shield, menus, and whenever
  the weapon cannot strike (a trigger held, a throw or potion in hand).
- **Log.** `Frame swing sound: hand=0 swing 14.2 m/s (from 12.0), row 262`, at most
  once a second, and every ten seconds the weapon moved `Frame swing sound: ten
  seconds: fastest 9.1 m/s, 7 swings from 6.0 m/s - 7 played, 0 left to the game's own
  attack, 0 refused (weapon kind 4)`, which tells a silent swing from a quiet one.

### Weapons hit walls

**VR Settings > Gameplay > Physics > Props > Weapons hit walls** (`[gameplay]
held_world_collisions`, 1 by default) stops the player's held weapons and shield
at the level as Weapons collide stops them at each other (owner, 2026-11-12). A
sword pushed into a wall stops at its face and slides along it; scraped on the
floor it rides on it; a shield pressed to a wall stays at the wall. The **drawn**
hand gives way, as at your own shield, and eases back once clear. Pure logic and
its fixtures: `held_world.h`, `held_world_test.cpp`; the skeleton hook
(`vr/skeletons.cpp`, HeldCollide) applies it after the item-against-item push, and
the game thread samples the walls (`vr/wall_cells.cpp`).

- **The world.** Two things the pose thread can have cheaply. The *floor*: the
  ground the hero stands on (his model's origin), flat around him - the drawn floor
  the arms hang over. Stairs and slopes within reach are not followed. The *walls*:
  the game's own collision cells around the hero, the missile-barrier bits (0x804)
  physical arrows and dropped bottles already stop at, each 2 world units (about
  46 cm) square. They have no height: each stands from 50 cm under the floor to 6 m
  above it, on the floor's shear as the bottles place them. Every wall runs along the
  cell grid, so a wall's face is one plane. **Left out:** a cell carrying an
  object's footprint (bit 0x400: barrels, urns, chests - no 6 m pillar over a
  barrel, and a swing still meets the barrel and breaks it) and a cell with no room
  loaded (a doorway into the next area). A closed door (0x800) stays: the blade
  stops at it. Monsters, small props and bodies are not world: they are still
  struck, knocked and pushed by the drawn items.
- **Items.** A one-handed weapon in either hand (the capsule Weapons collide uses)
  and the shield (its measured or guessed box). A lone weapon with the other hand
  empty counts too; so do two weapons and a shield alone.
- **The push.** Worked out in the world, where walls stand still: each item where
  its controller holds it now (the other item's push in it), against the cells
  under it. A cell pushes only through its sides whose neighbour is open, so the
  cells of one wall are one face: a blade slides along them without catching at
  their seams, an inner corner pushes out of both walls, and nothing is pushed out
  through the far side of a wall. A new touch keeps the face the item lay off just
  before it touched, followed in 2 cm steps, so a fast swing that went past the
  middle of a wall in one frame is held at the face it came from. The floor pushes
  only up.
- **The cap.** The hand gives way at most `held::Cap` (60 cm), the same as at the
  shield; the item-against-item and world pushes together never draw a hand
  farther than that from its controller. Deeper than that the item goes into the
  wall: nothing pushes until it is clear of every cell and the floor, and the push
  eases out with the same 33 ms time constant (95% gone in 0.1 s).
- **Walking into a wall** with a sword ahead: the hand is held back as the hero
  closes on the wall, then the sword goes into the wall (the cap) and the hand eases
  back onto the controller while the hero stands there. Stepping away frees it; it
  is never held behind you.
- **Clank.** A surface first met at 0.5 m/s or more clanks in the hand whose item
  struck, scaled to 3 m/s, at most every 0.12 s for that hand; the game's
  `[gameplay] held_collision_sound` plays from 1 m/s. Sliding along a wall or the
  floor is silent; one wall met across several cells is one touch.
- **What hits.** Melee contact, the breakables, the props, bottles and bodies all
  read the drawn skeleton: a blade held at a wall reaches what is on your side of
  it. The real controllers still give a swing its speed.
- **Left out.** As Weapons collide: bows, staves, spears, polearms and two-handed
  grips, throws (and a potion or trap in a hand), Druid forms, menus, wheels, the
  leather menu, an untracked controller, an item put away, a shield with no box
  yet, and anything but first person.
- **Limits.** Cells are about 46 cm: a wall's face can sit a few centimetres in
  front of or behind the drawn wall, by how the level's art covers its cells. A low
  wall or fence that blocks arrows stops a blade above it too. The floor is flat at
  the hero's feet.
- **Cost.** The game thread samples 32 x 32 cells around the hero (the bottles'
  sampler, its own stream so neither recentres the other) at most every 0.5 s
  while a held item meets the world, sooner after the hero moves 6 cells; one
  native room lookup and one collision read a cell. `Frame dropped bottles: wall
  samples=N (held items H) ... X us on the game thread (Y us a sample)` measures it
  every ten seconds. The pose thread gathers the floor and the cells under the
  items and steps the solver once per pose stamp: about 2 us a step in the fixture
  (a sword striking a corridor's end wall and a shield), and the hook's whole held
  step is logged below.
- **Log.** `Frame held world: on|off (VR Settings > Physics > Weapons hit walls)`
  when the setting changes; `Frame held world: the right sword and left shield
  stop at walls, closed doors and the floor` (or `..., not meeting walls or the
  floor (<reasons>)`) when what the hands hold changes; and every ten seconds while
  an item is held, `Frame held world: N contacts (walls W, doors D, floor F),
  deepest X cm, pushes capped C, haptic clanks H; ten seconds: S steps, A acting
  (B with no wall sample), nearest wall / door / floor; wall sample N ms old;
  around the hands: N wall cells (doors, inside a wall), left out N object
  footprints, N with no room, N outside the sample; hook X us a pose stamp
  (slowest Y us, N stamps); excluded: <reasons>`.

### Physical shield blocking, parry and riposte (Unleashed)

With **Unleashed** melee rules and a shield on, blocking is decided by where the
shield is held, not by the block-chance roll. A monster still has to pass its
native to-hit roll; then its native block roll (44B930) takes the physical verdict
instead of a random one. Classic keeps the native roll.

- **Block**: raise the shield's broad face between the attacker and your torso.
  Walking/running and looking away do not cancel a valid guard. Recognized held
  meshes use their current rendered bone bounds and native item transform, so
  wrist rotation and shield size change coverage. The projected face width has
  a 12 cm torso allowance; nearly edge-on faces are rejected. Height uses the
  visible face, allowing a lower grip on a tall shield. Unsupported meshes use
  the posed-attachment fallback. This approximates a native 2D incoming hit,
  not per-triangle projectile collision; see [shield blocking](../docs/SHIELD_BLOCKING.md).
  Every block plays `[gameplay] block_sound` (default 398, block_weapon_1) and
  taps the left controller. Native unblockable damage remains unblockable.
- **Parry**: a diagonal shield swing across the view, lower right to upper left for
  a left-hand shield (at least 15 cm within 120 ms, within ~35 degrees of the
  diagonal), starting in the attacker's downstroke and at most 450 ms
  (fixed) before the hit, from a melee attacker within 3 m (2026-10-18: tightened
  from a 750 ms window with a 450 ms lead so a parry is a timed answer, not a
  held-up guess). A parry swing whose window runs out unspent gives a soft, dull
  buzz on the shield hand (unlike a block's sharp tap; scaled by the Melee haptic
  strength), once per swing. A timed swing is judged before face
  coverage: the swing itself turns the face edge-on, so it needs only the raised
  shield out on the attacker's side of the eyes (it may finish up to 10 cm behind
  them along the attack line, e.g. beside the head after a big swing). A monster
  melee attack always lands (`enemies_always_hit`, default 1), so every attack is
  judged at its hit frame: parry, else block or hit by the shield's position. Only
  with `enemies_always_hit=0` can a monster attack miss its native to-hit roll; it
  then never reaches the block check;
  a timed swing still parries it at that roll (the native miss is unchanged, and
  there is no shield wear to restore). Low-level monsters miss most attacks
  against a stronger hero, which made correct swings look ignored (2026-10-18:
  two Zombies, 7 hits from dozens of attacks). One parry per swing.
  **Downstroke** (2026-10-19): resolving as soon as the swing and the attack had
  both begun staggered monsters that had barely raised their arms. The attack's
  start (mode change, 34E5F0) to its to-hit roll (the hit frame) is that
  monster type's wind-up, measured per class and attack mode from its last
  attack; the swing must start once `[gameplay] parry_downstroke` % of it has
  passed (default 90, from 60 then 80: parries still came before the blow visibly
  landed - swings centred 55 ms after the hit frame, 2026-10-19; 0 = anywhere
  after the attack began, the old rule). An
  earlier swing is a `windup` miss and only blocks. Until a type's wind-up has
  been measured once this session, its attacks are not staggered early and the
  parry is judged at the hit as below. **Parry at hit** (`[gameplay] parry_at_hit`,
  default 1, 2026-10-19): a downstroke swing resolves at the attacker's hit frame,
  when the blow makes contact: the parry deflects it (no damage, any wear it caused
  restored) and the attacker staggers. A swing that does not qualify is no parry;
  the shield's position at that moment alone decides block or hit, as below.
  Staggering at the swing itself fired 50-90 ms before the hit (Zombies: swing at
  281 ms, hit at 330-375 ms) and cut the blow off before it came down. With 0, a
  downstroke swing staggers the attacker on the next game update, before its hit frame.
  **Late parry** (`[gameplay] parry_late_ms`, default 200, max 400, 0 = off): the
  game's hit frame comes before the blow lands on screen - 15 of 24 swings
  (2026-10-19) started 0-156 ms after a blocked hit, timed to the animation. A
  parry swing within this long after a blocked melee hit (within 3 m) still parries
  it: the attacker staggers and the block's wear is restored; the block's strain
  stands. Act bosses are never parried late either (2026-10-20: the late parry
  had skipped the act-boss gate, so Andariel could be parried). A hit that landed on you is not undone. Logged as `Frame guard late parry:`
  and `late_parries` in `Frame guard:`; later swings stay `swing too late`. Hit-frame parries
  had come a median 516 ms after the swing (2026-10-18). An attack whose to-hit
  roll has already run is never staggered early; otherwise the to-hit roll or
  block check above still resolves the parry. The attacker is
  put into native hit recovery (445E60) on a later game update, any shield wear
  the game applied for that hit is restored (`shield_wear_refunded` in `Frame
  guard:` counts it; not every block wears a shield, and none has been observed
  yet in testing), and `parry_sound` plays (default 236, the Archon Plate equip
  sound).
- **Riposte**: the next physical weapon hit on the parried monster within
  `riposte_ms` (1500) is a clean hit - no attack-rating or recovery penalty - plus
  `riposte_bonus` % more damage (0), and plays a built-in
  impact sound (`steamvr/assets/riposte-impact.wav`; `riposte_sound_file` replaces
  it with a WAV next to the ini). Its volume follows the game's own Master x Combat
  sliders (re-read from Settings.json when the game saves it), times
  `riposte_volume` (100).
- **Guard strain light**: every blocked hit (not a parry) strains the guard by
  `guard_strain_per_block` % (10), weighted by the attacker's rank: about 10
  normal-monster blocks in a row reach full strain. Your Defense eases it: each
  block strains by the attacker's native chance to hit you (its attack rating
  against your Defense, by level, 5..95 %; the chance that also scales an
  unblocked hit's damage), all of it at 95 % and never under
  `guard_strain_defense_floor` % (25; 100 = Defense ignored) of it - at 25 %, a
  normal monster with a 50 % chance to hit breaks the guard in 16 blocks, one
  with 20 % in 25, 5 % in 35 (owner, 2026-11-12: "If you have defense rating
  high ... you shouldn't get the vignette as much"). `[debug] guard_trace` logs
  each block's strain and chance. There is no buildup speed
  setting (`guard_strain_speed` is no longer read). Strain shows as a soft black
  vignette at the rim of the view, drawn denser by `guard_strain_dark_density` (2.5)
  so it hides more over D2's dark scenes, beneath the blood on the visor, creeping
  inward as it builds. **VR Settings > Gameplay > Shield > Guard strain shadow**
  (`guard_strain_vignette`, 1 = On) turns it Off: no shadow, but strain, guard breaks
  and chip damage still apply. A profile without that key that had chosen the old
  Guard strain color Off (`guard_strain_dark` 2) stays Off; `guard_strain_dark` and
  `guard_strain_color` are otherwise no longer read (the rim is black only);
  each block sends one smooth pulse in from the edge. At full strain the guard
  breaks: the shadow swells until only `guard_strain_clear` % (10) of the view is
  clear and breathes slowly (`guard_strain_breathe_ms`, 1600), with one alert tap on
  the left controller. The shield still stops every hit, but through a broken
  guard each block leaks a chip (below); the other cost is sight.
  Strain holds while hits keep reaching the shield. Once no hit (block or parry)
  has reached it for `guard_strain_recover_ms` (1500; 0 = only lowering drains), it
  drains with the shield still up; the next hit stops the drain and restarts the
  wait. Lowering it (or a menu, or losing the shield) drains at once, without the
  wait. Either way full strain drains in `guard_strain_reset_ms` (1500), so a broken guard left alone clears 3 s after the last hit; a broken guard
  stays broken until the shadow has fully faded, and raising the shield again part
  way keeps what is left. Opacity is `guard_strain_light` (100 %, 0 = none; strain
  still runs). The shadow's inner blend is
  `guard_strain_softness` % of the visor radius (45) about a fixed midpoint, so it
  fades toward the centre with no visible inner rim. Pulses re-trigger without
  dropping, so rapid blocks hold a swell rather than flashing.
- **Kill effects** (**VR Settings > Graphics > Environment > Additional effects >
  Kill effects**, On by default; `[gameplay] boss_kill_moment`): the killing blow on
  an act boss, an uber or a colossal ancient turns the game's sound down under two
  heartbeats, rumbles both controllers once, takes half the world's color and a little
  of its light while the body keeps its own, brighter, and sends two waves out from it
  that bend the view, for 1.5 s. A kill nearer than 6 m has its wave drawn as large as
  from there, so it stays in view in melee.
  Super uniques, quest bosses (Radament, the Summoner, Izual, Blood Raven, Griswold,
  Nihlathak) and terror zone heralds get the look and one wave at 50 % for 0.9 s,
  uniques at 35 % for 0.7 s, both without sound or rumble. Champions and minions get
  nothing. The camera never moves and the game is never slowed. It plays in your own
  games (offline or hosted), for kills near you.
- **Low-life heartbeat** (Classic and Unleashed; guard strain no longer drives it):
  **VR Settings > Interface > Warnings > Heartbeat starts at** (`low_life_heart_start`, 60 %; Off or
  10-90 % in 10 % steps) sets where it begins. Below that life the heartbeat steps up
  every 10 % lost, louder and faster, to full loudness and `low_life_heart_bpm_max`
  (115) below 10 %: a 50 % start gives five steps, at 50, 40, 30, 20 and 10 %. The
  tempo runs from `low_life_heart_bpm_min` (70); loudness starts at 12 % of full and
  rises with each step. Applied live. Wiping the visor does not quiet it: you
  are still hurt, and the blood is back 5 to 10 seconds after the last stroke, or at
  the next hit. The beat itself keeps
  its natural speed and pitch; only the time between beats shortens. A heal winds it
  down no faster than `low_life_heart_fade_ms` (4000) from full: quieter and slower beat
  by beat, then silent; so does death or a loading screen. Loudness is
  `low_life_heartbeat` % (200, 0 = off) on top of the game's
  Master x Combat volume; above 70 % of full scale the beat bends smoothly toward
  full scale (a soft limiter) rather than clipping. The built-in beat is a recording embedded in the plugin
  (`steamvr/assets/guard-heartbeat.wav`); `low_life_heart_file` replaces it with a
  one-beat 16-bit PCM WAV, next to the ini unless a full path. It plays on its own
  audio stream, so it never cuts off the riposte or block sounds. The old
  `guard_strain_heart*` keys are still read when the matching `low_life_heart*` key
  is absent. The log's `Frame low-life heartbeat: started life=N%` line marks each start.
- **Shield wear**: the game wears armor only when its wearer is struck: each
  landed hit picks one armor piece by body-location weight (head 3, torso 5, left
  hand 4, belt, feet and gloves 2) and gives it a 10% chance to lose 1 durability
  (SUnitDmg 4526C0 / 441B10). A block never got there, so a raised shield never
  wore. A physical block gives the shield alone that native roll, and a chip
  through a broken guard has its struck wear given to the shield instead of a
  random piece, for `shield_block_wear` % of contacts (22: the shield's native
  share, 4 of 18 x 10% = 2.2% a contact; 100 = the full 10%; 0 = off). A parry wears nothing. Unblocked hits are
  untouched. Indestructible and broken handling are the game's own.
  In this setup the game updated only the server copy of a worn item, so
  tooltips showed the old durability until a relaunch (its own armor wear
  too). After every wear on the local player's gear the new value is copied
  to the client item, so tooltips follow at once.
- **Guard break**: the moment the guard breaks a bone snap plays
  (`steamvr/assets/guard-break-bone.wav`) on its own audio stream, at
  `guard_break_volume` % (100, 0 = off) of the game's Master x Combat volume, through
  the heartbeat's soft limiter; `guard_break_sound_file` replaces it with a 16-bit PCM
  WAV. While the guard is broken, a block lands as a **chip** (`guard_break_chip`, 1 in
  Unleashed): the hit lands natively (damage reduction, resists and absorb; armor
  wear; when-struck procs; the hero's hit sound) and its physical part is scaled by
  (1 - chance to block) x `guard_break_chip_scale` (1), on top of the Defense factor.
  Chance to block is the native rate, a third while running, capped at 75 %.
  Elemental damage and its effects (poison, chill...) land as normal. The block
  pulse, haptic and sound still play.

Damage is scaled at the native damage application's final life write (44CE80,
whose `Set(defender, life, ...)` returns to 44D098), so resistances, criticals and
leech have already run. Scaled: the local player's physical swings, trigger/button
melee, arrows and throws, and every forced incoming hit. Not scaled: spells (yours
or theirs; they never roll to hit), thorns, and anything that never passes a hit
check.

**No flinching (Unleashed, 2026-10-22):** the hero never enters the game's hit
recovery (GetHit) or block animation when struck; Classic keeps native flinching,
so FHR and FBR still work there. Natively both lock out casts, button skills and
movement for their FHR / FBR frames, which a VR body cannot follow and which
stun-locks in a crowd. The game's unit mode setter (34E5F0) refuses
those two modes for the local hero's server and client units, so the hero keeps
whatever it was doing; the hit's damage is unchanged. Physical swings never waited
on hit recovery anyway (a contact calls the native attack directly). Knockback stays
native, but ends in Neutral: the game ends every knockback by asking for GetHit, and
refusing that left the hero in knockback, asking again at each animation end, locked
in place until save and exit (Duriel's stunning Smite, 2026-10-24). Any flinch asked
for while in knockback now sets Neutral instead (`knockback_to_neutral=` in the
`Frame flinch:` line). `[gameplay] player_flinch` (default 0) restores native flinching with 1;
applied live. Developer builds log `Frame flinch:` counts and, once per distinct
call chain (at most 8 a session), a `Frame flinch probe:` line naming the game code
that asked for the flinch.

**Combat walk (Cal, 2026-11-02):** with no flinch and no cast animation holding the
hero (hand spells, arrows, throws and physical strikes never enter one), players could
fight while moving at full speed. Instead, the game's run / walk toggle goes to walk
while fighting: when a monster's hit or missile damages the hero (not one the
would-have-hit gate counts as a miss: the scope set at the forced hit check), when a
physical stroke lands a strike (any resolved contact, strike-skill casts and Fury /
Zeal's later hits included; a swing that touches nothing never counts), and when a
hand spell, arrow, bolt, javelin or throw leaves the hand. Movement speed's own setting
returns `[gameplay] combat_walk_ms` (default 500; 0 = off; applied live) after the last
of them. Button, wheel and gesture skills are not counted: they play the game's own
animation, which already stops the hero. The toggle is the game's own (UI command 0x23),
kept in line by the same `GaitSync` as Movement speed (`run_speed.h`), so it changes at
most once a second: a single exchange runs again about a second after the walk began.
It is sent on its own UI-thread slot (`interactionstate::ToggleRunWalk`), never through
the interaction engine's request slot, which would block motion input while in flight,
refuse a holster draw, merc toss or quick-use item in that window, and buzz the right
hand on every toggle. Developer builds log `Frame combat walk: on - struck | strike |
cast / shot` and `off`; release builds log Movement speed's own toggles only.

**Incoming defense (Unleashed):** every monster melee attack and projectile aimed at
the local player lands - its to-hit roll always succeeds, so only the raised shield
(or the native block roll without one) stops it. Defense still counts: the native
chance the attack would have had (the monster's attack rating against your
Defense and level, clamped 5-95%) scales that attack's damage at the same life
write, so a 5% chance lands 5% of the hit. The whole attack is scaled, elemental
riders included (Cold/Lightning/Fire Enchanted, cold melee, poison arrows), and
after damage reduction, resistances and absorb, so expected damage equals native
without the hit-or-miss variance. Spells never roll to hit and are unchanged.
`[gameplay] enemies_always_hit` (default 1) turns the rule off with 0, restoring
native monster misses at full damage. Classic always uses the native monster
chance to hit. The log's `Frame incoming defense:` line counts scaled hits. It
needs the combat hooks, which `contact_hits=1` (the default) installs: with
`contact_hits=0` monsters roll to hit natively whatever this key says.

**Would-have-hit gate (Unleashed):** contact always lands, both ways - a monster's
melee hit or missile on you (`enemies_always_hit`) and your physical swing - and
its damage follows the Unleashed formula above. Every other effect of that attack
delivers natively: only when the attack's native to-hit roll would have hit. The
verdict is the game's own, not an average: the forced hit check still advances the
attacker's real random seed once, and that roll against the clamped chance is what
the game would have compared. On a would-miss contact:
- **Off:** the attacker's on-hit procs (crushing blow, open wounds, freeze, slow,
  knockback, chance to cast on striking, curses such as Amplify from a monster's
  hit, Iron Maiden on a cursed attacker), the struck unit's when-struck effects
  (chance to cast when struck, damage taken goes to mana, attacker takes lightning
  damage, Frozen Armor, Life Tap's heal), life/mana/stamina leech and drain, mana
  burn, chill, freeze and stun lengths, absorb heal, monster mods' on-hit
  effects, Thorns' damage return, prevent monster heal, defense lowered per hit,
  item wear (your armor when struck, your weapon when you strike), and the
  struck monster's reaction to an arrow or throw (hit recovery, knockback,
  Lightning Enchanted's bolts). A swing's still makes it react, all but a
  weapon's knockback proc (December 2, the stroke's share above).
- **As a miss:** effects the game fires on a miss as well - chance to cast on
  attack and attacked-in-melee (attacker takes damage, Shiver Armor) - run as if
  the attack had missed.
- **Unchanged:** critical and deadly strike (they multiply the damage, which the
  chance already scales), blocks, parries, chip, guard strain and the block's
  shield wear (designed), spells and enchantment procs (never roll to hit),
  on-kill effects. A riposte is a clean hit and always carries its effects.
- **Damage over time** - poison and burn - is a state, not damage the life write
  scales (Cal, 2026-10-30): a contact that would have hit applies it whole, at its
  native rate and length; a would-miss contact applies none. So a monster's poison
  on you lands as natively when its roll hits, and yours as natively per full,
  would-hit stroke (on-hit gate above).
- **Absorb skills** (Energy Shield, Bone Armor, Cyclone Armor, Psychic Ward,
  Health Link: the absorbdamage event, before the life write) see the contact's
  damage at its factor and what they leave is scaled back, so they soak and drain
  their mana or pool at native-average rates.
On average every effect then lands as often as natively. Your arrows and throws
and trigger/button melee are covered (above; Smite, which always hits natively, is not gated). Each part is checked against the build
at start (`Frame would-hit gate: verdict= events= effects= ...`); a part not
found stays as before (its effects on every contact). `Frame would-hit gate:
incoming would hit= would miss= swings ...` counts verdicts; developer builds add
what was switched off (`Frame would-hit gate native:`). `Frame guard native:`
ends in `would_hit=1/0`.
`[debug] guard_trace=1` logs every judged hit (`Frame guard trace:`) with the hand
position, cover angle, swing and attack timing. Its `parry=` field names why a
raised guard did not parry: `no_swing`, `spent`, `early` (more than 450 ms before
the hit), `before_attack`, `windup` (before the downstroke), `range` or `side`; `ok` on a parry. `downstroke_at=` is
when that attack's downstroke opened, in ms after it began (-1: wind-up not measured yet). `Frame guard swing: armed` marks each new parry swing,
`Frame guard miss:` each monster melee attack that missed its to-hit roll (and
whether a swing parried it), `Frame guard early parry:` each parry made before
the hit (`trigger=attack_start` or `swing`), and `Frame guard:` adds
`incoming_hits`, `incoming_misses`, `miss_parries`, `early_parries` and
`parry_misses` (parry swings that buzzed). Hard swings (a riposte straight
after a parry) are tracked up to 20 m/s and 100 rad/s; `Frame melee resets:` and
`Frame melee stale:` report any swing the tracker discarded, and
`Frame riposte: window expired unused` any parry whose riposte never landed.

Physical **basic-arrow** release queues one direct native basic attack on the authoritative
game thread. The attack creates its normal damage-bearing missile and handles
ammunition; no simulated A-button press or native animation wind-up is needed.
A client visual is allocated separately on the UI thread, without running a
second attack or spending another arrow. Each release carries a session,
equipment identity, recenter/turn epoch and 150 ms expiry; it cannot be replayed.

Basic arrows follow a straight 3D path from the string hand through the bow hand.
The complete tip segment is tested every native simulation tick, including the
initial shaft, so fast arrows cannot tunnel through body capsules. Native grid
barriers are checked along every crossed cell. The first contact is resolved
through the native missile hit handler, retaining damage, elemental effects,
criticals, leech, procs, immunity and pierce. Piercing cannot damage the same
creature twice. Native lifetime remains in charge; there is no damage multiplier
for drawing farther. Both eyes share the same flying-arrow transform per pair.

This physical path supports **basic arrows**, including a bow whose item
changes its basic attack's missile (#432): **Fires Magic Arrows** (Witherstring)
or **Fires Explosive Arrows** (Raven Claw). The game's basic attack names that
missile (magicarrow or explodingarrow) and a drawn arrow flies it as a basic
arrow: no skill or mana, the game's own damage, and its explosion at the contact.
It looks and lands as the Magic or Exploding Arrow quiver arrow does; the nocked
arrow on the string stays the plain arrow. The first such shot for a character
logs `Frame physical projectiles: bow basic attack fires item missile 27 (Fires
Magic Arrows) level N; the hand release flies it`. A basic release whose bow names
any other missile is refused before ammo is spent and logs `Frame physical
projectiles: bow release refused: ...` with the missile, at most once a second.
Selected arrow skills gain the candidate
draw/release adapter above; their flight remains native. Other skills/spells
retain their existing controls, costs, timings and collision behavior.

**Arrow path line** (**VR Settings > Gameplay > Targeting > Arrow path line**, `[bow] path_laser_hue`,
Off by default): at full draw, while a release would shoot a physical
arrow (basic, or Magic, Fire, Cold, Ice, Exploding, Immolation or Freezing
Arrow), a faint line runs from the arrow's tip along the
release's own direction. The one row chooses Off or the line's hue in
15-degree steps, wrapping through Off in both directions (345°, Off, 0°);
any negative saved value is Off (written as -15). The end dot is the same
hue, brighter. The line has its own small atlas, repainted only when the
color changes. Arrows have no gravity, so the line is the path. It
stops with a dot where the flight would meet the launch floor, with the
flight's own clearance, and otherwise fades out at 15 m: it is drawn over the
scene and does not stop at walls or monsters, which only the flight tests.

**Thrown weapon lift** (**VR Settings > Gameplay > Combat > Thrown weapon lift**, `[gameplay] throw_lift_deg`,
10° by default): a thrown javelin, knife or axe leaves along the throwing
hand's recent motion, which dips as the hand follows through. Every throw,
from either hand and with any javelin skill or Double Throw, and every tossed
trap, leaves this many degrees above that path, keeping its heading; -10° to
30° in 5° steps, Off at 0°. Shown for the Amazon, Barbarian and Assassin, or
any class holding a thrown weapon.
Multiple Shot, Guided Arrow, Strafe and crossbows show no line. The first line of each draw logs
`Frame bow laser: shown (length N m)` (`, floor` added when it ends on the
floor), at most every 2 seconds.

For ordinary **basic crossbow bolts**, the held model's `bolt_helper` supplies
the barrel line and muzzle. The supporting palm sits below that line, including
the item's attachment transform and weapon adjustments. Native server/client
creation uses the same frozen muzzle and full barrel direction. Basic bolts
use the bow's straight 3D flight, swept creature collision and wall checks,
including upward/downward aim. Their native missile still supplies damage,
ammunition, lifetime and trigger attack cadence; no second attack or client
projectile is created. Both eyes share the corrected current/previous mesh
transforms. The support palm keeps the controller's wrist angle when gripping
from underneath or above. A crossbow with **Fires Explosive Bolts** (Demon
Machine) fires the same way: its basic attack names explodingarrow, which the
physical bolt flies, drawn as the exploding arrow's model at the bolt's length,
with the game's explosion at the contact (logged once as `... crossbow basic
attack fires item missile 41 (Fires Explosive Bolts) ...`). Special missile skills and unrecognized/stale rigs
retain their native release behavior. The physical collision limitations below
also apply to basic crossbow bolts.

**The crossbow's right trigger is Attack** (owner, 2026-11-08). With motion
controls on and a crossbow in the hands, the right trigger fires the crossbow
whatever skill its slot holds: the physical bolt above, or the game's own
Attack while the physical bolt is not ready (no captured rig yet). The empty
slot and Attack already did this; a spell, trap, Interact or any other skill
there now gives way while the crossbow is held, and is not cast as a hand spell
either. This is a runtime
override, not a binding change: the slot's saved assignment (the game keeps it
in the character) is never written, the wheel still shows it, and taking the
crossbow off (or swapping weapons, or a shapeshift) makes the trigger cast it
again, so a crash cannot leave a changed binding behind. A bow skill the hero
has on that slot (Magic, Fire, Cold, Ice, Exploding, Immolation, Freezing and
Guided Arrow, Multiple Shot, Strafe) stays: the game fires it from the crossbow
natively, as before. The wrist cue reads **Attack, Crossbow: pull trigger**
while the trigger attacks. A Draw glyph button on the right trigger keeps drawing
(it holds no game skill). `gameplay::CrossbowAttack` decides; the log says
`Frame crossbow: right trigger fires the crossbow (slot holds skill N; its
binding is untouched)` as it starts, `Frame crossbow: crossbow off, right
trigger back to skill N` (or `motion controls off` / `slot changed`) as it ends,
and `Frame crossbow: right trigger keeps skill N, a bow skill the game fires from
the crossbow` for a bow skill.

Crossbow support is a held grip: release **Left Grip** to free the support hand.
After a shoulder weapon swap, release the swap grip before grabbing the stock.
The latch resets when equipment or the hero model changes, and on lost tracking;
reacquiring tracking while still squeezing does not grab the stock. Waiting for
a usable attachment keeps the support hand free instead of selecting the older
always-two-handed pose. Native controller placement accepts wide idle/swap hand
poses, so switching from a shield set does not require firing first to initialize
the crossbow. The owner verified the swap/release fix in a headset on 2026-10-15
and approved merging it. The headset/runtime and individual regression scenarios
were not specified in that confirmation.

Collision is approximate: creature capsules use native footprint/artwork height,
and the floor is the launch floor. Walls extend vertically; arrows cannot fly
over them. The native damage-owner proxy retains its launch grid location while
physical flight and rendering move independently. Effects that query the missile's
native source position, room transitions and uneven terrain need further work;
do not assume exact spatial behavior for every item proc. These limitations and
HD-model alignment require headset checks. Arrows are straight, without gravity.

Recognized bow rigs (initially the hunter's bow) use their existing native mesh:
physical draw amount drives the string, limb bends and nocked arrow continuously.
The string snaps back on release; the later native attack animation cannot play
a second visible draw. Only the bow attached to the current hero is modified,
with rig names/hierarchy, ownership and finite-matrix checks. Bow poses come from
the installed asset's bind geometry, with fixed limb/string lengths. With a valid current attachment
transform, the drawing hand sets the nock
position and the arrow points from it toward the bow hand in full 3D. Unreachable
hand positions are constrained to protect the rig. Invalid attachment data falls
back to a normalized draw (45 cm of extra hand separation). More bow variants
and exact fingertip offsets still need calibration. Projectile
release now invokes the native missile immediately through the physical-arrow
path. Held-bow posing matches the controller sample timestamp to the completed
attachment pose, avoiding a newer hand position being applied to an older rig.

A pull produces haptic ticks as draw distance changes, plus nock and release
pulses. The ticks carry the string's tension: from a slack string to full draw the
string hand's tick grows from 0.18 strength / 20 ms / 70 Hz to 0.75 / 40 ms / 200 Hz
(the bow hand's from 0.08 / 18 ms to 0.40 / 30 ms), rising faster near full draw, and
they come closer together (every 2.2% of draw travel down to 1.2%). Held still from
half draw, the string hand feels a faint tremor (0.05 to 0.15 strength, 15 ms, every
260 ms down to 140 ms). The release is a snap by how far the bow was drawn: a 20 ms
crack in the string hand (0.45 to 0.95) and a 25 ms crack in the bow hand (0.50 to
1.0) followed by 70 ms of the string settling (0.20 to 0.50). **Bow draw** and **Bow
and throw release** scale them. `Frame haptics bow: pull ...` and `release snap ...`
log lines (once a second) report what was sent. Runtime acceptance is logged; that does not prove the user felt
it. The native arrow is hidden until nocked. Unknown rigs retain their native
string and limb animation; their string does not yet follow the drawing hand.
The teal V-string overlay is removed for all bow rigs. The nock marker and
crossed-plane arrow fallback remain available when their native counterparts
are not driven by the mod.

The palette, neutral bottle and fallback nock/bow guides are lightweight
OpenXR quads, stereo-positioned but not depth-tested against the game world.
The held bottle now uses the original 3D model when the local cache is available. Spell/item icons, belt contents/counts
and health/mana now use the read-only native snapshot and local icon cache.
Do not describe this prototype as completed physics combat.

## Druid shapeshift forms in first person

The game draws Werewolf and Werebear with enemy models
(`data/hd/character/enemy/wolf`, `.../bear`) that carry only claws: no weapon
or shield bones. While the player has the form's state (139 Werewolf, 140
Werebear), the skeleton hook takes that model as the hero if it stands within
2 units of the player and stands (by its hips: the game's werewolf bites with
its head low, and the head test a person's rig uses left those frames to the
game). A rig taken as the hero is kept while the game still
draws it (40 ms, about three frames) unless another is clearly nearer (a summon
can share the rig), and the druid's own model is not posed while a form rig is
drawn. The state sample trails the game's swap of the models by up to a few
hundred ms; a form's rig is taken as soon as the rig the sample still names
(the druid's, or the other form's) has stopped being drawn, and the druid's
model as soon as the form's has. This works for any class shifted by an item
(Beast, Wolfhowl). While a rig is drawn as the hero, it - not the sample - says
whether the player is in form (the sample can read human for a second or two
after a load), so the shield guard, the left claw and the form's attack cycle
never drop out mid-form. Left to the game, a werewolf's first frames
drew its own unscaled beast leaning out ahead of the eyes (its back in view).

- **Grafted under the player** (first person only; third person and flat menus
  show the game's form, unscaled). The player sees arms, torso and legs, so the
  form's body goes where the player's would be. Its torso is held tipped
  upright about the spine root (the authored werewolf leans 66° with its head
  below its shoulders), its shoulders sit under the eyes where a person's do
  (the druid's proportions), and its own neck and head are hidden.
- **Its own height.** The werewolf's eyes stand at 98 % of the druid's, the
  werebear's at 112 % (6.93 and 7.92 in the druid's model units, her eyes 7.07;
  the forms' models are drawn at world scale 1.0 against her 0.95, and the
  heights and the world's scale are taken across). Only the camera moves: the
  world keeps the druid's scale (units per metre from the druid's eyes), and
  the hands and arms hang by that same scale. The rig is drawn at the uniform
  scale that puts its upright shoulders under those eyes (about 0.76 for the
  werewolf, 0.92 for the werebear), from the feet. Taking a form eases the eye height over half a
  second (once per stereo pair); returning to human form takes the druid's at
  once, and a person's rig is never drawn scaled. `[shapeshift] wolf_height` /
  `bear_height` (% of the form's own height, 50–150, default 100) adjust it.
- **No idle sway.** Above the hips the body is held as for every class, and a
  form's hips are held at rest too. While the form stands still its legs and
  tail are held; while it walks or runs they take the game's stride, hung from
  the held hips, with the feet kept at the stride's height by leg IK (150 ms
  blend either way). At the drawn scale the stride is shorter than the ground
  covered, so the feet may slide.
- **Arms on the controllers,** fitted to the player's reach from a person's
  shoulders rather than the form's (the werebear's shoulders are 3.11 units
  apart against the druid's 1.72; fitted to the T-pose span from those, its
  arms were cut to half and a forward reach fell short). Forms may fit down
  to 0.5 of their authored length, and beyond full reach a form's arm
  lengthens (up to twice, as the shield arm does) so the paw stays on the
  controller. Both paws are free hands: the grip curls the claws.
- **Equipment is stats without a visual.** In form, aiming and holding treat
  the player as unarmed: no bow draw, crossbow, javelin rod, staff or two-hand
  grip, and no physical shield: the shield's block chance goes to the native
  block roll. Physical block, parry, guard strain and chip damage don't apply
  in form.
- **Claw strikes.** Each paw is a physical claw: a capsule from the palm's
  middle to past the middle finger's last joint, half the knuckle span thick,
  measured on the paw's rest shape hung on the drawn wrist (a grip curls the
  drawn fingers into a fist; the claw keeps its reach and its forward
  direction). Both paws strike, with the existing swing and
  thrust thresholds (release both triggers), the left claw too though a druid
  never dual-wields; each claw has its own strokes,
  hit list and cleave, and both share **one recovery** in Unleashed (and one
  attack cycle in Classic). A claw hit is the native basic attack with the
  druid's one weapon, so the form's damage, criticals, procs and leech stay
  native; a weapon contact taps the paw's own controller. Both paws can break
  barrels and crates. Contacts one batch applies out of time order never run
  the recovery clock back: a claw timed before the latest landed hit is not
  recovered. Skills (Fury, Maul,
  Feral Rage, Rabies, Hunger...) stay trigger/button casts.
- **The form's attack cycle** (recovery in Unleashed, pacing in Classic) is the
  D2R 2.4 wereform normal attack (`attack_speed.h` `WereformFrames`): the
  druid's A1 animation speed and start frame for the weapon class, the
  increment slowed by the form's A1 length over the human's, the form's own
  length (Werewolf 13, Werebear 12), and EIAS from item IAS plus the unit's
  attackrate (ItemStatCost 68: Werewolf and Maul skill speed, auras, less WSM
  and slows), capped at −85…150. It matches ChthonVII's 2.4 wereform
  calculator for every weapon class and EIAS. `Frame melee attack speed:`
  shows `attackrate=` and `form=`; `Frame claws:` counts landed hits per paw.

F10's skeleton dump adds each bone's rest translation (`b x y z`). Each learned
form rig logs one `Frame shapeshift body:` line (rest-pose head, lean, upright
shoulders, rig eye, legs, fingers); `VR body pose:` adds `form`, `scale` and
`legs_held`. Developer builds also log a form rig rejected for standing more
than 2 units from the player, and, when they change (at most every 5 s), the
form rig frames posed ahead of the state sample, left to the game (not
standing, another rig taken) and grafted without the neck anchor.

## The head kept for its shadow

In full-body first person (F4) the hero keeps his head and helm, so his shadow
has a head; the eye views instead draw nothing nearer than a cut in front of
your eyes: 11 cm looking level, easing to 22 cm looking up and 3 cm looking
down (`[arms] head_cut_level`, `head_cut_up`, `head_cut_down`). The design and
its thread handshake are in `steamvr/head_shadow.h`; `[arms] head_shadow=0`
shrinks the head to the neck as before, and shapeshift forms always do.

- **Open: helms that reach past the cut.** A Druid pelt is an animal's head
  worn over the hero's: looking level its snout and teeth still stand in front
  of your face (#429, the dev Druid's Jalal's Mane). A deeper cut would also
  cut what you bring to your face (the bow's nock at the cheek, a potion at the
  mouth, a warcry's fist), and shrinking the head while a pelt is worn was
  tried and refused (it reads as the head just removed). Pending: leaving the
  head and helm out of the eye views' draws only, keeping them in the shadow.
- **The near never jumps.** Switching the cut on or off moves the near clip
  2.6 times (`[camera] near` 0.2 as installed, about 4 cm, to 11 cm; 5 times
  looking up). The depth fog reads one `NearPlane` that can be a pass behind,
  so a jump put one frame's cave fog or ceiling that far off: a black flash,
  for example at a shapeshift. The near now moves at most 15 %
  from one eye pass to the next, except up at once when a kept head needs it;
  the head is kept only once the near stands at the cut.

Log lines (`Frame head shadow:`): the choice once it has lasted a second, with
the cut at the current pitch (`head kept for its shadow; the eye's cut 11 cm at
pitch +2 deg (11 level, 22 up, 3 down); ...`); a near that still jumped over
15 % between passes, at most once a second. `[debug] head_shadow=1` adds a
line every second (poses, passes at the cut, held, eased, jumps, near, pitch,
cut range, head bones' reach).

## Head-relative sound

Monsters, NPCs, objects and other positioned sounds now come from where they
are relative to where you look. Turn your head (or the stick) away from a
monster and its sound moves to the other ear; a looping sound such as the
Rogue Encampment's stream swings as you turn without you moving.

Stock D2R pans its 3D sounds by their left/right position on the flat
screen and never moves FMOD's listener, so in VR they stayed tied to the
fixed camera. The plugin lays each 3D sound's screen offset onto the ground
(screen-up is ahead) at the game's own distance, and turns FMOD's listener
with the view every 10 ms, so FMOD re-pans everything that is playing.

- Stereo left/right plus the game's distance falloff; front and back sound
  alike (no HRTF).
- Music, ambience, UI sounds and your own hero's sounds stay centred.
- Not yet: monsters' attack cries (`<monster>_attack_*`, `damage_dealt`)
  are 2D sounds in the game's sound table and still play centred.
- If nothing pans at all, check Windows **Mono audio** (Settings >
  Accessibility > Audio): it folds the PC's sound to mono before Quest Link,
  Air Link or Virtual Desktop stream it. While it is on, VR Settings shows
  **Windows Mono audio is on** at its top on every page; pointing at it
  explains where to turn it off.

`d2r_pcvr.ini`, read at start:

| `[audio]` key | Default | |
|---|---|---|
| `head_follow` | `1` | `0` = the game's own panning (flat-camera frame). |
| `listener_turn` | `1` | `0` = keep the ground mapping but leave FMOD's listener facing the camera. |
| `forward_sign` | `-1` | Which screen direction counts as ahead (`-1` = up). |
| `depth_scale` | `2` | Stretches screen up/down to undo the isometric squash. |

## Echo and footsteps

The game already gives every place its own echo, and plays footsteps by the
floor you walk on. In a headset the echo is mixed too faint to notice, so the
plugin raises it.

**Echo** (VR Settings > Graphics > Environment, More by default):

| Echo | |
|---|---|
| Game's own | The game's mix, untouched. |
| More | The echo twice as loud (+6 dB). |
| Strong | Four times as loud (+12 dB), ringing a quarter longer. |

Each level names a sound environment with its own reverb: a cave rings for
3.4 s, the Cathedral for 4.3 s, Mephisto's hall for 4.75 s, the open moor for
a quarter of a second. Every other number stays the game's, so each place
keeps its character. The echo follows monsters, blows, footsteps, objects,
items, skills and speech; music and menu sounds never echo. A change of the
setting is heard at once. On a monitor the game's own mix stays.

- Where the game turns the reverb off, it stays off.
- The echo never becomes as loud as the sound that made it.

Footsteps are the game's own: your hero's have their own sound channel, the
hero's walk plays them - by the stick, or following you across your room -
and the floor's material picks the sound. Their loudness is the Footsteps
volume in the game's own audio options. Whether they play in first person has
not been checked in a headset yet; the log line below counts them.

The log says what ran: `Frame audio echo:` with the place's reverb numbers
each time the game sets them (the game's, and what was sent), and every 10 s
with sound `Frame audio: N sounds started` with your footsteps, others'
footsteps and the busiest channels.

`d2r_pcvr.ini`:

| `[audio]` key | Default | |
|---|---|---|
| `echo` | `1` | `0` Game's own, `1` More, `2` Strong. Saved by VR Settings. |
| `sound_log` | `1` | `0` = no count of started sounds in the log (read at start). |

## Loot beams

A pillar of light stands over every Rare, Set and Unique item and every high
rune (Vex and up) lying on the floor near you, in the colour the game writes
its name in: unique gold, set green, rare yellow, rune orange. A soft glow of
the same colour lies on the floor round its foot. The beam fades in as the
item lands and is gone within a quarter of a second of it being picked up.

The mod draws the beams itself, in the same depth pass as the landing circles
(`D2R_DepthFog.fx`): each pixel's line of sight is tested against each beam, so
walls, fences, monsters and hills in front hide it, while the sky and the fog
behind it do not. Four times a second the game thread lists the items lying in
the local game (`vr/loot_beam_scan.cpp`); the nearest 8 within 60 cells get a
beam. The game's own Horadric Light beam was tried first and could not be
recoloured.

- Local games only (offline, or the game you host). A joined TCP/IP game shows
  none.
- Not yet: items your loot filter hides still get a beam; an item on a floor
  above or below yours draws its beam from your floor's height.
- Hidden while a menu is open, like the landing circles, and never drawn over
  item names, labels or chat left in the picture.

**VR Settings > Interface > Beams > Loot beams**: its slider sets how bright the beams
are, pillar and floor glow alike, from 10% to 100% (the default). Its **Filter**
button opens a card of four switches, **Unique**, **Set**, **Rare** and
**Runes**, all On by default, and the row's line names the ones that are On.
Turn them all Off for no beams. A change takes effect within a quarter of a
second of **Apply**.

To try it: **DEV > HERO > Loot beam test** puts one item of each kind in
the inventory (see DEVELOPMENT_SCENARIOS.md); drop them.

`d2r_pcvr.ini`:

| `[loot]` key | Default | |
|---|---|---|
| `beams_unique`, `beams_set`, `beams_rare`, `beams_runes` | `1` | The four VR Settings switches. |
| `beams_brightness` | `100` | The VR Settings slider, `10` to `100` (%). |
| `beams` | `1` | `0` = no loot beams at all (read at start; not in the menu). |
| `beams_runes` | `1` | 0 = Off, 1 = High (chosen rune through Zod), 2 = All (El through Zod). Choose in Loot beams > Filter. |

## Corpse beam

After you die, a small, faint pillar of light stands over your corpse until you
pick it up, so it is easy to find among monsters. It has the magenta of the
corpse marker on the game's map, is 4 m tall (a loot beam is 12 m), has a fifth
of a loot beam's light and no glow on the floor. With several corpses, the
nearest one gets it.

Four times a second the game thread looks through the local game's player units
for your own corpse (`vr/corpse_beam.cpp`, `steamvr/corpse_beam.h`), within 60
cells and in the same act. That gives the spot you stood on when you died; the
beam stands on the middle of the body as it is drawn (its hips, read where the
game poses it in `vr/skeletons.cpp`), or on that spot until the body has been
posed. The beam is drawn in the loot beams' pass, so walls
and monsters in front hide it, and it is off while a menu is open.

- Your own corpse only: in a game you host, other players' corpses get none.
- Local games only (offline, or the game you host). A joined TCP/IP game shows
  none.

**VR Settings > Interface > Beams > Corpse beam** turns it off
(`[loot] corpse_beam`, `1` by default, the same for every character).

## Aim with your eyes

On a headset whose OpenXR runtime shares eye tracking (`XR_EXT_eye_gaze_interaction`,
the same binding Lower detail at edges = Eye tracked uses; the Steam Frame on
SteamVR does), **VR Settings > Gameplay > Targeting > Aim with your eyes** (the
**Eyes** switch beside Aim with your view, On by default, `[gameplay]
aim_with_eyes`) makes "the one you look at" the monster your eyes are on rather
than the one your head faces. That is the aim rules' third source
(`aimrules::Eyes`): the outline while no hand points, the last choice of every
cast's order after the button's hand and the other hand, and a cast's free aim
with no monster and no hand held out. The hands' picks, and Aim with your view's
30 degrees round the head for them, are unchanged. The row shows only while a
tracker is bound (and, like Aim with your view, once something uses the aimed
monster); without one the setting does nothing.

How the pick is made (`steamvr/gaze_aim.h`, `vr/vrcam.cpp` `eyegaze`):

- Each frame the runtime's gaze pose is located in the same space and at the same
  display time as the eye views, turned into the left eye's view, and turned back
  into the world through the left eye's camera, the way the head's own view
  (`HeadGaze`) is. A sample counts while it is valid and tracked and, when the
  runtime stamps it, under 100 ms old.
- Each monster's body is an upright line from 0.2 m to 1.5 m above its floor spot
  (the outline's spot), at the player's scale. A monster is off the gaze by the
  angle to its nearest point, plus a quarter of how far above or below its middle
  the gaze crosses it, so of two on one line of sight the one looked at nearer its
  middle wins. Monsters behind walls or past the game's cast reach are skipped, as
  for the head's picks.
- Caught within 6 degrees, kept while within 10, and another takes over only
  when 2 degrees nearer. With nothing picked, the first monster looked at is
  taken at once; a change from one monster to another, or to none, waits until
  it has been the choice for 70 ms (100 ms for every change before 2026-11-09),
  so a glance across the screen does not light each monster it passes;
  a pick that dies or leaves sight gives way at once.
- The monsters every pick chooses among (eyes, view and hands) are read from
  the game every game update, 40 ms, while a hostile monster is near (every
  100 ms before 2026-11-09, and still while none is), so a pick follows a
  monster that moves or comes into view sooner. `Frame target lock: N scans in
  10 s ... ms a second` reports what the reading costs.
- A blink or a dropped sample keeps the pick for up to 350 ms. Longer, the head's
  view picks as before (Aim with your view's 17 / 30 degree tunnel, or the 30-degree
  cone) until samples have come for 150 ms again.

Cost: nothing while the setting, the tracker or a use is missing, or a menu is
open. Otherwise one `xrGetActionStatePose` and one `xrLocateSpace` a frame (the
same as eye-tracked foveation, whose samples it shares when both are on) and an
angle for each of at most 64 monsters on vrcam's update thread.

Log lines (`d2r-vr-frame.log`):

- `Frame aim eyes: gaze targeting on - ...` when it starts, and `... off - <why>`
  when it stops: the setting Off, no eye gaze extension, no tracker, nothing using
  the aimed monster, or tracking lost for 350 ms (`waiting` when samples have not
  come for a second after a start). At most one line a second, with the changes
  between counted.
- `Frame target lock: eyes on monster id N ... - by gaze, 1.2 deg off it` (or
  `held through a blink`, or `by the head's view (no usable gaze)`) when the eyes'
  pick changes, at most once a second.
- `Frame aim eyes: 10 s: gaze 97%, held through blinks 2%, head 1% of N picks`.
- `Frame gaze: samples usable=... ; for Aim with your eyes only` every 5 s, the
  runtime's sample states (the foveation line, now also while only aiming reads them).

## Cancellation and performance

Menus, focus/tracking loss, weapon changes, recenter and discontinuous samples
cancel unfinished gestures. Held triggers cannot leak from selection/drinking
into a world attack. Tracking must be valid and tracked for both controllers;
after interruptions release the controls before retrying. Frame gaps over
100 ms cancel rather than infer a high-speed gesture from stale poses.

Melee automatically becomes available with a melee weapon, even with a wheel
skill selected. Input gating and posed contact recognition share the same
angular tracking limit, so valid fast swings can reach contact recognition.
After a tracking
discontinuity it needs 80 ms of fresh coherent samples, without a stationary
pose or grip press/release. A
stroke requires minimum physical speed and net excursion. Its initial acceleration
path is included when it qualifies, and wrist-only backhands rearm independently. Rapid small jitter
cannot accumulate into a strike; a resting blade cannot repeatedly damage a
creature. Menus, skill selection, potion handling, equipment changes, tracking
jumps, snap turns and recentering cancel pending sweeps. Game-thread requests
expire after 150 ms, carry session/equipment identities and are revalidated
before damage. No native unit pointer is passed from the render thread.
Bow shots require a nearby nock, additional deliberate draw, minimum duration,
forward direction relative to the bow hand and actual trigger release. Analog
trigger hysteresis prevents a small squeeze fluctuation from releasing the string.
The grab region is 28 cm around a marker 16 cm behind the bow hand; it accepts
press-before-approach, but a grab begun with separated hands still requires a pull. No arrows
are fired on a tracking-loss release. Potions need a fresh grab and a sustained,
tilted pose near the mouth; consumption requests expire after 200 ms.

The palette atlas is generated/uploaded once at OpenXR initialization (one
1024x1024 texture), using GDI text and simple procedural shapes. Per-frame input
uses fixed state, no heap allocations, texture updates or extra GPU waits.
Additional composition quads are submitted only while their guides are visible.
Measure live cost before making a performance claim.

## Validation and remaining work

Portable gesture tests and the Proton cross-build pass. Tests cover swing
debouncing, head motion, pose discontinuity, bow direction/release/cancellation,
menu click ownership, native slot routing, potion dwell/single-use/cancellation,
invalid poses and palette hit geometry. They do not prove native game behavior
or headset comfort. Run:

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Werror steamvr/gameplay_test.cpp -o build-frame/gameplay-test-host
build-frame/gameplay-test-host
g++ -std=c++20 -O2 -Wall -Wextra -Werror steamvr/bow_pose_test.cpp -o build-frame/bow-pose-test-host
build-frame/bow-pose-test-host
g++ -std=c++20 -O2 -Wall -Wextra -Werror steamvr/melee_contact_test.cpp -o build-frame/melee-contact-test-host
build-frame/melee-contact-test-host
cmake --build build-frame -j4
```

Headset checks, in order:

1. Open/close inventory repeatedly; palette shows and can be aimed at comfortably.
2. Select an assigned skill; release trigger, aim, press again. Verify costs,
   correct action and repeated/channelled behavior. No attack from selection.
3. Swap sets once per click. Check the held model and gesture mode follow.
4. Melee: any offline character with a melee weapon. Outside town, release all
   buttons and slash, chop or thrust through an enemy. Check health change and
   contact feedback, overhead/beside misses, no damage from resting the blade
   inside a body, one hit per creature per stroke, and no hits from head turns.
   Try a backhand, swaps, menus and tracking recovery. Compare right-trigger
   fallback separately. Repeat with short and two-handed weapons; support across
   categories is an implementation goal, not a claim that every model was tested.
5. Belt: cancel a grab, then drink once; verify native item/count and health/mana.
6. Bow-equipped offline character with arrows: visible marker/arrow and grab/draw
   haptics, no left grip required, no shot on nock, one on release,
   aim follows draw line; short draw, menus and tracking loss do not shoot.
7. Hunter's bow: real string/limbs/arrow must move while holding trigger, remain
   drawn when held still, then reset once on release. Check pull haptics before
   release, menus/cancel/tracking loss, walking, weapon swaps and NPC bows.
8. Check native animations, labels, lighting and frame pacing for regressions.

Implemented since this original checklist: native inventory/skill metadata,
waist potion belt with counts and original models, and wrist health/mana UI.
Remaining work includes headset validation of drinking, accurate world target/loot highlights, responsive
point-and-trigger projectile casting/ground reticle, refined weapon/body collider
dimensions and two-hand grips, bowstring and arrow meshes, crossbow loading,
haptic success signals,
left-handed and accessible button mappings. Each needs game/headset validation.

## Physical basic-arrow test (2026-10-09)

With `motion_controls=1`, `arrow_speed=2` scales the native creation velocity;
the physical path maps a full-draw ordinary arrow to approximately **40 m/s** at
that setting (20 m/s at 1; supported multiplier range 1–3). Shorter valid draws
reduce speed by up to 30%. Native velocity changes such as Slow Missiles are
read on each tick. This mapping intentionally replaces the older slow native
travel speed; `motion_controls=0` restores legacy controls and flight.

The bow skills' own arrows take the same `arrow_speed` however they are cast
(owner, 2026-11-08: Guided Arrow and Multiple Shot "are moving very slowly like
the base game arrows ... they should all move like that"): Multiple Shot's fan,
Guided Arrow, Strafe's volley, and Magic, Fire, Cold, Ice, Exploding,
Immolation and Freezing Arrow cast by their button. Their flight stays the
game's own (the fan, the homing, the volley's targets); only the speed it is
created with changes. Crossbow bolts keep the game's speed, as the basic bolt
does. The `Frame bow flight:` line counts the arrows sped up.

The former ownership check treated the SDK's opaque player handle as a native
unit pointer. It now uses the validated local native player id, including id
zero, and checks owner type/id. That defect could prevent earlier speed and
release corrections from activating. Headset speed improvement is not yet
verified for this revision.

Physical arrows always bypass the stock half-second HD release-bone blend.
`arrow_direct_release` still controls the legacy handoff for other local basic
arrow creation; it cannot reintroduce a delayed blend into a physical shot.
All required native signatures and layout call sites must match before the
physical path activates. Unsupported builds fail closed and log refused/stale
requests rather than synthesizing a second button attack.

The test build logs release/native/visual counts, refusal/stale counts, body
contacts, barriers, expiry, last queue latency and physical speed. It does not
record full hand poses. Host tests cover cancellation/deduplication, high-speed
and vertical contacts, head/side misses, thin walls/corners, speed, bounded
prediction, visual axes, live bow poses and melee regressions. They do not prove
native ammo/HD rendering behavior; verify those in game.

For the next headset pass, use the existing bow character **outside town**:

1. Draw, hold, move both hands, release; confirm immediate flight along the shaft.
2. Fire level, above and beside a creature, then through it. Look for pitch-sensitive
   misses and consistent contacts without preselection or an attack-button hold.
3. Fire beside a wall/corner and at close range; arrows should stop at barriers.
4. Check one arrow spent per release, no shot on B/menu/tracking cancellation,
   and normal behavior on an empty quiver. Fired arrows may finish after a menu opens.
5. Try repeated draws, a weapon swap, leaving/re-entering the game, then a few
   melee swings. Check stereo, lighting and frame pacing for regressions.
6. Item-fired arrows (#432): draw and release with Witherstring (Fires Magic
   Arrows) and Raven Claw (Fires Explosive Arrows), and fire Demon Machine
   (Fires Explosive Bolts) with the regular attack. Each shot should fly from the
   hand, spend one arrow or bolt, show the magic or exploding model, and explode
   at the monster or wall it hits. Check the `fires item missile` line, and that
   `refused=` stays 0 in the `Frame physical projectiles` summary.
7. Drawn Multiple Shot: shoot down a slope, up at a ledge and level into a pack.
   The whole fan should rise or fall with the draw, keep the game's spread and
   count, cost one cast's mana, and hit or miss in 3D as basic arrows do; no flat
   duplicate fan should fly along the ground. Each volley logs `Frame bow volley:
   N fan arrows adopted, pitch P deg ...`; watch frame pacing with several volleys
   in the air in a dense area.

## Deterministic player hits (2026-10-09)

The owner verified grip swings and trigger attacks, then requested that valid
melee, arrow and magic contact should connect without dice-roll misses.
With motion controls enabled, `[gameplay] contact_hits=1` now removes random
accuracy and block/dodge/avoid/evade failures for the local player's attacks
against creatures. Set it to `0` to restore the native rolls. This intentionally
changes combat balance; attack-rating/defense values no longer determine these
outgoing hit results. Their ordinary character-sheet display remains unchanged.

For native button/ranged actions, range, line-of-sight, collision/target eligibility,
immunity, damage, criticals, timing and resource costs still run through the game. Arrows and
spells must pass their existing native collision or area checks; a shot that
misses geometrically remains a miss. Incoming enemy attacks, summoned creatures'
attacks and attacks against players retain their normal rules. The modification
uses the identified native player id and current SDK session; SDK handles are
opaque and must not be treated as pointers.

The accuracy hook changes only the specific hit-chance roll and still executes
native success-side behavior such as Prevent Monster Heal. It advances the
original attacker's random stream once normally, keeping the next damage/proc
roll in place. All signatures must match before any override activates.

Free-swing melee now adds a separate swept-capsule contact layer (above), with
physical reach and stroke cadence. The owner verified the sword setup; broader
collider-fit and damage/proc checks remain. Accepted-hit haptics do not prove
positive damage against an immune creature.

Host rule tests and the cross-build pass. Live sword combat on October 9 logged
three eligible melee checks, three accuracy overrides and three block bypasses
without failures. The final free-swing run recorded 58 physical contacts and
58 native accepted hits with no rejections; the owner reported "works great."
Arrow/spell live verification remains open.


### Blocking with two claws (Unleashed)

An Assassin with a claw in each hand and no shield blocks by crossing the claws in front of her: the two
blades within 32 cm of each other, up in front of the body, are a raised guard that covers attacks from
within 60 degrees of where they are held (judged as a shield without a measured mesh is, above). With
Weapon Block learned, the game's own block roll takes the verdict as for a shield. Without it the game
rolls no block, so a covered blow's physical damage is cut to nothing at its life write; elemental damage
and unblockable attacks still land. With the claws apart the game's own roll stands, so the passive loses
nothing. The block sound, the controller tap and guard strain are the shield's; the claws do not wear.
The log notes each change (`Frame guard claws:`).

### Druid shapeshift gestures

A Druid changes form by performing the transformation with both grips held, in
either melee rules mode, while **VR Settings > Gameplay > Combat > Skills on your moves** is
on (as the other gesture skills; the motions' gate since 2026-11-04, see Motions
under Glyph casting):

- **Werewolf:** cross both arms over your chest (each hand on the opposite side),
  bow forward over them, then wrench upright while flinging both arms up and
  outward.
- **Werebear:** hold both hands above your head for a moment, then slam them
  down together to waist height or lower.

The gesture presses the controller button the shape skill is assigned to, or on
no button casts through the right trigger's record; the native cast, mana,
cooldown and the transformation itself stay native. Each form has its card on
the Druid's MOTIONS page. Performing the gesture again while
transformed casts the skill again, which returns you to human form; a 1.5 s
cooldown after each cast stops one sloppy performance from casting twice. A
performance is ignored while a hand is busy (trigger squeezed, bottle held, bow
drawn, face wipe), while menus or the wheel are open, without both grips held,
and with its card off. As every class's motions (since 2026-11-08, on the
motions' engine: see Motions under Glyph casting), both controllers hum once the
first part is done (the arms crossed, or the hands overhead), stronger as the
performance nears its cast, and pulse together when the cast is issued; it casts
through the same press as the other motions (`motionCast`). Each form's watcher
runs the whole performance, so one form's stance in progress keeps the other from
starting, as before. The log has a `Frame spell motion:` line per cast and
`Frame shapeshift: dropped at <stage>: <why>` lines for each performance given
up. Thresholds live in `spellmotion::druid::Tuning` (`steamvr/motions_druid.h`,
unchanged from the gesture's own engine); `motions-druid-test` walks both
performances, lazy and partial versions, loot stooping and overhead swings, and
the hum rising before each cast.
The skill picker and the hand wheel tag Werewolf and Werebear GESTURE on any
slot, and the hand cue reads "Both grips, bow, fling" / "Both grips, slam
down" while Weapon skill gestures is on.

### Paladin Blessed Hammer fist pump

A Paladin casts Blessed Hammer by punching a fist up to the sky with both grips
held (the motions' gate since 2026-11-04), while **VR Settings > Gameplay > Combat > Skills
on your moves** is on:

- Hold both grips (triggers free) and, with either fist somewhere below your
  head, punch it straight up so it ends above your head.
- One pump casts one hammer. Bring the fist back down below your head to load
  the next pump; a fist held up high never repeats.
- The punch counts from where it began (the bottom of the wind-up), so an
  ordinary accelerating punch from the shoulder or hip qualifies: at least
  25 cm of rise, ending above your head.
- The skill picker and the hand wheel tag Blessed Hammer GESTURE on any slot
  ("Both grips, punch up").

The pump presses the controller button Blessed Hammer is assigned to, or on no
button casts through the right trigger's record (the trigger still casts it as
before); pumps never wait the motions' second;
mana, cast rate and the hammer's spiral stay native, and a pump faster than the
game's cast rate is a press the game ignores, as with the button. The hammer's
heading comes from the usual aim rules (the outlined monster, else where you
point or look). A pump is ignored while that hand is busy (trigger squeezed,
bottle or other held item, bow drawn, face wipe) and while menus or the wheel
are open. As every class's motions (since 2026-11-08, on the motions' engine),
both controllers hum while a fist punches up, stronger as it nears the top, and
pulse together when the cast is issued; a fist resting below the head does not
hum. Each fist pumps on its own: one fist's hammer leaves the other's punch going,
and a pump starts no wait and leaves the other motions' watchers be. The log has a
`Frame spell motion:` line per cast (including one that was not cast: the skill
unavailable, or the last press still held) and `Frame hammer:` lines for each
abandoned punch (why).
Thresholds live in `spellmotion::paladin::HammerTuning` (`steamvr/motions_paladin.h`,
unchanged from the gesture's own engine); `motions-paladin-test` covers both hands,
holding high, re-loading, open hands, slow raises, stalled and forward punches,
two fists a moment apart, and the hum.

### Paladin Charge punch

A Paladin casts Charge by punching straight out with the weapon hand with both
grips held (the motions' gate since 2026-11-04), while **VR Settings > Gameplay > Combat >
Skills on your moves** is on:

- Hold both grips (triggers free), draw the weapon-hand fist back near your
  body, then punch it straight out ahead, extending the arm.
- One punch casts once. Draw the fist back in to load the next; an arm held
  out never repeats.
- The punch counts from the most drawn-back point, so an ordinary accelerating
  punch qualifies: at least 20 cm of travel, ending with the arm extended.
- The skill picker and the hand wheel tag Charge GESTURE on any slot ("Both
  grips, punch out").
- Physical melee contacts pause while a Charge is in flight (however it was
  cast), from the press until the hero leaves the rush (mode 18, at most 4 s).
  A swing or the punch itself touching a monster mid-rush used to land a basic
  attack inside the Charge sequence and leave the hero unable to move. The log
  has one `Frame charge: melee contacts held N ms during the charge` line per
  Charge.

The punch presses the controller button Charge is assigned to, or on no button
casts through the right trigger's record, the right hand's cast for the aim (the
trigger still casts it as before). The aim rules
hand Charge the monster the weapon hand points at, else the spot it points to;
the rush, mana and hit stay native. "Extended" scales with the calibrated arm
span (28 % of it, 0.38-0.60 m ahead of the head; 0.45 m without calibration).
The weapon hand is the right hand. A punch is ignored while that hand is busy
(trigger squeezed, bottle or other held item, bow drawn, face wipe) and while
menus or the wheel are open. As every class's motions (since 2026-11-08, on the
motions' engine), both controllers hum while the fist punches out, stronger as the
arm nears full extension, and pulse together when the cast is issued; a fist
resting drawn back does not hum. The log has a `Frame spell motion:` line per cast
(including one that was not cast: the skill unavailable, or the last press still
held) and `Frame charge:` lines for each abandoned punch (why). Thresholds live in
`spellmotion::paladin::ChargeTuning` (`steamvr/motions_paladin.h`, unchanged; its
distances are the hands' own metres, the extension following the arm span, not the
motions' body scale); `motions-paladin-test` covers headings, holding out,
re-loading, open and busy hands, slow reaches, half punches, the hammer's upward
punch, chops, slashes, jabs from an extended arm, arm-span scaling and the hum.

### Paladin Holy Shield sign of the cross

A Paladin casts Holy Shield by making the sign of the cross with both grips held
(the motions' gate since 2026-11-04), while **VR Settings > VR > Weapon skill
gestures** is on:

- Holding both grips (triggers free), with either hand touch your forehead, then
  your chest, then one shoulder and the other (left then right, or right then
  left).
- Each touch is a brief pause: the hand slows below 1 m/s inside the spot.
  A swing through the same places never counts, nor does a face wipe.
- Up to 1 s between touches; one sign casts once, with a 1.5 s cooldown.

The sign presses the controller button Holy Shield is assigned to, or on no
button casts through the right trigger's record (pressing still casts it). Mana, duration and
the shield's glow stay native. As every class's motions (since 2026-11-08, on the
motions' engine), both controllers hum from the forehead's touch, stronger at each
touch after it, and pulse together when the cast is issued. The spots are
head-relative boxes in `spellmotion::paladin::CrossTuning` (`steamvr/motions_paladin.h`,
unchanged); `motions-paladin-test` covers both shoulder orders, either hand, a
flowing sign, the cooldown, wrong orders, a face wipe, fast swings through the
spots, a session reset and the hum. The skill picker tags Holy Shield GESTURE on
any slot ("Both grips, sign a cross"). The log has a `Frame spell motion:` line per
cast (including one that was not cast: the skill unavailable, or the last press
still held) and `Frame holy shield:` lines per sign abandoned after the chest touch.

### Paladin Fist of the Heavens call

A Paladin calls Fist of the Heavens with the weapon (right) arm with both grips
held (the motions' gate since 2026-11-04), while **VR Settings > VR > Weapon
skill gestures** is on:

- Hold both grips (triggers free) and hold the weapon arm straight out in
  front, raised about 45 degrees: the fist a little above your forehead. No
  need to rest there: reaching the pose loads the call.
- Bring the straight arm down, pivoting at the shoulder, and stop it about level
  with your shoulder. The stop casts, or opening the fists at the end of the
  swing (the gate watches the frame the grips open).
- The bolt falls on the monster the arm points at (the hands' 30-degree cone,
  within the game's reach), whatever the Aim options; with none there, the
  nearest monster in sight within 75 degrees of the arm; with none of those,
  the game picks its own target. The scan reads the server's monsters; the
  handed monster is found on the client by id among the hero's nearby rooms, or
  else by place (the nearest live one within 2.5 cells). A room's units are
  linked by Unit+0x160: the walk followed the hash link +0x158 before and nearly
  every hand-off missed (Fist of the Heavens 30 of 34, 2026-11-01); this also
  fixes the aim rules' unit hand-off (Charge, Leap Attack, Guided Arrow...).

The arm must stay straight (70 % of its reach from the shoulder: 38 % of the
calibrated arm span, 0.45-0.85 m, 0.62 m uncalibrated), start 25-70 degrees up
and within 50 degrees of straight ahead, drop at least 22 degrees within 0.9 s
reaching 0.9 m/s, and stop between 14 degrees above and 55 below level (slower than 0.8 m/s
for 40 ms), or open the fist there once it has. Where a call ends varies by player: Cal's
stopped near -25, the owner's at -36..-47 (2026-11-01). Carrying on past 65 degrees below
level is a chop, and a bent elbow drops it. One call casts once; raise the arm again for the next. The
call presses the slot the skill is on, or on no button casts through the right
trigger's record; mana, cast rate and the bolt stay native, and pressing the slot
still casts it. While the skill is learned and its card on, the monster scan runs
(vrcam answers the call: `HeavensRequest` / `HeavensResolved`, then the slot or
the record is pressed, at most 120 ms later), and the
pointed monster is handed to the game's target query for 500 ms (`RulesUnit`).
As every class's motions (since 2026-11-08, on the motions' engine), both
controllers hum from the raised straight arm, stronger as it comes down toward the
shoulder's level, and pulse together when the cast is issued (after the hand-off).
Thresholds: `spellmotion::paladin::HeavensTuning` (`steamvr/motions_paladin.h`,
unchanged; the hands' own metres, the reach following the arm span);
`motions-paladin-test`. Logs: `Frame heavens:` (through a slot the first casts,
every 25th and any cast without an answer, through the right trigger's record
every one, saying which; abandoned calls with their angles), `Frame heavens aim:`
(per call: handed or the game's pick) and `Frame spell motion:` (per cast, or why
it was not). The skill picker tags it GESTURE ("Both grips, raise, drop").

### Barbarian Whirlwind on

Owner, 2026-11-25: "we should be able to walk with whirlwind on ... it should be on
for a while so we can ... walk around with it on and then we can cast it again after
that ... it should definitely be controllable by us". The T (both arms held straight
out to the sides a moment, both grips held) or a press of a hand button that holds
Whirlwind turns **Whirlwind on** (`steamvr/whirl_on.h`). While it is on, the walk
stick moves the hero as it walks him, whirling: he whirls where the stick pushes and
turns as it turns, even halfway through a whirl (Walk direction and Left-handed
apply, and the turn stick and turning your body turn him, as they turn walking). Let
go of the stick and he stops, as a walk stops; Whirlwind stays on for its time and a
push whirls him on (owner, 2026-11-25: "We should have full movement, just like as
we're walking, running around the map ... when we have whirlwind on, until we turn
it off, or until it runs out"). Before any push, the first whirl goes where you look,
so the T shows it is on. A wall in the way stops him until the stick turns him; a
whirl that cannot start costs no mana.

How long: 5 s at Whirlwind level 1, a tenth of a second more each level, at most 8 s
(level 31): 6.9 s with 20 points, 7.4-7.9 s with the +5 to +10 skills of endgame gear.
The level is the game's own, +skills counted (the skill catalog's level plus bonus, as
the game's mana and damage take it); unread, 5 s. There is no setting.

It goes off when its time runs out; on the T again (let the arms down first) or its
button pressed again; on another cast (a button, a glyph, another motion), a trigger
attack or Interact; when the mana left is short of one whirl (once the whirl under way
ends: its hits may leech it back); in town, with a menu or wheel open, on death or on
leaving the game. Held, its button works as it always did: Whirlwind stays on while it
is held, past its time too, and letting go after holding it 0.4 s or more turns it
off; a quicker tap leaves it on for its time. Then it can be turned on again. The
controllers pulse as it goes on and tick as it goes off. Physical swings and shield
bashes wait while it is on (the whirls hit, with both weapons dual wielding, as the
game's own Whirlwind does); they work again as it ends.

How: the game makes the hero uninterruptable from a whirl's start until he reaches
its spot and refuses every command meanwhile (`whirl_steer.h`). So the mod holds
Whirlwind's button for the game while the stick is pushed (its hand slot, else the
right trigger's spare record with Whirlwind put on it, as glyph casting does) and the
game's own repeat starts the next whirl the moment one ends, each aimed where the
stick points as it starts (vrcam `WhirlSteerAim`). A whirl under way is turned by
laying its path anew (`whirl_turn.h`, `vr/whirl_turn_native.cpp`): the game steps
the hero toward his path's current point and re-aims him after every step, so just
before a step of the server's hero the mod lays a new end the way Whirlwind's own
start lays the first (its collision mask, the target, the game's path compute), moves
the footprint the start reserved at the end along with it, and the client's hero then
takes the same end on his own thread. The new end keeps the ground the whirl had left
(the same length, only the heading changes), at most every 0.08 s, for a turn of 5
degrees or more; letting go after a push ends the whirl 1.5 cells on. A refused
compute lays the old end again. Every whirl is a native Whirlwind: its mana, hits,
attack rate and sound are the game's; of the game's state only the whirl's path and
the end's footprint are written. The two hooks (the server's and the client's unit
steps) go in the first time Whirlwind on is turned on, after 13 byte checks of the
game's code; a build without them leaves whirls turning where the next starts.

Each whirl lasts a second and a half of whirling at the speed whirls go, at least 24
cells and at most 36 (owner, 2026-11-25: "Let's make each whirl three times as long";
the first version's 8-12 cells ended its runs out of mana in 0.6-2.6 s). The speed is
the ground whirled over the time whirling, measured on the server's hero and kept for
the next time; it starts at 13.4 cells/s.

Mana: one whirl costs (25 + level - 1) / 2 (`skills.txt`: mana 25, lvlmana 1,
manashift 7), 12.5 at level 1, 22 at 20, 27 at 30, however far it goes. Whirls went
13.4 cells/s with a shield and 23-25 cells/s dual wielding (Frenzy's speed) in the
owner's 2026-11-12 and 2026-11-25 sessions; the game's own figure with no speed bonus
is 9.4. Mana a second is speed / length x a whirl's: a third of the first version's
(half-second whirls, 8-12 cells): at 14 cells/s, about 13 mana a second at level 20
instead of 38, and a third as many short stops between whirls.

Log: one line as it goes on and one as it goes off, nothing per whirl:
`Frame whirlwind on: by the T|its button, Whirlwind level N - on N s ...; whirls through
its hand slot N|the right trigger's record[, put on it first], each N cells (whirl speed
N cells/s, until measured|as measured), ...; N mana a whirl, mana N of N` and
`Frame whirlwind off: <why>, after N of N s (on by ...); N whirls seen on the server, about
N mana (N each; mana A -> B), N cells whirled; whirl speed N cells/s (measured|...), the
next whirls N cells; turned under way N times, ended short by letting go N, laid back N;
the client's followed N, missed N`. The first 8 turns of each turn-on, and any refusal,
are logged as `Frame whirlwind turn: server|client ...` with the old and new ends. The
hooks say `Frame whirlwind turn: in - ...` or why not. A turn-on refused says
`Frame whirlwind: not turned on by ...: <why>`. Tests: `whirl-on-test` (its time, a
whirl's mana and length, counting whirls and their speed, every start and stop, the
stick let go), `whirl-turn-test` (when and where a whirl under way turns, the client
following), `whirl-steer-test` (the stick's way, as walked), and
`motions-barbarian-test` (the T).

### Glyph casting

A hand button bound to **Draw glyph** (the hand wheel's button picker) draws: while it is
held, the drawing hand's aim point is kept as a stroke in the room (a point every 6 mm, at
most 800), and for its trail on the upright plane facing the player as it began; letting
go flattens it onto the plane it was drawn in (`glyphs::Flatten`: the best fit through its
points, up as near the room's up as that plane allows, away from the player on one lying
nearly flat; a path deeper than half its next extent, or a line, stays on the facing
plane), recognises it (`steamvr/glyph_recognizer.h`) and casts the skill the player put on
that shape for that hand on the wheel's GLYPHS page (`[glyphs] circle ... wave`, skill ids; `draw_slot`,
0-9 or -1; each hand its own set, below). Its picker offers the hero's skills that need no target and Town Portal (359,
the game's shortcut: a scroll if there is one, else the tome; a hand slot holding it reads
as 219 or 220), not Interact. The
press is never a native cast (the transport drops it from the hand slots and from the
physical spells). A wheel, a held bottle, a native menu, a grip change on a face button or
lost tracking cancels the stroke; the button still held but no longer the press is a
cancel, not a release.

Each hand its own set (owner, 2026-11-05: "expand the glyphs where left and the right hand glyphs
can be different sets. That way doubling the amount of glyphs we can draw and assign spells to").
Each hand may have a Draw glyph button: `draw_slot` (the only one before, on either hand) and
`second_draw_slot`, each a slot of either hand, one a hand (`glyphcast::DrawSlots`; two on one hand,
as only an INI edited by hand has, draw `draw_slot`'s). Draw glyph picked on a hand's button takes the
key already on that hand, else a free one (`glyphcast::DrawKeyFor`), so the other hand's stays; a game
skill put on either stops that one drawing (`DrawKeyHolding`). The shapes: `circle ... wave` stay the
right hand's, `left_circle ... left_wave` are the left's, -1 none of its own: then the left hand's
shape casts the right hand's (`interaction::GlyphCasts`; 16 skills when every left shape has its own).
Nothing is rewritten: a profile saved with the one set reads as before, and a Draw glyph button already
on the left keeps casting the same skills until a left shape is given its own. One stroke at a time:
its hand is latched as it begins (the other hand's button is not the press meanwhile, as any second
cast). The GLYPHS page shows one hand's set, the wheel's own when opened; its hand box ("SHAPES OF THE
Right hand", upper left where QUICK USE is on the Spells page; `GlyphHandCell`) shows the other's, with
that hand's Draw glyph button, and each wheel keeps the set
it was left on. The centre names the hand; a left shape casting the right hand's shows that skill
dimmed under RIGHT HAND'S; CLEAR GLYPH on a left shape gives it back the right hand's. The picker's
title, card and hint name the hand (`BindGlyph`'s index: the shape, the left hand's 8 on,
`interaction::GlyphIndex`). Logs: each `Frame glyph:` cast or refusal names the hand (and "the right
hand's" for a left shape casting it); each save names the hand and the key. Tests: `glyph-cast-test`
(the two buttons: a saved one on either hand, one a hand, the key a pick takes and a skill clears),
`skill-categories-test` (the lookup by hand and the fallback, the hand box, a left shape's request, the
set kept per wheel, what repaints), `vr-settings-test` (the keys, -1 when missing),
`vr-settings-store-test` (a one-set profile with its button on the left reads as saved; a save writes
its one key), `interaction-glyphs-test` (the left hand's set and a left shape's picker drawn).
Headset play has not tried it yet.

Recognition: $P point clouds (32 points, direction and start free, upright) against
procedural templates. The stroke is compared as drawn and mirrored left to right (a bolt
zigzagging either way, a wave starting up or down, a spiral either way round), each turned
0, 10 and 20 degrees either way, and brought up to 1.4 times towards each shape's
proportions (a square drawn as a rectangle, or seen from an angle); never turned far, so a
V is not a caret. Gated by sharp corners (45-degree turns; a wave may have 3 to 7, two
swells or three and a half) and each shape's build (closed shapes end near their start;
the V and the wave run one way across, the bolt one way down). Refused: smaller than 12 cm,
shorter than 25 cm of path, flatter than 1:5, held over 4 s, a match score over 1.8, or two
shapes within 0.14 of each other. `glyph-recognizer-test` draws each shape 54 ways (wobble,
stretch, turn, start, backwards, mirrored, uneven speed), then 40 more in each of the four
directions (as drawn, backwards, mirrored, both) started anywhere, turned up to 0.3 rad and
.75 to 1.35 as wide: over twelve seeds at least 95% recognised in every direction (431-432
of the 432 fixed drawings), none as another shape, at most 4.5% of random scribbles cast.
It also draws shapes in the room on planes turned 60 degrees, tilted back 60 degrees or
lying nearly flat, with the arm's arc, and flattens them.

Cast (`steamvr/glyph_cast.h`): the skill's own hand slot when it is on one (pressed as Holy
Shield's sign does: 65 ms, 180 ms for an LT slot); else the game's right-trigger record.
The game's `ButtonSlot` gives the right trigger (its button bit 0x0800) record 5, and 11
with LT: two of the six records no hand button reaches (a lookup-only probe of every pad
bit, 2026-11-01), and the mod never presses the game's right trigger otherwise in Motion
combat. When record 5 already holds the skill, the right trigger is pressed for 100 ms;
else the UI thread puts it there with the game's own setter (`nativeui::Park`, as a wheel
assignment, read back) and the press follows the read-back by 0.15 s, or nothing is cast
after 0.6 s without it. Pressed at once (22-32 ms after the read-back), every Raise Skeleton
put on the record in the owner's session (2026-11-05) failed ("I can't use that yet") and the
next, on the record already, cast: the game finds the trigger skill's target (a corpse) a
moment after the skill is put there. Teleport and Leap, which go where the mod lands them, press at the
read-back: the owner felt the pause before a Leap while running. The snapshot carries the record (`glyphRecord/Skill/Owner`; -1 when a custom layout
gives a hand button that record).

Motions (`steamvr/spell_motion.h`; owner, 2026-11-03). With **Weapon skill gestures** on, every
Sorceress spell that has a motion casts by it while both grips are held, both triggers free: no
button or glyph needed. The wheel's MOTIONS page (the box at the lower right of the Spells
page; each class with motions has its own, below) lists them with how to do each, and a press on one turns its
motion on or off (`[motions] off`, one bit each, `spellmotion::Bit`; 0, all on); a spell with no
points shows dimmed. A motion that is off still casts from a button its spell is on. One watcher
per motion that is on and learned, active only while both grips are held (held above 0.6, let go
below 0.35, so a squeeze that dips mid-motion keeps it), and not while a trigger, bottle, holster,
bow, wheel or menu has the hands. The first to complete casts as a glyph does: the skill's hand slot
when it is on one, else the right-trigger record (put there first; about 25 ms in the owner's
session). Static Field before Nova (its snap apart is as wide as a fling); then all of them wait a
second, still held or not. Grips let go after 0.3 s without a cast log what the hands did.

Every class with motions (owner, 2026-11-04: "Both grips, like Sorceress"). The Paladin's gestures
(Charge, Blessed Hammer, Holy Shield, Fist of the Heavens) and the Druid's (Werewolf, Werebear) take
the same gate (`spellmotion::Gate`: both grips held, the hands free, Weapon skill gestures on) and
their own MOTIONS page (the same box, `spellmotion::PageOf`; `[motions] paladin_off` and
`[motions] druid_off`, one bit a card; the Sorceress's `[motions] off` keeps her bits); one grip, or
none, casts none of them. Until 2026-11-08 each ran its own detector; the owner, in the headset:
"Sorceress' motion gestures produce haptic feedback through vibrations but paladin motions do not ...
We should migrate those older detectors". Now they are watchers on the same engine, in their class's
order (`spellmotion::OrderOf`: Holy Shield, Fist of the Heavens, Charge, Blessed Hammer; Werewolf,
Werebear), with their geometry, thresholds and timing unchanged (`motions_paladin.h`, `motions_druid.h`:
the hands' own metres rather than the body scale, the runtime's hand velocity when it gives one, the
grips as pulled for a fist, each gesture's own rest after its cast: `spellmotion::ClassRest`). So they
hum warmer/colder as the others do (`Output::progress`), cast through `motionCast` (both controllers
pulse; its hand slot, else the right trigger's record: Fist of the Heavens after its monster hand-off,
Charge's melee contacts held however it was pressed), and every other watcher starts over after one of
them casts. They watch the frame the grips open as well (`spellmotion::WatchesOpening`,
`Gate::State::watch`), so Fist of the Heavens still ends on the fists opening. Then every motion waits a
second, except Blessed Hammer's pumps (`spellmotion::Rapid`: one hammer a punch, as fast as the cast
rate; they never start the wait and leave the other watchers be). Each cast logs one `Frame spell motion:`
line, and each gesture given up partway its old line (`spellmotion::DropLine`: `Frame hammer:`,
`Frame charge:`, `Frame holy shield:`, `Frame heavens:`, `Frame shapeshift:`). Tests: `spell-motion-test`
(the pages, the gate, every class's cards watched), `motions-paladin-test` and `motions-druid-test` (their
own engines' tests on the watchers, gated: one grip or none never casts, both do; and the hum rising before
each cast), `interaction-test` (the Paladin's, the Druid's and the Warlock's pages; no box for an unknown
class), `interaction-motions-test` (the Paladin's page drawn).

The Amazon's, the Barbarian's, the Necromancer's and the Assassin's motions (owner, 2026-11-04: "also
have multiple agents implement the motions", from the drafted table: codes A1-A4, B1-B8, N1-N8
with Lower Resist as N6, S1-S7) run on the Sorceress's engine and gate, a watcher each, in their class's
order (`spellmotion::OrderOf`). Each class's detectors, tuning and cues are in its own header
(`motions_amazon.h`, `motions_barbarian.h`, `motions_necromancer.h`, `motions_assassin.h`, reached
through `spellmotion::ClassDone`/`ClassCue`), and each class has its own MOTIONS page and setting
(`[motions] amazon_off`, `barbarian_off`, `necromancer_off`, `assassin_off`, one bit a card). The
controllers give positions only, so a fist, a palm or an open hand in the table became a path of the
hand, and the cards say so. A family's card casts the strongest skill of it learned
(`spellmotion::CastSkillOf`): the golems' (Fire, then Blood, then Clay; Iron Golem takes an item and
stays on its button), and Shadow Warrior's (Shadow Master once learned). A cast that goes somewhere
aims along the motion (Leap, Shadow Warrior to the side pushed); a summon stands on a spot of its own,
sent as the cast's point (`spellmotion::Land`, the transport's `SpotCell` and `PointedCell`, vrcam
`MotionAim`): Decoy 3 cells ahead and 6 to the side pushed, the golems 4 cells ahead, the Valkyrie
where the right hand's pointer meets the floor (14 cells along it when it points level or up),
logged as "Frame spell motion: <skill> on its spot" or "where the right hand points". One that takes
a monster or a corpse leaves the aim to the right hand's own ray, so the motion ends with it pointing
there.

- Amazon: Inner Sight, one hand at the brow, then swept out forward; Slow Missiles, the right hand
  pushed straight out (chest to eye level) and stopped there a moment, like "halt!"; Decoy, both hands
  from the chest pushed together to one side; Valkyrie, the right fist raised high, then brought down
  to point at the floor where she lands.
- Barbarian: Battle Orders, the right fist brought to the mouth, then thrust straight up; War Cry,
  the same, thrust forward and down; Shout, both fists brought to the mouth, pushed out forward
  together (the three need no stop at the mouth: up to it and straight out, or swept past it and on
  out, within half a second, casts; owner, 2026-11-11: "It should be pretty much immediate");
  Battle Command, the right fist beaten on the chest twice; Howl, both arms flung wide from the chest;
  Battle Cry, both fists at the shoulders pulled hard to the hips; Leap, both arms swung down by the
  sides then up past the head, fast (arms only, so seated too); Leap Attack, the same swing from both
  arms pulled well back (30 cm behind the eyes), at the monster that way; Find Item, the right hand
  held out at the corpse a moment, then snatched back to the shoulder; Whirlwind, both arms held
  straight out to the sides (a T) a moment: Whirlwind on for a few seconds, the walk stick steering,
  and the arms let down and a T again turns it off (Barbarian Whirlwind on, above); Find Potion, Find Item's snatch by the left hand; Grim Ward, the right hand held out at the
  corpse a moment, then driven straight down; Taunt, both hands held out in front a moment, then pulled in
  to the chest, at the highlighted monster.
- Necromancer: Bone Armor, both fists crossed on the chest, held; Raise Skeleton, both arms swept up
  fast from the hips past the face, together (no stop); Golem, the right arm swept up fast the same way
  in front of you (the strongest golem learned), standing 4 cells away where the arm heads, and a
  second card, the left arm the same (the next one down); Corpse Explosion, both fists punched out
  together; Amplify Damage, a punch with the right fist; Lower Resist, a punch with the left (along the
  left arm); Poison Nova, hands together at the chest, then flung out wide; Bone Prison, both hands
  apart in front, then brought together round a monster; Bone Wall, the right hand swept sideways
  across in front of the chest (the wall 4 cells away where the sweep's middle heads); Poison
  Explosion, both fists pushed down in front from the chest (up to the chin) to the waist, 15 cm or
  more, at a corpse (not the arms let down from past the eyes); Raise
  Skeletal Mage, Raise Skeleton's sweep with the hands spread wide in a V (80 cm apart or more as
  they pass the eyes; narrower is Raise Skeleton). The last three the owner picked from the list of
  the Necromancer's skills without one (2026-11-05). The owner's headset session (2026-11-05) made
  the summons arm raises ("right arm, just right arm rising up to raise golem, and then left arm raising
  up to raise different kind of golem, and then both arms raising up to raise skeleton"; "in front of
  us ... kind of pointing at whatever area we're raising from"), the curses and Corpse Explosion
  punches ("Punch with one hand"; the right hand held out still at the monster first, then jabbed or
  chopped, was itself a punch and cast Amplify Damage) and Poison Nova any height; Golem had been a
  slam from overhead, then a raise beside the head, and Raise Skeleton a lift that had to stop at the
  chest.
- Assassin: Burst of Speed, both arms pumped fast as in a sprint, two swings each; Fade, both hands
  drawn down in front of the face, from the eyes to the chin; Cloak of Shadows, both arms swept across from wide at the shoulders
  until they cross; Venom, the crossed wrists flicked apart fast; Blade Shield, the right hand circled
  in front twice; Shadow Warrior, both hands from the chest pushed together to one side; Mind Blast,
  both hands at the temples, pushed straight forward.
- Warlock (owner, 2026-11-10: "build the motion controls for the missing classes"; `motions_warlock.h`,
  `[motions] warlock_off`): sixteen of its skills, each on a shape another class already has: the
  Necromancer's twelve and four of the Sorceress's own, with those classes' detectors and tuning (a class
  watches only its own motions). Which shape follows how the game casts the skill (its `skills.txt`).
  The demons are summoned on a spot, as golems are: Summon Goatman, the right arm swept up fast in front,
  toward its spot; Summon Tainted, the left arm; Summon Defiler, both arms (four cells straight ahead).
  The sigils and Abyss are laid where the pointer is, as Blizzard and Meteor are (owner: "are they
  supposed to be targeted? Like Sorcerer's Blizzard?", "or they could land on targeted monsters like
  sorceress"): they land on the highlighted monster when there is one (`aimrules::MotionOnTarget`), else
  where the main hand points - Sigil: Lethargy, the right fist punched out; Sigil: Rancor, both fists
  pushed down from the chest to the waist; Abyss, both hands apart in front, brought together - or, for
  Sigil: Death, where the right hand's sweep across the chest draws it. Flame Wave, both fists punched
  out, rolls along the main hand's ray. The rest have no target. The hexes go on the Warlock's own
  weapon: Hex: Bane, the left fist punched out; Hex: Purge, both hands up at the face, held; Hex: Siphon,
  the left hand swept from the right hand up to the right shoulder. Psychic Ward, both fists crossed on
  the chest and held; Eldritch Blast, both arms swept up in a wide V; Ring of Fire, hands together at the
  chest, then flung wide; Apocalypse, the palms rubbed together, then snapped apart; Blood Boil, both
  fists shaken hard, held apart. Sixteen cards are more than a MOTIONS page's fourteen: its page alone
  has eight lower rows (`interaction::MotionCardsCompact`), its notes in the two lines over them. Its
  other skills stay on their buttons: those that need a monster, a corpse or the demon under the
  pointer, the bolt and the weapon's attacks. Not yet done in a headset.

A tester's first pass (2026-11-05) changed them: "All motions should be quick and repeatable
sequences that don't need you to move slow", "Please no floor stuff", Raise Skeleton worked once
and Golem never, Find Item, Slow Missiles and Decoy never, Burst of Speed and Fade did not register,
and the Valkyrie "didnt spawn her where I pointed. Was off to the side" (she went along the arm's
line from the shoulder, levelled, far off). Nothing now asks for a slow move or a hand by the floor:
the slow lift, the press to the floor, the slow drag and the reach down are a fast lift that stops,
a slam from overhead, a chop and a snatch back (since punches); the point at a monster before Corpse
Explosion, Amplify Damage and Lower Resist was held 0.15 s (was 0.25); Slow Missiles' stop is 0.15 s (was a
0.35 s hold below the shoulder); Decoy has Shadow Warrior's 0.6 s push (was a 0.35 s sweep); Burst
of Speed's pumps may stay in front of the hips and as low as them; Fade starts at the eyes with the
hands up to 45 cm apart.

Warmer or colder (the tester: "maybe we can have the controllers do a simulation with continuous
vibration as you get closer to the 2nd part of the sequence. Think of 'am I getting warmer or
colder'"). Each detector tells how near its motion is to casting (`spellmotion::Output::progress`,
`Engine::Toward`): nothing until its first part is done (the hands together, a fist at the mouth or
overhead, the right hand pointing still, a pose taken), then `Begun` rising to 1 as the second part
nears its end, and lower again when the hands go the wrong way. While the grips are held and no
motion has just cast, both controllers hum from that, a 70 ms pulse every 50 ms, from 6% to 36% as
it nears the cast; Haptics' Spell strength in VR Settings scales it. The Paladin's and the Druid's
gestures hum too since 2026-11-08 (the owner: "paladin motions do not"): from the fist punching (Charge,
Blessed Hammer), the forehead's touch (Holy Shield), the straight arm raised (Fist of the Heavens), the
arms crossed (Werewolf) or the hands overhead (Werebear). Teleport's punch does not hum.

Every threshold is from simulated hands until a headset session tunes it. Tests: one per class
(`motions-amazon-test`, `-barbarian-test`, `-necromancer-test`, `-assassin-test`, on `motion_sim.h`):
each motion at three headings and its aim, no other motion of the class casting it, nothing with the
gate closed, slow versions, and the class's everyday moves (resting, walking arm swing, a reach to the
belt, and its own attacks: a Barbarian's chops and slashes, an Assassin's claw jabs and trap throw, a
Necromancer's wand flick) casting nothing.

Both grips never grab: a grip takes a belt bottle, a holster, the shoulder swap or the
over-the-shoulder menu only alone, held 0.1 s with the other free (`spellmotion::SoloGrips`), and
the left grip takes a staff only alone (`crossbow::SoloSupportLatched`: pressed at the shaft and
held 0.12 s with the right grip free; the right grip held lets it go). The owner's path there: the
first prototype readied a glyph's spell on the right trigger ("draw the glyph to activate the
spell, then do its motion with the trigger"); then spells on a button cast by their motion alone;
"we are tracking motion all the time so it gets triggered in unwanted situations" brought the
grips ("what about holding both grips to cast?"), the staff and grab rules followed, and the
MOTIONS page ("a place where you can see the motion spells that are active", "I don't want this to
get over complicated") retired the readied spell: buttons press, motions take both grips, glyphs
draw. A glyph whose skill has a motion casts it at once, as any glyph.

The motions: Nova, the hands together then flung out wide; Frost Nova, both hands pushed down
past the chest (to the waist, not the floor); Static Field, the palms rubbed together then snapped apart; Energy Shield, both
hands up at the face within 35 cm (the forearms crossed or not), held; Thunder Storm, one arm
raised above the head, held; Teleport, the right arm held out, the controller's arc pointed where you want to land, and the fist yanked back; Blaze, one hand struck down the thigh; Frozen Armor, the
left hand from the right hand up to the right shoulder; Shiver Armor, both fists shaken, held at
least 25 cm apart (a tester, 2026-11-05: Static Field's rub "reads as shaking": fists shaken any
closer are a rub, and its count starts over); Chilling
Armor, a hug, held (each hand on the other side, close to the body, up to 12 cm under the eyes; the
owner's hugs held a hand 17 cm under them where 18 was the top, and crossed close to the body they
could cast Energy Shield: that is the hug's now). Every class's motions measure the hands in the reference body's units (owner, 2026-11-05): the hands, relative to
the eyes, are divided by the calibrated controller span over 1.46 m (VR Settings' body calibration; the owner's
span, on which the distances were tuned), capped at 0.8-1.2 and 1 with no calibration (`spellmotion::BodyScale`,
`Input::bodyScale`). A reach, a push or a hand past the eyes asks the same of every body; times are unchanged, and
the hold log ends with the scale. The owner's picks from the list of her spells without one (2026-11-05), each to
a spot of its own (`motions_sorceress.h`): Fire Wall, the right hand swept sideways across in front
of the chest (the Necromancer's Bone Wall sweep; the wall 5 cells away where the sweep's middle
heads); Meteor, the right fist raised overhead and thrown down and forward fast (where the arm
then points from the shoulder: 20 cells with it level, 4 at 50 degrees below; a throw that waits
overhead for Thunder Storm's hold is Thunder Storm); Blizzard, both arms raised overhead and pulled
down in front (8 cells straight ahead; watched before Frost Nova). Meteor and Blizzard land on the
highlighted monster instead when there is one (owner, 2026-11-05: "the meteor has to land on a
selected target if there's one", "also do the same thing with Blizzard"; `aimrules::MotionOnTarget`,
the casting button's pick as the Aim rules take it: its hand's, the other's, the eyes'). Hydra, the left arm swept up fast
in front, toward its spot (the Necromancer's left-arm golem raise; 4 cells away where the arm
heads; an arm raised straight up is Thunder Storm's). The MOTIONS page holds 14 cards. Thresholds in `spellmotion::Tuning`; `spell-motion-test` performs each at three
headings and checks that no other spell's motion, the motion without the gate, or a slow version
casts it. Logs: `Frame spell motion:` (each cast and the way it went, each grip hold let go
without a motion with how far apart the hands went, the highest and lowest hand, the fastest,
each hand's biggest fall in 0.5 s and where the hands ended, for tuning; each MOTIONS page change).
Tuned on the owner's first session (2026-11-03: Nova 28 of 36, Frost Nova 27 of 42, Static Field 16
of 20, Energy Shield 0 of 10): Nova's fling 75 cm wide (was 90), Frost Nova's push 20 cm (was 25)
ending 40 cm below the eyes (was 50) and allowed out to the sides, Energy Shield's hands no longer
crossed and no longer 15 cm out from the face. Tests: `interaction-test` (the box and the cards'
hit bounds, the page's clicks), `interaction-motions-test` (its art).

Teleport by point and pull (owner, 2026-11-05, in the headset: "I do definitely like the targeting
aspect of it, but I want to be able to use that targeting better ... With our arm kind of tucked into
us. It's hard to aim where you want to go"). The same day's first version, a fast pull of the fist
showing the circle and a punch landing there, missed punches that stopped short and showed the circle
as the arm came back after a teleport and at the start of Frost Nova and Blaze. Now the right arm held
out ahead (the fist 30 cm ahead of the eyes or more and 38 cm from the shoulder, not pointing up) and
steady for 0.15 s, the left arm not raised too (out in front at the chest or higher, or up past the
chin: owner, 2026-11-05, "When we raise both arms, the circle shouldn't be drawn for teleport"), shows
where Teleport lands: an arcane violet sigil with a pillar of light over it (`telegraph::TeleportMark`,
`D2R_DepthFog.fx` TeleportSigil and TelePillar), whatever the Aim options; the left arm raised takes it
away at once. Where it lands is the right controller's own pointing, along an arc (owner,
2026-11-09: "we need to be able to pick how far we want to teleport easily, as well as pointing the
direction we want to teleport", then "combine it with the awesome ring ... where the arc would land"):
a violet ribbon thrown from the controller (`teleport_arc.h`, `D2R_TeleportArc.fxh`), its heading the
way and its tilt the distance, landing where it meets the floor, on the sigil. Held level at chest
height it lands about 12 cells ahead, tilted up 45 degrees or more at the farthest, 32 cells, and
pointed down nearer, to 2 cells; the far end changes slowest, for the finest control there. Behind a
wall or a monster the ribbon dims to a third. It follows the controller while the arm stays out and
steady, and holds still through the yank. Without a tracked controller or a known floor, the arm's own
heading as before: the line from the shoulder through the fist, 32 cells away with the arm level, nearer
evenly as it points down, 6 cells at 50 degrees below (`spellmotion::PointSpot`).
The fist yanked back toward the shoulder (18 cm within 0.25 s, mostly back) lands there
(`MotionLanding`, the cast's point within the game's reach, logged `Frame motion aim:`). The arm drawn
in or let down without a yank for 0.6 s, letting the grips go, any other motion's cast or 8 s takes the
circle away; a circle given up logs its longest pull back. Thresholds in `spellmotion::Tuning`
(point*, yank*, aim*); `spell-motion-test` and `telegraph-test`.

Trail (`steamvr/glyph_trail.h`): a 512 x 512 straight-alpha picture, 1 m a side, in the
shared atlas (`panelatlas::Glyph`, beside VR Settings), shown as a room-space quad in the
drawing plane with the stroke's start in the middle. A worker paints it, keeping each
pixel's core, glow and distance to the line between paints: drawing adds only the new
segments, an effect frame only re-shades (at most 30 paints a second, about 11 ms each).
Everything is drawn as light, from the stroke, its id and the time alone, so a job always
paints the same picture. Pale arcane with glints while drawing; recognised, a 0.35 s white
flash, then the skill's element for 2.2 s (`ElementColour`, every class: fire, cold,
lightning, poison, holy, magic, war, nature, bone, curse, shadow, steel; the Warlock by
tree), from 45% of it the exit; refused, grey ash over 0.8 s. Each look is a palette and
some of: a smear carried up or down off the line through scrolling noise (flames, mist,
rays, smoke), particles (embers, ice shards, sparks, drops, bubbles, motes, spores, chips,
blades), arcs re-jittered 24 times a second, echoes of the line by distance, and its exit
(burning edge, cracking cells, flicker, noise dissolve). Logs: `Frame glyph:` (each glyph with its score, the next shape's, corners,
time and the plane it was flattened onto, and the way it cast or why not; a refused
stroke's 24 points in cm; each record change). Tests: `glyph-trail-test`,
`glyph-cast-test`, the picker and GLYPHS page in `skill-categories-test`, and the art in
`interaction-glyphs-test`.

### Ice Bolt visual height correction

New or missing combat preferences default to **Gameplay > Targeting > Keep spell shots level: Off** and
**Gameplay > Targeting > Spell aim assist: Strong**. Players can still choose level shots, Light
assistance or Off in VR Settings; explicit saved preferences are preserved.

Hand-cast Ice Bolt uses the same airborne flight/planar aiming path as Fireball;
Charged Bolt alone keeps its native ground path. Spell visuals now identify the
asset instance root from the native entity list and Transform parent, rather
than taking the first entity without TrackReleasePoint. Ice Bolt's VFX child
also lacks that component, so the previous heuristic could bind the child and
subtract its authored height at the wrong level. Binding only the actual root
keeps the emitter at the physical shot position with the existing +4-unit
child-height compensation. Native costs, damage, speeds and flight remain.

The new list/storage/parent offsets are guarded against local 3.3.93787 code.
Synthetic fixtures visit the release-free child before the root, validate full
entity generations and reject missing/malformed state. Height checks cover Ice
Bolt and Fireball at varied hand/floor heights alongside grounded Charged Bolt.
All 55 native checks pass. The correction still needs an offline headset test
of Ice Bolt in each hand, planar/free aim and concurrent casting. No agent
headset validation or game asset distribution. A bounded first-eight-entities
log records Ice Bolt root classification to help verify the native handoff.

### Potion sipping tolerance

A held potion now begins its 250 ms sip when the rendered opening is within
16 cm of the estimated mouth and tipped at least about 50 degrees from upright.
Once a sip starts, 19 cm / about 41 degrees keeps the dwell alive through small
tracking wobbles. Leaving those bounds resets it. This accommodates headset
clearance and face-position differences; the previous 10.5 cm / 75-degree
requirement could reject a natural sip entirely.

Upright bottles, distant hands, release, tracking loss, menus, recentering and
changed belt items still cannot consume a potion. Only the exact captured item
is requested, once per grab, through the native belt command; the bottle becomes
empty only after native inventory confirms consumption. Feedback uses the hand
holding the bottle. Bounded `Frame potion sip` logs report opening distance,
tilt, gesture completion and native consumption so failed gestures can be
separated from native refusals (including a resource already being full).

Both hands and turned poses are covered by synthetic natural-sip and boundary
wobble checks, alongside the existing rejection/cancellation tests. A Steam
Frame test confirmed the gesture registered, but exposed a second problem:
hiding the native HUD also stopped its belt widget from binding the local
player. Native commands were handled without consuming anything, even with
mana missing. Before dispatching a validated sip, the UI adapter now refreshes
that hidden belt's owner with the game's own setter and verifies the result.
It leaves HUD visibility and native potion rules unchanged, keeps no widget
pointer between requests, and still requires confirmed inventory removal.

The native-belt fixture covers an uninitialized hidden belt, rebuilt layouts,
player/session changes, missing widgets, unsupported signatures, rejected
commands without retries, and unchanged desktop routing. On 2026-10-14 the owner
confirmed drinking works on Steam Frame / SteamVR (Steam edition, offline
Paladin). Runtime logs confirmed the hidden belt owner changed from -1/type 6
to the local player, followed by consumption of the exact captured mana potion.

With rune beams set to **High**, **High runes start at** selects the first rune, from El through Zod (default Vex). It saves `[loot] rune_min` and applies to both local and network loot scans. All runes ignores this cutoff.
