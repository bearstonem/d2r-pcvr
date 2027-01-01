# VR performance investigations

## See-through draws at the edges, December 22

**Played on the tester's PC** (RTX 2070 SUPER, 2048x2048 an eye, Virtual Desktop at
72 Hz), real frames a second over 10 seconds: Sewers 24-30, Lut Gholein 20-27,
Rogue Encampment 21-25, Blood Moor 18-23. Before, the tester saw 11-15; that is not
from a log of the same spots. Drawing both eyes in Lut Gholein took 18.6 ms on Full
and 13.8 ms on Max speed. At another spot there, and in Stony Field, the level alone
did not change the frame rate.

What led here: on the tester's PC, Lut Gholein took about
45 ms of GPU time for both eyes in one session (rain seen there) and about
30 ms in a later one, at matching spots with the same settings. The number of
see-through draws did not follow the difference, so the suspicion is what each
one costs in pixels. That rain is the cause is not proven.

Fixed and eye-tracked foveation left every blended draw at full quality across
the whole eye, so rain, smoke and fire paid the full price where the solid
world was already at 2x2 or 4x4. Blended, depth-tested, single-sample draws now
take a rate image of their own: `[render] foveation_see_through`, VR Settings >
Graphics > Optimization > Effects quality (Full to Max speed). It is a ladder of its
own, whatever the solid world's rate (`SeeThroughRings`, foveation_math.h):
0 full quality, 1 and 2 2x2 edges, 3 2x2 then 4x4, 4 4x4 edges (default),
5 and 6 a smaller sharp centre, 7 2x2 in the centre too, 8 4x4 everywhere. It
is read live, and shown before Apply while VR Settings is open. Draws with
alpha to coverage or logic operations stay at full quality. It works with Lower
detail at edges off as well: then only see-through draws take a rate.

**Proximity effect optimization** (`[render] effects_proximity`, the row under Effects quality;
Light by default). Effects far away take 2x2 pixels at least from a first
distance and 4x4 from a second: Light 8 and 16 m, Medium 5 and 10 m, Heavy 3
and 6 m (`FarEffects`, foveation_math.h). Closer ones keep Effects quality, and
nothing is ever left out. The game batches effects into shared draws, so the
distance of a single draw is not known. The see-through rate image is made
coarser in places instead: only in the tiles a far effect fills and no known
closer one touches (`SoftenFar`). The places come from the effect components
(`vr/near_effects.h`), read on the game thread every 200 ms, carried on along
their flight in between and put in each eye's picture every pass. Their sizes
are not known: a close one is taken large, a far one small. What has no
component, such as an effect made since the last read, is softened where it
crosses a far one. An effect softens 10% farther out than it sharpens, so it
does not flicker. An effect's pixels fall with the square of its distance, so
far ones are the cheap ones: this can only save where many stand far off in the
sharp centre, and with Max speed nothing is left to lower. On Off nothing is
read, and the rate image is the plain one.

Nothing covers the whole view as a picture any more, at any effects quality:
low life's blood, Arcane Decay's low mana blue, the guard strain shadow and the
hit direction glows are one triangle an eye over its own picture (`visor_tint.h`,
`TurnWarp::Tint`), no texture, no upload, no headset layer, and nothing at all
while none shows. As pictures the first three were each a head-locked quad over
the whole view; the owner measured almost half the speed lost with the blood or
the mana one showing, with frame generation on and Max speed (2026-12-22). Where
that time went is not measured. The shader's blood cost about 0.3 ms an eye
(GPU timer) before it grew with every bit of life lost. A pixel looks at one column of each set
of runs, and leaves early where there is none. The pool's noise is worked out only near
the rim and the finger streaks' only while a wipe shows. Counted in the shader's hashes a pixel, at most: 20 before;
now 12 inside and 20 at the rim. Log: `Frame visor tint: ... drawn`.

Below 15% life the whole picture loses color, in the same pass (`TintFadePS`). Color cannot
be taken out by blending, so the eye is put together in a texture instead of its headset
image (`FadeCanvas`: the game's picture, then the hands' elements, wards and belt potions)
and the pass draws it into the image, faded, with the blood over it. No picture is copied
twice for it; the pass then covers every pixel and reads one texel. Above 15% the eye goes
straight into its image as before. The texture, one eye's size and shared by both eyes, is
made the first time it is needed.

Log: `see-through at the edge rate N` at the end of the `Frame foveation
coverage` line, and `blended` in the same line falling by as much. To look for
in the headset: blocky rain, smoke, fire or world labels toward the edges.

`[debug] effect_census=1` writes the particle effects alive every ten seconds
(`Frame effects: N x <asset>`), to find which effect rain is. It only reads,
on the game thread, and is off by default. Effects the game draws without an
effect component are not in it.

## Between the eye passes, and the mod's own hooks, December 3

The in-plugin draw sampler only looks inside an eye pass. To see the rest, an
out-of-process sampler (50 Hz on the draw thread, a stack walk a sample, the
thread paused about 2 ms each) took 10 s of calm play and 40 s of a fight. It
split each sample by whether the game's per-pass draw (`sDrawGameScreen`,
`0x93B40`) was on its stack. In the fight (25.7 pairs a second, 26-36
monsters) 79% of the draw thread was inside the eye passes and 21% between
them, about 8 ms a pair:

| Between the passes | about, a pair |
| --- | --- |
| The game's own tick (its simulation) | 4-5 ms |
| Frame end through the frame generation layer and SteamVR | 1.4 ms |
| Frame begin, poses, input | 0.6 ms |
| The mod's own code in the tick | 1.5 ms |

The frame generation layer (OFXR Bridge 0.2.1) reads its INI file in every
`xrEndFrame` (0.07 ms a pair). Its one build is named `_diagnostic`, after its
optional flight recorder, which is off; there is no other build to use.

Counting only the mod's own code (each sample given to its innermost mod frame
when nothing of the game lies between it and the leaf), the mod took about 10%
of the draw thread, 4 ms a pair. The largest parts had one cause, guarded reads
(a system call each) made over and over for an answer that did not change:

- **The nearby-entrance search** (`NearbyEntranceInteraction`, about 1 ms a
  pair, inside the passes). The game's panels ask for Interact's target in
  every pass, several times, and with nothing under the pointer each ask walked
  the hero's rooms (up to 417 cells, a read per field), even outdoors with no
  entrance near. It now searches once a game draw (`GameDrawNow`'s serial); an
  ask outside a game draw, such as the cast of an A press, searches afresh.
- **The upper-body skin hook** (about 0.4 ms a pair). It runs for every bone
  fill (about 4,000 a pass) and took a shared lock to scan 16 slots that fill
  only for other players' bodies, so offline it never found one. It now skips
  the lock and scan when nothing was published within the slots' lifetime.
- **The room height hook** (`roomstitchvr::Height`, about 0.4 ms a pair in the
  tick). For each of the four directions it read every neighbour's pointer and
  both coordinates again. It now reads each neighbour and its place once, and
  neighbouring fields together: about 40 reads a room instead of about 100
  (`room_stitch_test` counts them).

## popcorn_sim_once and popcorn_update_once: the particle systems once a pair, December 3

With the hitches gone (`upload_pool_ahead`, below), a 41-50 monster fight
still cost about 7 ms of game update, 20 ms for the left eye's pass and 15 ms
for the right eye's, with the draw thread 96-98% busy. Inside each pass the
game's system update (`0xE39390`, `UpdateSystems`) took 2.1 ms, the same in
both eyes. The largest parts were the particle system's:

- the simulation, `0xEC27F0`, 0.5-0.7 ms (the task "Popcorn Simulation"); it
  also starts the simulation job the render waits for;
- its update from the game's entities, `0xEBF040`, 0.4-0.6 ms;
- a per-entity update, `0xE3A8C0` with its dispatch `0xDF1B40`, about 1 ms
  (not touched: it has other callers, and this mod poses the hero per eye).

Both particle systems take the particle singleton (`[0x142800080]`), the frame
time and the entity registry; nothing per eye. The second pass of a pair runs
with the frame time held at 0.01 ms and the same game state, so they only
repeat the first pass's work. Each now returns at once in a second pass, behind
its own key (`[game_patches] popcorn_sim_once` and `popcorn_update_once`), so
a fault can be told apart. The skipped simulation would have moved the
particles 0.01 ms.

Log: `popcorn_sim_once applied` and `popcorn_update_once applied`, then every
10 s: the second passes that left each out.

**First fight** (December 3, 21:55, 26-45 monsters): both left out in every
second pass (230-440 a 10 s). In the busy stretches (left pass 12 ms or more)
the right eye's pass was 61% of the left's, against 79% in the fight before:
left 18.3 and right 11.2 ms on average, against 15.8 and 12.4. That is about
3 ms a pair at the same load, more than the two systems' own 1-1.3 ms; the
second pass probably no longer waits for a simulation job of its own before its
particle collect (not checked). The owner saw no difference between the eyes.

## particle_mesh_guard: the busy-fight crashes, December 3

Both crashes in busy fights on December 3 came from the same place in the
particle system's mesh draw builder (`0x10364D0`, under `Popcorn
CollectDrawCalls`). For an instanced mesh, the builder first lists one model
entry per instance (`0x100F200`). It then loops over the draw's instance count
(`[r14+0x1C8]`), and each instance reads its entry from that list. The list can
be shorter than the count, because `0x100F200` leaves out an instance whose mesh
id no model in the draw holds. The game's bounds check then only asserts, and
the read goes past the list's end. Each crash report has the assertion
`dynamic_array.h` `n < m_size` just before the crash:

- 16:33, n 166 of 166: the bad entry gave the object pointer 2, and the bone
  fill read through it at `0xF3EC84`. The block it filled was valid. (This
  crash was first put down to the upload pool running out at 223 pages; that
  was wrong.)
- 19:28, n 729 of 729 (`palette_once` and `upload_pool_keep` in, 40 pairs a
  second, 80 pages in flight at most): the entry was null, read at `0x10367C0`.

**The guard.** `[game_patches] particle_mesh_guard` turns the bounds check's
failing branch into a jump to a few bytes of new code. They count the cut and
leave the loop through its own exit. The instances already drawn are kept. That
view leaves out the rest of that one draw for one frame. The two later reads of
the list in the loop test the same mesh flags with the same index, so they pass
whenever the first does. It is on for every install, like
`effect_listener_guard`.

Log: `particle_mesh_guard applied`, then a line every 10 s only when it cut a
loop, with the count and the session's total.

**First fight with it** (December 3, 19:50, up to 42 monsters near, the
biggest yet): 664 loops cut in 20 s (562, then 102), and no crash. At the peak
it ran 22-27 pairs a second. A frame used up to 73 pages in one pool, with 151
in flight, and the second eye took up to 896,567 bone blocks in 10 s from the
first. Before and after the peak it ran at 39-44 pairs a second.

## palette_once: one bone block a pair, December 3

**What the upload pages hold.** Each 24 KiB block that `upload_pool_keep`
(below) keeps is one skinned draw's bone palette. That includes monsters, the
hero, and the particle system's animated effect meshes. The draw builder
(`0x10364D0`) takes the block at `0x1036F67` (`0xF159A0`: `0x6000` bytes,
alignment `0x100`). It fills the block at `0x1036FE3` through `0xF3EC70`, which
copies `count × 48` bytes of the object's 3×4 bone matrices into each half:
this frame's at the start, and the frame before's at `+0x3000`. The object is
in `r13` and the bone set in `r15d`.

Both eye passes of a pair draw the same game frame, so the second pass's
blocks are the first's filled a second time. In the December 3 fight that was
half of the 40-75 pages a frame.

**The patch.** `[game_patches] palette_once` sends the two calls through a
code cave:

- In a first pass, the allocation is the game's, and each `(object, bone set)`
  records its block's description (24 bytes) in a table for the pair.
- In the second pass, a match returns the first pass's block, and the fill
  that follows is skipped. The GPU may still read that block for the first
  eye, and the bytes would be the same anyway.
- A draw only the second eye has, a draw that stands alone, and every first
  pass take and fill their own blocks as the game does.

**Why it is safe.** A block stays the pool's until three of its frame
advances later, at one advance a pass. Every pair waits on its GPU fence
before the next begins (transport `EndPair`). So the second eye's draws are
done with a block before it can come back.

Log: `palette_once applied`, then every 10 s: the blocks the second eye took
from the first (and the MiB of upload saved), those it made anew, those first
passes kept, and those not kept (table full). With `upload_pool_keep`'s line,
the busiest pool's "in flight at most" should be about half what it was.

**First fight** (December 3, 19:28, the same area): up to 462,947 blocks in
10 s taken from the first eye (about 10.6 GiB of upload not made again), and
2% made anew. The busiest pool held at most 80 pages in flight, against 192
before, at 40-45 pairs a second. The owner saw nothing wrong in either eye. The
game crashed later in the fight, in the particle mesh list read that
`particle_mesh_guard` (above) now guards.

**No lock, and no sharing within a pass** (December 3, 20:10, a draw-sampler
capture at 21-27 pairs a second). The table's one lock cost about 0.7 ms a
pass: `RtlReleaseSRWLockShared` and the hook's own probe were 0.4-0.8 ms of
Popcorn's 5.4 ms on the left eye, with several render threads on one lock word.
The table now takes none: a first pass claims a slot with one
compare-and-swap and publishes it with a release store, and a second pass only
reads. Its counts are each thread's own, handed on 64 at a time.

A build that also let draws of the same pass share one block (the same object
and bone set asked for again) found none: 0 of about 4,000 blocks a pass, in
both eyes. Each block is a different object's or sub-mesh's (monsters, corpses,
the hero and effect meshes all go through Popcorn's collect), so that idea was
dropped.

**One cache line an entry** (December 3, 23:35, the out-of-process sampler).
With the lock gone, the hook's own time was still 1.4-1.9% of the draw thread.
25 of its 33 samples sat on the instruction after the first pass's writes into a
new entry. An entry was 48 bytes, so two of three straddled two cache lines:
the compare-and-swap missed on the first and the descriptor's tail missed again
on the second. An entry is now 32 bytes, half a line:

- the object and the bone set are one key word (`gamepatch::PaletteKey`; a user-mode
  address fits in 47 bits, a bone set in 16);
- the claim and the publish are one state word, the pair with a busy bit while
  it is written;
- the descriptor's last word, always the block's size (`0x6000`), is not kept.

The first pass also asks for the slot's line before it calls the game's
allocation, so the line is there when the claim needs it.

## upload_pool_keep: busy fights, December 3

**The fault.** Fights in Bloody Foothills (level 110, 20-55 monsters, D2RLoader
1.4.0) fell from about 44 pairs a second to 5-6, and once to 0.8. The draw
thread was idle half the time, and each eye's GPU span was 50-57 ms. An
out-of-process stack sampler (50 Hz, draw thread) put about half its time in
the graphics kernel: `NtGdiDdDDIDestroyAllocation2` (20-23%), `Lock2`
(17-21%), `FreeGpuVirtualAddress`, `CreateAllocation`, and a residency wait in
resource creation. All of it was under one game routine.

The game's renderer hands out upload space from pools of pages. The pool that
particle (Popcorn) draw calls fill has pages of 1.5 MiB, and those calls take
24 KiB each (`0x1036F61`: size `0x6000`, alignment `0x100`). A page goes back
to the pool's spare list three frames later, in the frame advance at
`0xF15AA0`. Spares beyond the pool's cap (`[pool+0x64]`, 8 here) are destroyed
there with `Release`, and made again (`CreateCommittedResource`, then `Map` at
`0x10EC180`) when a frame needs them. A read-only probe of the live pool
showed 2 pages in flight in calm play, and 140-158 in the fight. That is 40-75
pages a frame with two eye passes, so every frame destroyed and re-created
about 50 pages. The in-plugin draw sampler named the task: `Popcorn
CollectDrawCalls` took 39.5 ms a pass, against 0.27 ms in the 1.3.1 capture
of November 23 (a level 90 fight with 20 monsters).

**Not the cause.** D2RLoader: its frames are only the outer wrappers in the
chain (its WinMain hook, the main loop, and the loading screen's wrapper
around `D2Prism Render`). The combat observers: a build without them was a
slideshow too. The spot-light shadow assertion: it fired on the
character-select screen. Older 1.3.1 fights were mostly at level 90, and dense
ones there fell to slideshows as well (0.8 pairs a second with 36 monsters,
November 12).

**The patch.** A hook on the frame advance (fingerprint: its first 131 bytes,
which prove the lists, the spare count and the cap compare). While a pool's
frames needed more pages than it keeps, the advance runs with a cap of the
most one frame used in the last 4 s, plus a quarter and two. The game's own
cap is back as soon as the advance returns. When frames need fewer pages
again, the number kept comes down 4 pages an advance and the game frees the
rest itself, so nothing is held after a fight. Writing the cap to 256 by hand
in a live game held the same fight at 34-40 pairs a second.

**The crash in that test** (223 pages in flight) was not the pool running out:
the block was valid, and the object read past the end of a particle mesh list
was not. See `particle_mesh_guard` above. The log line `upload_pool_keep 10 s:
... in flight at most` still shows how many pages a fight holds.

Log: `upload_pool_keep applied`, then every 10 s while a pool keeps more than
the game would: each pool's page size, the most pages a frame used, the most
kept spare, the most in flight, the pages made (and the most in one frame), and
the pages let go. `[game_patches] upload_pool_keep=0` written by hand takes it
out.

**One peak for the pools of a page size** (December 3, 20:29). In the 40-55
monster fights the left eye's pass jumped to 57-107 ms every second or two,
all inside `Popcorn CollectDrawCalls` (62.7 ms at most, against 4.1 ms on
average). Page making and mapping (`0xF15590`, `NtGdiDdDDILock2`) and
destroying (`NtGdiDdDDIDestroyAllocation2`) still cost about 0.5 ms each a pass
on average. There are three 1.5 MiB pools, and which one a render thread's
draws use changes from frame to frame. Each kept spares for its own peak of the
last 4 s, so a pool idle that long met the busy one's load with no spares and
made 60-odd pages in one pass. The pools of one page size now keep spares for
the busiest of them. A pool keeps only pages it has had, so this holds pages
through a fight, not more than the fight used.

**Two frames, and pages made ahead** (December 3, 20:41, 41-46 monsters).
The count of pages made showed that one shared peak was not enough. The busiest
pool made 967 pages and let 908 go in 10 s, up to 55 in one frame, while it kept
89 spares and its frames used about 70. A page stays in flight for three frames,
and the busy draws land in a different pool from pair to pair. When the same
pool draws the busy left eye of two pairs running, the first one's 70 pages are
still in flight, so it owns about twice a frame's pages for a moment. A cap of
one frame and a quarter let the second set go a few frames later, and it was
made again the next time. That caused 15 hitches of 56-115 ms in 40 s.

Now a busy pool keeps two frames' pages, a quarter and two (`PoolKeepFor`).
With `upload_pool_ahead`, a pool that drew busy frames in the last 30 s makes
those pages ahead, one per advance, until it owns that many. It does this
through the game's own page call (`0xF15590`, proven with the creation path
that links the new node nowhere): the spare list is set aside so the call makes
a page, then the page goes to the end of the spares. A fight that grows then
finds its pages made over a second or two instead of dozens in one pass. Two
busy pools at 70 pages a frame own up to about 160 pages each (240 MiB), the
same pages the game's own frames held at the worst moment, kept through the
fight and let go a few per advance after it.
`[game_patches] upload_pool_ahead=0` turns off making ahead.

## Game-thread target scans, November 22

The November 22 SteamVR session on game build 3.4.95041 recorded about 21
target scans per second in combat, averaging 0.39–0.48 ms per scan. The
offline and host-assisted scans now read each monster's header, data pointer,
path pointer and next bucket link in one guarded copy. The pointers and
coordinates are read fresh on every scan.

A Windows benchmark ran the old and new offline scans over the same 128
synthetic unit records using the production guarded reader. Both selected
the same 64 targets in order, with identical coordinates and visibility,
and made 92 relation and 64 line-of-sight calls to test doubles. Guarded
reads fell from 723 to 402 per scan. Across 31 alternating batches of 20
scans, median batch time per scan fell from 355 to 199 microseconds.
In-game scan time and headset frame rate still need a matched run.

## Map and chat draw callbacks, November 22

In the Players 7 Rocky Waste headset run the two eye passes averaged 23.6 ms
combined. Both passes call the HUD filter for ordinary world and interface
draws. The filter now tracks which command lists have entered a map or chat
scissor. Ordinary draws can return after one membership check. A possible
match takes the HUD lock once and verifies the list and its region.

A single-thread Windows fixture ran the old and new draw and scissor callbacks
with a mock render-target bind. Each group included 80 world draws, 16 ordinary
HUD draws, two map draws and two private chat draws, alternating indexed and
non-indexed calls. Each sample timed 50,000 such groups including scissor
changes. Median CPU time across nine samples per build was:

| Map in the fixture | Before, µs per 100 draws | After, µs per 100 draws |
| --- | ---: | ---: |
| Corner | 1.39 | 0.48 |
| Full | 1.68 | 0.51 |

Both versions suppressed the same draws and selected the same chat history.

Two headset sessions used the same offline Paladin in the Players 7 Rocky
Waste, with SteamVR/OpenXR 2.18.4, 3072 × 3072 eyes and NVIDIA Medium frame
generation at 50% scale. The comparison uses complete ten-second intervals
wholly in the area. Stage times are weighted by native stereo pair count.

| Rocky Waste gameplay | Before | With the HUD change |
| --- | ---: | ---: |
| Native pairs measured | 7,571 | 5,952 |
| Both eye passes, ms per pair | 23.62 | 20.85 |
| Full cycle, ms per pair | 29.08 | 25.21 |
| Native stereo pairs per second | 34.4 | 39.7 |
| Pairs taking at least 30 ms | 36.7% | 17.5% |

The newer session also spent less time in XR end (2.05 to 1.21 ms per pair).
The encounters varied and the headset logs time the complete eye passes.
Only the synthetic benchmark isolates the HUD callbacks' contribution.

## Draw thread: props only on contact, November 24

**Measured in the test only; not yet in a headset.** The owner asked to "only
activate physics objects in the world when/if contacted". What ran for props
nobody touched, before this change:

- every prop the scan listed (the 160 nearest within 3 m) and every surface
  under them became a static Box3D body as soon as it was listed, on the draw
  thread, and was destroyed when it left reach. The world took no step with
  nothing moving (November 10), so these bodies cost little per frame, but
  making them did: entering an area, or walking among props;
- while any prop was listed, each held weapon (hand, blade and motor joint
  with weight on) was a body, placed every frame;
- a bottle let go of kept the world stepping at 120 Hz for the 20 s it lay
  there, asleep or not.

Now a prop is data until a weapon, spell or moving thing reaches it, or
something moving comes near it (see
[Bodies only on contact](../docs/KNOCKABLE_PROPS.md#bodies-only-on-contact));
at rest the weapons are poses, frozen props and surfaces let their bodies go,
and sleeping bottles take no steps. `prop-rest-cost-test` builds a room with a
prop every 30 cm on six tables and the floor (160 listed within 3 m: cups,
plates, books, apples, pails), then times the draw thread's calls into the
bottle and prop world (Release, -O3, the test machine, three runs each):

| | before | after |
| --- | --- | --- |
| entering an area: 160 props listed | 1.44-1.58 ms (worst 2.4 ms) | 68-72 us (worst 124 us) |
| the same 160 scanned again (twice a second, standing) | 9.5 us | 11.8-12.1 us |
| walking among them: a scan (twice a second) | 150-154 us (worst 218 us) | 25-26 us (worst 33 us) |
| walking, swinging over them: a frame | 1.82-1.88 us | 1.35-1.36 us |
| standing, swinging over them: a frame | 1.70-1.76 us | 1.31 us |
| a bottle let go of among them, its first 10 s: a frame | 12.9 us, 1198 steps | 3.7 us, 169 steps |
| the same bottle with no props about | 11.4 us, 1198 steps | 2.1 us, 169 steps |

The bodies made on contact cost what they did before once something moves:
`prop-heft-test`'s twelve cups and three weapons stepping were 45.0/45.7 us
a frame (weight on/off) before and 44.4/46.8 us after, the same within noise,
and its whole table of knocks, masses, thuds and slips is identical.

Still running for props nobody touches, unchanged here:

- **The scan** (`vr/prop_scan.cpp`), on its own worker thread every half
  second while physical melee is on: it reads the renderer's transform,
  id and bounds storages. The field log of November 23 (Rocky Waste) gave
  0.6-2.1 ms a scan; it does not touch the draw thread. It is how a prop
  near the player is found at all.
- **Wall cells** (`vr/wall_cells.cpp`) around the player while any prop is
  listed, so walls are there before the first knock: one 32 x 32 sample on
  the game thread every half second, 36-106 us each in that log (about
  0.08 ms a second).
- **Per frame** the weapons' sweeps are tested against every listed prop's
  bounds (the 1.3 us above).
- **Hanging fixtures** are the game's own partial-ragdoll physics; the mod
  only stops the second eye of a pair from stepping them again
  ([hanging fixtures](../docs/HANGING_FIXTURE_PHYSICS.md)), which saves work.
  Nothing of the mod's runs for them while untouched. The monsters' bodies
  (`limb_physics.cpp`) already made ragdolls only for a weapon within 0.6 m
  and took no step without one.

**What to read in the next log.** `Frame props: ten seconds: ...` now has
`Box3D bodies most=N`: the most bodies the props and their surfaces held at
once in those ten seconds. Standing or fighting among props without touching
one, it should be 0; after a knock, a few, and 0 again ten seconds after
everything is still.

## Draw thread: props with weight, November 12

**Measured in the test only; not yet in a headset.** Props with weight
(`prop_heft.h`, [knockable props](../docs/KNOCKABLE_PROPS.md#weight)) give
each weapon a dynamic body and a motor joint in the bottle and prop world on
the draw thread, where it was one kinematic body. The world still takes no
step at rest: the weapons are placed, not stepped, until a bottle or a prop
moves. Stepping, `prop-heft-test` ran twelve cups moving and three weapons
sweeping them for two seconds at 90 frames a second: 45.5 us a frame with
weight off and 44.9 us with it on (237 and 238 steps of 1/120 s), the same
within noise. Per frame, each weapon touching nothing reads its contacts
once (`b3Body_GetContactData`, one entry) and may set its mass data, and after
the frame's steps what the blades touch is listed (8 entries each) for freezing. No
allocation beyond the `pressed` list, which keeps its capacity.

## Scene depth on the recording threads, November 22

The Rocky Waste headset log shows the private 3072 × 3072 scene depth copy
active. While tracking depth, the plugin checked every resource barrier under
one mutex. Recording threads now read a shared mask once per batch. They take
the mutex only if a resource might be tracked, then verify the device and
resource and apply transitions in order. Binding a depth view also resolves
its resource once for both the description and the tracker.

A Windows CPU fixture replayed both barrier callbacks with four tracked
depth resources. Every eighth four-resource batch contained a depth
transition. Out of 256 batches, the old callback took the mutex 256 times and
the new callback took it 84 times, including hash collisions. Both selected
the same depth resource and state after each batch. The original headset log
did not count barrier batches or time this callback individually.

The follow-up headset run was slower. Both runs used an offline Paladin in
the Players 7 Rocky Waste with 3072 × 3072 eyes, SteamVR/OpenXR 2.18.4 and
NVIDIA Medium frame generation at 50% scale. Each mean below covers complete
ten-second intervals within the area. Stage times are weighted by pair count.

| Rocky Waste gameplay | Previous dev build | With the depth filter |
| --- | ---: | ---: |
| Native pairs measured | 5,952 | 4,518 |
| Native stereo pairs per second | 39.7 | 34.7 |
| Both eye passes, ms per pair | 20.85 | 23.90 |
| Full cycle, ms per pair | 25.21 | 28.80 |
| Pairs taking at least 30 ms | 17.5% | 39.8% |

One interval in the new run included the exit menu. Excluding it gives
34.1 native pairs per second over 4,100 pairs. The runs used different live
encounters. Those two runs alone could not isolate the depth filter.

The last complete town interval before the Rocky Waste measured 16.75 ms for
both eyes on the previous build and 16.53 ms with the filter. The field routes
differed. Of 480 camera samples in the new run's menu-free timing windows,
11% had a sample in the earlier run within 10 game units and 15 degrees of
horizontal view direction. With menus excluded, the two eye passes took
3.57 ms longer. The logged effects and Present portions together accounted
for 0.03 ms of that difference.

To measure the filter within one encounter, configure a diagnostic build
with `-DD2RVR_COMPARE_DEPTH_BARRIERS=ON` (default off). The two-eye renderer
alternates blocks of 32 native pairs in always-lock, filtered, filtered,
always-lock order. Both modes maintain the same depth table and use the same
depth-view lookup. Each block's first four pairs allow the pipeline to settle.
`Frame depth compare` reports the mean cycle and eye time for the remaining
28 pairs and samples recording-thread callbacks at randomized intervals
averaging one sample per 64.5 batches. The reported callback time includes
lock waits and clock overhead. Use complete four-block groups inside one area
with menus closed, and compare the two modes within each group.

On November 23 the same offline Paladin ran this comparison in the Players 7
Rocky Waste. With menus and transitions excluded, 74 complete four-block
groups provided 4,144 native stereo pairs per mode.

| Within the same encounter | Always lock | Filter enabled |
| --- | ---: | ---: |
| Samples taking the lock | 100% | 12.6% |
| Mean sampled callback time, ns | 206 | 115 |
| Mean time for both eyes, ms | 19.07 | 19.31 |
| Mean full stereo cycle, ms | 23.53 | 23.79 |
| Native stereo pairs per second | 42.51 | 42.03 |

The filter saved about 0.019 ms of estimated recording-thread time per
pair, summed across threads. It produced a shorter full cycle in 36 of
74 groups. The median paired cycle difference was 0.07 ms slower, with the
middle half of groups ranging from 0.95 ms faster to 1.26 ms slower. This
run shows cheaper barrier callbacks and no consistent frame-rate gain. It
did not reproduce the earlier 3.57 ms increase in eye time.

The draw thread used a median 98% of one core over 21 complete field
intervals. The mod's skeleton pose hook averaged 35,798 calls and 81,961
guarded reads per second over 20 complete intervals. Its time summed
across threads averaged 170 ms per second. The share of that work that
holds up the draw thread remains to be measured.

## Frame generation's wait, November 10

**On for every install since the headset run of November 11**: no key in the
shipped INI, nothing in VR Settings. It acts only while frame generation makes
frames on SteamVR with Both eyes. `[render] frame_generation_late_wait=0`
written into the installed `d2r_pcvr.ini` by hand takes it out, live.

**The run** (SteamVR, headset at 120 Hz, OFXR Bridge 0.2.1 NVIDIA Fast, Both
eyes, a field fight, switched on live after a minute):

| | before | with the late wait |
| --- | --- | --- |
| pairs a second | 55.2 | 59.4 to 59.9 |
| the runtime's wait, ms a pair | 4.41 | 0.01 to 0.05 |
| the wait called, ms after the last xrEndFrame | 2.05 | 7.0 to 8.8 |
| pairs with a cycle of 16 to 17.5 ms | 180 of 552 | 501 to 552 of about 598 |
| xrEndFrame's submit, ms | 0.96 | 2.0 to 4.9 |

Every pair took the late order; no wait or begin failed. It stepped aside and
came back by itself around menus and a change to By turns and back, with the
reason in the log. Two things to look at again: 17 switches within two seconds
around one menu, and one 396 ms pair as frame generation stopped making
frames. The owner: "everything worked great". Not tried: 90 Hz (where the
extra pose latency is larger, up to about 9 ms by the reckoning below),
Virtual Desktop, FidelityFX.

**Measured, November 10** (SteamVR, headset at 120 Hz, Both eyes, a field
fight, the pacing lines below). With frame generation off the game held
59.5 to 60.0 pairs a second: cycles of 16 to 17.5 ms, the runtime's wait 2 to
4 ms and shorter as the work grew. With frame generation on (NVIDIA Medium or
Fast, no difference) it ran 53 to 57: the same 12 to 15 ms of work, but a wait
of 3 to 6 ms on nearly every pair whatever the work, and cycles spread over 16
to 20 ms. OFXR Bridge's own log for the same session: the game's `xrWaitFrame`
3.7 ms on average, 99% of it in the bridge's wait for its synthesis.

**What the bridge does** (release 0.2.1). Once it makes frames on SteamVR, a
thread of its own makes every frame call to SteamVR, one a headset frame, and
the game's calls are answered by the bridge. The game's `xrWaitFrame` no longer
sleeps to a display slot. It returns a time and twice the headset's period, and
then holds the game until the GPU has finished the bridge's last synthesis.
That synthesis is on the game's own D3D12 queue, behind both eyes of the pair
before and the optical flow for them. So the hold is the wait for the GPU that
`[render] defer_gpu_wait=1` took out of the pair's end, back at the next
pair's start: the game's thread idles 3 to 6 ms while the GPU finishes, then
does its 12 to 15 ms of work. What keeps the game from running ahead of the
headset is elsewhere: the bridge's `xrEndFrame` waits until its thread has
taken the generated frame of the pair before.

**What the key changes.** The hold ends at a fixed moment, when the GPU is
done, however early the game asks. So the game asks later. A pair with the
late wait:

1. `Begin` (`steamvr/transport.cpp`) finds the head, the eyes and the hands at
   once, for the time this pair's `xrWaitFrame` is expected to give: the last
   wait's time and one period on (`steamvr/late_wait.h`), a headset frame more
   for each one the game ran over. The frame's input step runs as before.
2. The first eye is drawn.
3. Before the pair's first image is taken (`Capture`, at the first eye's
   present) come `xrWaitFrame` and `xrBeginFrame` (`SettleFrame`). That is
   about 8 ms after the last `xrEndFrame`; the synthesis was done about 6 ms
   after it in the session above. If it is not done yet, the bridge holds the
   game there for the rest, as it did before at the start.
4. The second eye, then `xrEndFrame` with the time `xrWaitFrame` gave and the
   eyes' poses as they were drawn.

The calls keep their order on the one thread: one `xrWaitFrame`, one
`xrBeginFrame`, one `xrEndFrame`. Only the mod's own work moves in front of
them, which OpenXR allows (the panels' uploads in the input step take their
images before the frame begins on such a pair, as the first upload of a session
always has). The poses' time and the frame's time are the same when the game
keeps its rate, and a headset frame apart when a pair slips; SteamVR turns the
picture from the pose it was drawn with to the one at display either way, and
with the bridge's thread up SteamVR is given that thread's own time, not the
game's.

It is used only on a pair of both eyes, on SteamVR, while the readout says
frame generation is active, and while the last wait's period was twice the
session's shortest: the bridge doubles the period only while its thread is up,
and that thread stops for every frame without the eyes (a menu) and for every
change of settings. The sign can be wrong, since SteamVR by itself gives a
late caller a longer period. Then a wait that does sleep to a display slot
comes after the first eye for a frame, which costs that frame some lag and
nothing else. Every other frame, and every frame with the key at 0, waits
first as before. The order is decided when a frame is opened, so it only
changes between frames.

**What it should give, and cost.** The wait near zero and 60 pairs a second at
120 Hz whenever the work fits 16.67 ms. The lag: the head is found as early in
the pair as before, but what is left of the two headset frames after the work
is now spent in `xrEndFrame`, after the picture is drawn, where it was spent
before the head was found. That is about 3 to 4 ms more from head to picture at
120 Hz with 13 ms of work, and up to about 9 ms at 90 Hz (22.2 ms a pair),
where the game was not short of time in the first place. SteamVR's reprojection
covers a turn of the head; the hands and the body's place in the room get the
whole of it.

**Why not the next frame's wait from a second thread.** That was the first
plan: `xrWaitFrame` for the next frame on a helper thread while this one is
drawn. On 0.2.1 it cannot work. With the bridge's thread up, two waits are
outstanding at every `xrEndFrame`, the bridge no longer takes the frame for the
newest, and no generated frame is made. Without its thread, the second wait
goes to SteamVR, and the bridge's own second frame inside the game's
`xrEndFrame` then waits for a frame nobody can begin: the game hangs. (Later
releases of the bridge fixed that hang; their other changes stalled SteamVR's
`xrEndFrame` for seconds here, so the mod stays on 0.2.1.)

**Reading a session.** The log says `Frame generation: late wait on: ...` and
`... off: <why>` when the order changes (a line a second at most, with the
number of changes since). In the ten-second lines `XR begin ... (wait ...)`
counts only a wait made there; `pairs by the runtime's wait` counts the wait
wherever it was made, and a new line says where:

```text
Frame pacing: the runtime's wait 0.21 ms a pair, called 8.10 ms after the last xrEndFrame | late (after the first eye's draw) on 598 of 600 pairs, its time 0.02 ms from the poses' (mean)
```

A late wait is inside the `left` pass's time in `vrcam: a pair, ms`. What
would show it works: nearly all pairs late, the wait's bins in `<1`, `pairs by
cycle` in `16-17.5`, 60 pairs a second, `XR end ... (submit ...)` longer by
what the pair has to spare.

## One present a pair, November 10

**Measured once, November 10** (SteamVR, headset at 120 Hz, frame generation
on, Both eyes, a field fight; switched on live, a 30 s capture before and
after): the left eye's present (`0x109F4C0` inclusive) 0.73 ms to 0.51 ms, the
right eye's unchanged at 0.72; the log's `Present` for the left pass about
0.50 to 0.32 ms. About 0.2 ms a pair. Every ten-second line had N = M = K
(217, 512, 529), no stall, the picture and the desktop window as before (the
owner). The fewer guarded reads below are too small to see in a capture.

`present_once` stays **off** as shipped all the same: it changes the window's
swap chain's function table, which other software (overlays, capture tools)
also reaches for, and it has run on one PC in one session for 0.2 ms a pair.
No key in the shipped INI, nothing in VR Settings. To switch it on, write into
the installed `d2r_pcvr.ini`:

```ini
[game_patches]
present_once=1
```

It goes in between frames and comes out the same way when the key is set back
to 0; the log says `Frame game patches: present_once applied` (or `refused`
with the reason, or `off`), and every ten seconds while it is on
`present_once 10 s: N presents held back (a pair's first pass), M made; K of
the game's waits for the swap chain left out with them`. In play N, M and K
should be equal, one each a pair.

**Why.** At 120 Hz a pair is about 16.9 ms of work against a 16.67 ms slot
(game 2.1, left pass 7.0, right 6.2, XR end 1.2, XR begin 0.4 without its
wait), so the runtime gives 44 to 51 pairs a second instead of 60. Each eye
pass ends with the game presenting its picture to the desktop window. The
headset never sees that present: the eye's picture is copied to the headset's
swapchain before it, inside ReShade's present handling. Only one of the two
is of use to the window.

**What a present does here, and what each part is needed for.** The game's
present (`0x109F4C0`) is only `IDXGISwapChain::Present` on the swap chain
ReShade gave the game:

| step | who needs it each eye | with `present_once` |
| --- | --- | --- |
| ReShade's `present` event, its effects on the back buffer, its `reshade_present` and `finish_present` events | the mod: the fog, sky and HUD effects are the eye's picture, and the eye is copied to the headset at `reshade_present` (`Capture` in `steamvr/transport.cpp`) | unchanged, both passes |
| The copy itself: on the game's own render queue, executed at once, with its own fence | the headset | unchanged; it is on the queue before the second pass's first command, so the second pass drawing over the same buffer cannot overtake it |
| The swap chain's real `Present` below ReShade: the window's picture, the flip to the next back buffer, the driver's and the system's present work | the desktop window, once a pair | first pass: answered `S_OK` without presenting; second pass: made |
| The back buffer's number after it | the game asks the swap chain for it after every present (`0x10FAE65`) and takes its present target by it; ReShade asks for it at every present | not advanced by a held present: game, ReShade and the swap chain all name the same buffer, and the second pass draws into it |
| The game's wait on the swap chain's frame latency handle, up to a second, before each pass's present target (`0x10F9470`) | DXGI signals it once for each frame presented | the wait that follows a held present is left out, so waits and presents stay one to one |

The render queue's flush, the copy and compute queue flushes and the game's
own fence ring (three entries, counted by the game, not by the back buffer)
are before or after the present, not in it, and are untouched.

**How.** No byte of the game's present is changed. ReShade calls the swap
chain below it through that object's function table; `present_once` gives
that one object a copy of its table with `Present` replaced
(`vr/game_patches.cpp`). The replacement answers `S_OK` for the one Present
that the draw thread makes in a pair's first pass and calls the real one
every other time. One hook goes into the game, on the function that hands
out a pass's present target: after a held present it has the game read "no
frame latency handle" for that one call. Four stretches of the game's code
are proven first, as for the other patches: the present itself, the test
that the queue has no other presenter, the call followed by the question to
the swap chain for its current buffer, and the whole present-target
function. A game whose bytes differ gets no patch. Switched off, the swap
chain has its own table back and the hook passes every call through.

**When it does nothing.** By turns, menus, loading screens, the campfire, the
flat game, a draw inside a pass, and any Present that is not the draw
thread's in a first pass: all present as the game does. Frame generation
(OFXR Bridge) works on the headset's swapchains, below OpenXR, and does not
see the window's presents; the pair is drawn and copied as without it. That
is read from this mod's side only: the bridge's own code was not read, so
try it with frame generation on before trusting it there.

**What it changes on the desktop.** The window gets one picture a pair
instead of two. With the one-eye mirror on (the default) it is the left eye
as before, since the right pass copies it back before the present; with the
mirror off the window showed the eyes in turn and now shows the eye drawn
second only. Overlays that draw at the real Present (Steam's) are drawn once
a pair.

**Not known.**

- How much it saves. A pass's log line "Present" (0.5 to 0.6 ms) runs from
  ReShade's present event to the pass's end and holds the mod's copy and the
  rest of the game's frame as well. The capture puts 0.45 ms a pass of
  graphics calls under `0x109F4C0`, ReShade's effects included; what is
  surely the real present is small (DXGI 0.016 ms, the present's system call
  0.034 ms). The saving is somewhere between 0.05 and 0.45 ms a pair. Measure
  it: a capture with the key 0 and one with 1, table 5's `0x109F4C0` row and
  table 4's, left eye against right; and the log's "a pair, ms" line, left
  Present against right.
- Whether the swap chain below ReShade is DXGI's own object when an overlay
  or another add-on wraps it. Any object with a function table works the
  same way; a table whose first forty entries are not all code is refused.
- The frame latency handle's exact behaviour is DXGI's and is taken from its
  documentation: signalled once a presented frame. The ten-second line shows
  whether the game has one at all.

**Look for** in the headset: nothing should differ; a stutter once a second
or a frozen picture would mean the wait is not paired as read (switch the
key off; the pair's log line "longest" shows it). On the desktop window: a
steady picture of one eye, no black or stale frames, the Steam overlay still
opening. In the log: equal counts in the ten-second line, and `Frame hitch`
lines no more often than before.

### Fewer guarded reads on the draw thread

**Counted in the code, not measured.** Capture 11 has the draw thread 0.067 ms
a pass in `NtReadVirtualMemory`: the mod's guarded reads
(`steamvr/memory.h`), a system call each. Two places make them in every eye
pass; both now make fewer, with the same answers.

| reads | before | now |
| --- | --- | --- |
| Weak monster bars hidden (the default): each label anchor of an ordinary monster, each pass (`monsterbars::Hide`) | 7 | 3 |
| the same for a champion or unique / a unit that is no monster | 4 / 1 | 2 / 1 |
| The game's day and night for the sky, outdoors (`env::Now`), a pair | 12 | 3 |

The monster's fields come in one read per record (unit, monster data, row)
instead of one per field; nothing is kept between passes or frames, as
`docs/monster-bars.md` says. Since Monster names (2026-11-11) a unit is
classified once an eye pass for both of its anchor requests, with every
choice, and a monster takes one more read (its unit flags, the mercenary
test): 4 a monster a pass, 1 for a unit that is no monster. The game's light is read once in a draw of the
game's frame (both passes of a pair) instead of twice in each pass's effects.

Found and left as they are:

- The health panels' draw order reads two fields of each deferred panel a
  pass (`DrawPanelManager`); the visible byte changes per eye.
- The depth hook on the frame constants reads four things a call
  (`vr/dlss_depth.cpp`); the buffers are new each pass.
- While a sampler capture runs, the render-task hook reads one or two fields
  for every task the draw thread runs itself: part of a capture's own cost,
  not of play.
- `GetAsyncKeyState` and `GetCursorPos` in a pass (0.012 and 0.011 ms) are
  not this mod's: its own calls are on its timer thread or behind switches
  that are off in VR. The game or ReShade makes them; not traced further.
- XR begin (0.4 ms without the wait) is finding the head and eyes and the
  frame's input step, once a pair already. XR end's "submit" (about 1.0 ms)
  is `xrEndFrame` itself plus the mod's bookkeeping after it; the layers are
  built on the stack before it. Nothing clearly avoidable was found in the
  mod's part; the settings snapshot is copied under a lock some ten times a
  pair and `BeginEye` works out per eye what is fixed for the pair, both
  small.
- `[render] defer_gpu_wait` is 0 by default in `steamvr/vr_settings.h`: a
  pair then waits for the GPU in XR end ("GPU fence" in the pacing line).
  Check what the measured sessions had before reading XR end's time.

## Once per pair, November 10

**On for every install since the headset run below**, like the three patches
of the next section: no key in the shipped INI, nothing in VR Settings. They go
in at the first frame drawn in the world. To tell a fault from one of them,
`[game_patches]` with `selection_walk=0`, `shadows_once=0` or `cull_once=0`
written into the installed `d2r_pcvr.ini` by hand takes it out at the next
frame (the hooks of the two "once" switches stay in and pass every call
through).

**Measured, November 10** (SteamVR, headset at 120 Hz so the runtime asks for
60 pairs a second, Both eyes, a field fight; each switched on live with a 30 s
capture after it; the scene changed between captures):

| second eye pass, ms | before | after |
| --- | --- | --- |
| `selection_walk`: the walk (`0xFB1780`) | 0.055 | 0.001 |
| `shadows_once`: Shadow Directional Draw Call Collect | 0.94 | 0.01 |
| `shadows_once`: Directional Shadows | 0.97 | 0.05 |
| `shadows_once`: Negative Shadows | 0.20 | 0.06 |
| `cull_once`: the cull kick (`0xD9B4D0`) | 0.23 | 0.004 |

Every second pass kept the first's shadows and, after the first pair, left its
cull out: no pass fell back in about five minutes. On the clock the second eye
pass is about 0.9 ms shorter than the first (6.06 against 6.99 ms; 0.4 ms
apart before), so about half a millisecond a pair: the pass still waits for
its Depth and Forward tasks. One 278 ms pair was logged as the four shadow
hooks went in during a fight; at the first frame in the world that falls in
the load. The owner saw the picture as before. Not tried: interiors, other
acts, a camera without a look-at point, switching them off again in play.

The mod draws one game frame twice, an eye a time. A capture taken with the
three patches of the next section in (capture 7 there) shows work in each
pass that does not depend on the eye. `shadows_once` and `cull_once`
do that work in the first pass and keep it for the second; `selection_walk`
removes work that does nothing in either. The two "once" switches act only
in the second pass of a pair drawn from one game frame. By turns, menus,
loading screens, the flat game, a pass drawn inside another and a pair whose
first pass was not seen all run as the game does: `HookDrawGameScreen` tells
`vr/game_patches.cpp` which draw begins (`EyePass`: first, second, alone) and
the hooks pass every call through when it is not a pair's second.

### selection_walk: the debug selection tool's walk

At the end of the renderer's shadow update (`0xFB1780`, every eye pass) the
game builds a view of every drawable entity that is not culled and walks it
(`0xFA8EE0`). Per entity the walk looks the entity up and asks whether it is
in the selection tool's hash set (`0xFB0280`), which answers no at once
because the set is empty: only the tool's own marquee, part of the game's
debug interface, fills it. The patch writes a five-byte no-operation over the
call at RVA `0xFB1843`.

Verified in the code: nothing the walk returns is read (the registers it may
change are loaded anew before their next use, and the byte tested after the
call is read through a register the walk keeps); the walk writes nothing for
an entity that is not in the set; the only other references to the tool's
object are its constructor and the code that fills the set. Inferred: that
the set is always empty in play (no caller of the code that fills it was
found). 42 bytes are compared first,
and the function is searched for a jump into the middle of the call.

Expected: 0.08-0.12 ms a pass (the walk was 0.08 ms of self time in capture 7
plus its share of the entity lookup). It acts in every draw, By turns too.

Log: `Frame game patches: selection_walk applied: the debug selection tool no
longer walks every drawn entity ...`, or `refused: ...`, or `taken out: ...`.

### shadows_once: the sun's shadow map from the first eye

Each pass the game fits the sun's shadow view and the "negative light's" view
to the camera (`ShadowRenderPasses::Update`, `0xF4DA80`), culls the shadow
casters with jobs (`0xD9BC00`), collects their draw calls in one render task
(`0xF49760`) and draws them into the two slices of one shadow map in two more
(`DirectLightShadows::Render`, `0xF4BBB0`, called by the "Directional Shadows"
and "Negative Shadows" tasks). In capture 7 that was 0.9 + 0.8 + 0.2 ms of task
time a pass and one render of the map on the GPU.

In a pair's second pass, with the switch on:

- `Update` is not run; only its last step is, the spot lights' update
  (`0xF50420`), with the arguments the game gives it. The two views keep the
  first pass's matrices, so the second eye is shaded with the same shadow
  matrices as the first and with the map those matrices were drawn for.
- The casters' cull is not kicked. The job list stays empty and the game's
  own test of the list (`0xE252DA`) leaves the wait out.
- The collect looks up its two draw-call buckets and empties them, as the
  game does first, and gathers nothing.
- `Render` returns at once for the two views: the slices are not cleared and
  not drawn, so they keep what the first pass drew. The two tasks still move
  the map between its written and read states themselves; no state change is
  left out.

Verified in the code: the fit does not ask the eye. With the camera's look-at
point set (it is, in the world) its centre is that point and its extent comes
from rays through the screen's corners, which the mod already answers from
the game's own camera (`cleanroom/camera/d2rcam.cpp`, "the shadow fit keeps
the game's own camera"); it reads the visible set's bounds only without a
look-at point. So the map the second eye would have fitted is the first's
map, to within what the game's camera moved between the passes (nothing: the
second pass gets no frame time), and there is no strip at the second eye's
edge that the first's map does not cover. A pair whose camera has no look-at
point in either pass is fitted and drawn per eye as before. The shadow
constants of a pass are built from the views and that pass's camera
(`0xF4DEB0`), so they follow the eye. The map is one texture made once with
the renderer, with two slices; the only code that begins a pass on a slice
is `Render` and the particles' shadow pass (`0xF4D050`). `Render`'s debug event, profiler
scope and pass begin and end inside it.

Inferred, to look for in the headset:

- Shadows that differ between the eyes or swim when the head turns: the
  second eye would be using matrices that do not match the map.
- Missing or flickering shadows in the right eye only (the map lost between
  the passes), in particular the hero's own, a torch's and those under
  monsters; the dark patches of the negative light (under units).
- Particle shadows (`NegativeLightVFX`) are still drawn in both passes, into
  a slice that now keeps the first pass's: where a particle moved between the
  passes its shadow is the two together.
- The mod's head and helm handling counts shadow gathers per pass
  (`Frame head skip:`); its tally for the right eye drops to nothing. The
  hero's shadow should still have its head.

Sixteen stretches of the game's code are compared before the four hooks go
in. A hook that is refused leaves the others passing every call through.

Expected: about 1.8 ms of thread time and one shadow-map render a pair. On
the clock less, because the tasks are not on the chain the drain waits for:
0.2-0.4 ms a pair, most of it the cull that is not kicked.

Log: `Frame game patches: shadows_once applied: ...`, then every ten seconds
while on `shadows_once 10 s: N second passes kept the first's shadows (left
out: N caster culls, N collects, 2N shadow draws), M fitted and drew their
own`. N near the pairs drawn and M near 0 is the patch at work.

### cull_once: one cull for both eyes

Each pass the game culls every entity's box against the camera with jobs
(`0xD9B4D0` kicks them, `0xD9C9B0` waits for them in the shadow update and
writes the result as a "culled" tag on each entity, where it stays until the
next cull). The kick's third argument, 0x40 bytes, is the camera's view times
its projection, row-major with row vectors (`0xF74CE0`). A job does one thing
with it: per entity, the eight corners of the box times the matrix, dropped
when w < 0 at all eight, kept when each of x, y, z against -w and w has a
corner on its inner side (`0xF74420`). Nothing else of the camera is asked.

With the switch on, the first pass of a pair culls with a matrix whose
pyramid holds both eyes' pyramids (`steamvr/cull_volume.h`): its axis between
the eyes', each side as wide as the widest of either plus 1.7 degrees, its
apex behind both, no near plane. The second eye's matrix is not known in the
first pass; it is worked out from the first eye's matrix and the two eyes'
relation in the pair before, which does not change as the head moves. In the
second pass the kick sees the real matrix. If that eye's pyramid (its apex and
four edges) is inside the volume the first pass used, the kick is left out:
the job list stays empty, the game's own test of the list (`0xE38ADC`) leaves
the wait out, and the second eye draws the set the first culled. If it is not
inside (the eyes' distance or field of view changed, or there was no pair
before), the second pass culls as the game does.

So a box either eye would have kept for a point it can see is kept; that is
checked for many random heads in `cull-volume-test`. What is new: the first
eye collects a few more draws (what only the other eye sees, and what is
nearer than the near plane), all clipped by the GPU as anything off-screen
is. An entity made between the two passes has no tag and is drawn. Twelve
stretches of the game's code are compared before the hook goes in.

Inferred, to look for in the headset: objects that pop at the outer edge of
the right eye's picture while the head turns; anything of the mod's that
drew per eye by the culled tag (none was found). A camera without a look-at
point is culled per eye, because the shadow fit then reads the visible set's
bounds, which a pass that does not cull does not have.

Expected: 0.3-0.4 ms a pair on the draw thread (the kick's 0.17 ms and the
wait's 0.07 ms of self time in capture 7, plus what they call).

Log: `Frame game patches: cull_once applied: ...`, then every ten seconds
while on `cull_once 10 s: N second passes not culled (inside the first's
volume), M culled their own (A outside the volume, B with no volume from the
first pass)`. A stays 0 unless the eyes' relation changes from pair to pair.

### shadow_view: by turns, only the shadows the picture can show

By turns each frame draws one eye, so `shadows_once` has no second pass to save
and every frame fits, culls and draws a shadow map of its own. The game keeps
every caster inside that map, all round the hero, although an eye sees about a
quarter to a half of the ground the map covers.

A caster and the place its shadow falls on have the same x and y in the sun's
view; they differ only along the light. So `steamvr/shadow_view.h` takes the
part of the map's box that is inside the eye's pyramid, finds the rectangle
round it in the sun's x and y, adds a margin (2% of the map's width a side) and
everything within 16 units of the eye, and gives the casters' cull the sun's
matrix with its sides moved in to that rectangle. The rectangle never reaches
past the map's own sides. The map, its fit, its resolution and the shading are
not changed. The negative light's casters come from the same cull, so what that
view needs is worked out in its own space and added.

It is done in the hooks of `cull_once` (this pass's own matrix) and
`shadows_once` (the fitted views, and the casters' cull), and needs both in the
game's code. The game's matrix is used as it is in a pair (its map serves both
eyes), when the sun's view is not a parallel one, when the matrix is not the one
fitted in the same pass, and when the rectangle is more than 90% of the map.

With lens culling the receiver pyramid uses the widened lens rectangle.
The caster itself can still lie outside that rectangle. Keep the 16-unit
neighbourhood and both lights. Area alone does not predict time saved.

It is one of the four parts of `[render] culling_optimization=1` (Off by default). Look for `shadow_view applied`.

### Measuring them

`[debug] draw_sampler_watch` lists game functions, by the RVA of their start,
whose inclusive time on the draw thread is printed whatever their rank
(table 4b of the report file, left and right eye apart). For these three:

```ini
[debug]
draw_sampler_watch=0xFB1780 0xF4DA80 0xD9BC00 0xD9B4D0 0xD9C9B0 0xE38840 0xE37D20 0xF4CC50 0xF4BBB0
```

Take a capture with the three keys 0, one with each key set to 1 in turn,
and compare the right eye's column. With `shadows_once`, table 7 should
show `Shadow Directional Draw Call Collect` and `Directional Shadows` near
0 ms in the right eye and unchanged in the left; with `cull_once`,
`0xD9C9B0` should leave the right eye's column.

## effect_listener_guard: a crash guard, November 12

**Not a performance change**, but it goes in and out like the patches below
and has their key: `[game_patches] effect_listener_guard=0` written by hand
takes it out. On for every install.

Two crash reports from one player in the Frozen Tundra (2026-11-08 and 11-11,
D2R 3.4.95041) stop at the same place: an access violation writing address
`0x20` at `D2R.exe+0xA4696A`, with the same return addresses. When a PopcornFX
effect ends, the game tells each listener on the effect's list. The game's
own effect handles listen with `0xF6A030`, which reads the effect the handle
holds (handle + `0x10`) with no check and takes that effect's list lock (+
`0x20`). A handle that holds no effect but is still on an ending effect's
list makes it write to `0x20`. The game's other listener beside it
(`0xF6A020`) checks the same pointer first. Nothing in the mod makes, owns or
listens to these effects; the game ceiling's unit has no particles.

The guard is a hook on `0xF6A030` that does what `0xF6A020` does: a handle
that holds no effect is not called. Every other call is the game's own. Left
undone for a skipped call: the handle's entry stays on the ending effect's
list (the game has already marked it as told for that round), and nothing is
let go, because the handle holds nothing. Four stretches of the game's code
are proven first (`vr/game_patch_signatures.h`). The function's page may not
be decrypted until an effect has ended once, so it is looked for up to 2000
times, every 16th frame.

The log: `effect_listener_guard applied: ...` once, and a line every ten
seconds only when something happened: `effect_listener_guard 10 s: N
effect-ended calls skipped for a handle that holds no effect ...; M calls for a
handle that holds another effect ...`. N above 0 is a crash the game would
have had. Not yet seen in a session or tested in the game.

## Render task patches, November 10

**On for every install since the headset run below.** There is no setting for
them in VR Settings and no key in the shipped `d2r_pcvr.ini`. To tell a fault
from a patch, `[game_patches]` with `transparent_filter=0`,
`profiler_accounting=0` or `draw_debug_names=0` written into the file by hand
takes that one out between two frames.

**Measured, November 10** (SteamVR, game 3.4, Both eyes, an Act 2 field fight;
each patch switched on live, a 30 s capture after each; the scene changed
between captures, so the totals are approximate):

| an eye pass, ms | none | + transparent_filter | + profiler_accounting | + draw_debug_names |
| --- | --- | --- | --- | --- |
| pass | 9.27 | 7.96 | 6.72 | 6.34 |
| the drain | 5.35 | 4.14 | 3.22 | 2.53 |
| Depth / Forward Pass run | 2.6 | 2.7 | 1.8 | 1.2 |
| Late Post Processing run | 3.4 | 0.48 | 0.40 | 0.41 |

No crash as each went in; about six minutes of play with all three, the
picture as before (the owner). Not tried: interiors, other acts, By turns,
Virtual Desktop.

**What the third capture showed** (18:44, 30 s in the world, both eyes; the
first with table 8, the threads inside the render tasks): 2,231 eye passes of
9.41 ms, of which the drain is 5.56 ms (59%). The chain the drain waits for,
in ms from its start (left eye): `Collect Draw Calls` 1.19 (+0.12 to +1.31),
then `Depth Pass` 2.71 and `Forward Pass` 2.68 side by side (+1.35 to +4.06),
and `Late Post Processing` 3.49 (+2.06 to +5.55; right eye 3.71), which starts
when `Clutter + Height + Fluid + Friends` ends, not after the Depth or Forward
Pass, and whose end is the drain's end.

### transparent_filter: flags first in the transparent pass's Ghost filter

- **Found.** 88% of Late Post Processing (3.17 ms a run) is self time in one
  game function, `0xFDC510`, with no wait, no lock and almost no GPU driver
  time. It is the "Ghost" mode of the transparent render pass. For each
  transparency layer (three at most settings) it walks every 0x100-byte draw
  record of three buckets of draw calls and keeps the few that carry one of
  the flags `0x21800000`. But before it looks at a record's flags it loads the
  record's pointer to its per-model constants and reads one number through
  it, and those constants live in the buffer they are uploaded to the GPU
  from: mapped upload memory, which is slow to read back. Almost no record
  has the flags (the draw submit function is not among the task's top
  functions), so the time goes on reading a number for records that are then
  skipped. The read costing that much is an inference from the timing and from
  what the memory is; the sampler has no per-instruction table.
- **The patch.** The first instruction of the loop (`0xFDC740`, the 7-byte
  load of that pointer) becomes a jump to 25 bytes of new code in a page
  allocated near the game: test the record's flags; none set, go where the
  game's own test sends such a record (`0xFDCAAD`); otherwise do the load and
  go back to the next instruction, so a record with a flag runs exactly the
  game's code, its own flag test included. For a record without the flags the
  skipped instructions wrote only `rax`, `xmm0`, the low byte of `r15` and the
  flags register; at `0xFDCAAD` `r15` is reloaded from the stack and the others
  are written again before anything reads them. The number is not summed,
  compared across records or stored: for a record that has the flags it is
  handed to the game's per-layer test and chooses which of two sort keys the
  record gets, and that is all. Same records kept, same order, same picture.
- **Proven before writing** (`vr/game_patch_signatures.h`): 123 bytes in
  three stretches: the loop's set-up (the record pointer in `rsi`, the end, the
  fall into the loop), the loop's first twelve instructions up to its own
  flag test and jump, and the loop's end with its only way back to the first
  instruction. Then the whole function's bytes in the running game are
  searched for any jump that could land inside the replaced instruction. A
  difference anywhere: no patch, one log line.
- **Expected.** Late Post Processing 3.6 ms to about 0.45 ms (what is left of
  it in the capture besides that function). It then ends near +2.5 ms and the
  drain ends with the Depth and Forward Pass at about +4.06: about 1.5 ms off
  a 9.4 ms eye pass.

### profiler_accounting: no lock on every draw

- **Found.** In the Depth Pass and the Forward Pass (2.65 and 2.62 ms a run,
  one job each on a worker) 0.72 ms is inside one game function, `0xF13FC0`,
  and the system's lock calls under it: exclusive SRW lock acquire and release
  and the wait they park in. It is the game's built-in GPU profiler counting
  the draw: once per draw the command list's accounting (`0xF117E0`, its only
  caller) hands it the list's current profiler scope and the draw's
  primitives, and it takes the profiler's one lock, adds 1 and the primitives
  to two counters of that scope's record, and unlocks. Every thread recording
  draws takes that same lock for every draw, so the passes that run side by
  side wait for each other; Directional Shadows has 0.66 ms of it too.
- **Who reads the counts.** The profiler folds them into its result table at
  the next frame begin; the only lookups into that table found are in the
  game's developer windows (graphics / drawcall / world art profiling, a stats
  window) and a stats dump. The game has a dynamic resolution setting; nothing
  was found that feeds it from these counts, and the profiler's GPU times are
  not touched by this patch. That search was static and is not a proof.
- **The patch.** One byte: in `0xF117E0` the 2-byte "list not counted by the
  profiler -> skip" jump at `0xF11849` becomes an unconditional jump of the
  same distance, to the function's own end. The function called returns
  nothing, takes and releases its lock inside itself and writes nothing but
  the two counters; the caller's own counters (per list and a global table)
  are before the jump and stay. Scope begin and end, with their GPU
  timestamps, are other functions and are not touched.
- **Proven before writing:** 36 bytes from the test to the caller's last
  byte (the jump, both calls with their distances, the function's end the
  jump goes to) and the first 33 bytes of `0xF13FC0`.
- **Expected.** About 0.7 ms off each Depth Pass and Forward Pass run and off
  Directional Shadows. Those are not the end of the drain today: **alone it
  does not shorten the pass**. After `transparent_filter` they are, and the
  drain should end about 0.7 ms earlier.

### draw_debug_names: no formatted name per draw

- **Found.** In the Depth Pass 0.52 ms a run (19.7%) is under the game's
  debug event begin (`0xF113C0`), nearly all of it in string formatting. The
  draw submit function (`0x103DCD0`) asks for the game's debug event level and,
  when it is above 1, formats `Model: %s Mesh: %s Shader: %s` and puts a begin
  event with that name on the command list before the draw and an end event
  after it: names for a graphics debugger, for every draw. The level is one
  int in the game's data (RVA `0x2808A8C`) with one reader and one writer in
  the game's code; the writer is reached once, from start-up, with a launch
  option's value. In the captured session it is 2 or more; why is not known.
- **The patch.** No code is changed. If the level is above 1 (and at most
  16) it is set to 1. The draw's begin and end both test "above 1", so
  neither is issued; a pass's own begin and end test "above 0" and are issued
  as before, so every begin still has its end. The mod does not use the
  game's debug events (no code of it reads or matches them), and ReShade's
  add-on interface has no event for them. A level of 0 or 1 is left alone
  and said so.
- **Proven before writing:** the reader and the writer (7 bytes each; their
  distances give the int's place), the draw submit's two tests (14 and 27
  bytes) and the event begin's and end's own tests (9 bytes each).
- **Expected.** About 0.5 ms off each Depth Pass run and a like share of the
  other tasks that draw models (Forward Pass, shadows). As with
  `profiler_accounting`, **alone it does not shorten the pass**; after
  `transparent_filter` it does. All three: the drain about 5.56 ms to about
  2.9 ms of a 9.4 ms eye pass.

### How a patch goes in

- Only between frames: on the draw thread at the top of the mod's hook on the
  game's draw (`HookDrawGameScreen`), before the frame's first eye pass. The
  render graph's drain returned in the frame before only when every render
  task had ended, so no thread is in the code that is changed. Menus and
  loading screens do not run that hook: a patch goes in with the first frame
  drawn in the world, and a key changed in the INI takes effect at the next
  frame (1 puts it in, 0 puts the game's bytes back).
- The game's version is never asked. A place whose bytes differ is looked at
  again every 16th frame (code that has not run may not be there yet) and
  given up after 40 looks with `refused: bytes differ at RVA ...`.
- A code write is the loader's checked patch, which compares the bytes once
  more as it writes: the filter's jump is one aligned 8 bytes, the accounting
  jump 2 bytes of which one changes. The debug event level is a plain write
  of one int in the game's data.
- The log (`d2r-vr-frame.log`): `Frame game patches: [game_patches]
  transparent_filter=1 ...` when the settings are first read; per key
  `... applied: ...`, `... refused: ...` or `... off`; and `first frame: ...`
  with each key's state at the first frame drawn. Not in the Status tab's
  game-code table.
- `game-patch-plan-test` checks the fingerprint comparison, the jump search,
  the new code's bytes for given addresses, and that nothing is planned when
  the new code would be out of a relative jump's reach.

### Verifying with a capture

Stand in the same scene with the same settings, take a `[debug] draw_sampler`
capture with every key 0, set one key to 1, look for its `applied` line, take
another capture (another number), and compare:

- `transparent_filter`: table 7, `Late Post Processing` mean run 3.5-3.7 ms to
  about 0.45, and the drain's time a pass down by about 1.5 ms with the Depth
  or Forward Pass now the last long task; table 8, `Late Post Processing`:
  `D2RLoader.exe+0xFDC510` no longer near 88% of it. Samples in the new code
  itself show as code in no module.
- `profiler_accounting`: table 8, `Depth Pass` and `Forward Pass`:
  `D2RLoader.exe+0xF13FC0` gone from the inclusive table (d), ntdll's share
  (a) down from 28.6% to a few percent, no `NtWaitForAlertByThreadId` row by
  that function (b); table 7: both tasks' mean run about 0.7 ms shorter.
- `draw_debug_names`: table 8, `Depth Pass`: `D2RLoader.exe+0xF113C0` (0.52 ms
  inclusive, table d) and the formatting functions under it gone from the
  top functions (c); table 7: the run about 0.5 ms shorter.

**Risks, plainly.**

- The analysis was made on a dump of the game's code from 3.3.93787; the
  running game (3.4.95041) is only known to have the same function starts.
  The byte comparison at run time is what stands between a different build
  and a wrong write, and it covers the places named above, not every byte of
  the functions around them.
- "No thread is in the changed code between frames" rests on reading the
  drain's loop, not on an observation in the game. The loader's write is not
  promised to be atomic; a thread inside the filter's loop during the write
  could run a half-written jump. The accounting change is one byte and the
  level one int: those cannot be seen half-written.
- `transparent_filter`: the new code has no unwind row, so a crash report or a
  sampler walk from inside it stops there (it makes no call, so nothing else
  is ever above it on a stack). That the slow part is the read-back, and so
  the size of the saving, is inferred.
- `profiler_accounting`: the search for readers of the counts was static.
  Something not found that used a scope's draw or primitive count would see
  zeros.
- `draw_debug_names`: a graphics debugger attached to the game would no
  longer see per-draw names. If the game wrote the level again later (not
  found in its code) the names would come back until the key is toggled.
- Taking a patch out again (key back to 0 while playing) is built the same
  way but has not been exercised in the game.

## Draw-thread sampler, November 10

The game is limited by the one thread that draws the eyes: each eye pass keeps
it busy 6.5-11 ms, and it records only about 2,000 of a pass's 11,000 draws
itself. The sampler shows what that thread does with the rest of the time. It
is a diagnostic: off unless asked for, and not for normal play.

**Taking a capture.** In the world, in the headset, with the scene to be
measured in view, change `[debug] draw_sampler` in the installed `d2r_pcvr.ini`
to a new number other than 0 (the file is re-read when saved):

```ini
[debug]
draw_sampler=1
draw_sampler_seconds=30
draw_sampler_tasks=Late Post Processing, Forward Pass, Depth Pass, Collect Draw Calls, Directional Shadows, Shadow Directional Draw Call Collect
```

The capture starts with the first eye pass drawn and ends by itself after
`draw_sampler_seconds` (30; 1-300). `draw_sampler=0` ends a running capture
early; it still reports. Another capture needs another number (2, 3, ...). Put
it back to 0 afterwards: a number left there starts a capture at the next
launch, in the first 30 s in the world (it waits up to 10 minutes for the
first eye pass). Keep the same scene, view and graphics settings between
captures that are to be compared, and stand still for the first one.
`draw_sampler_tasks` names the render tasks whose threads are sampled too
(table 8): parts of the task names of table 7, any case, separated by commas.
The line above is the default, the chain the drain waits for; `all` is every
task, `none` or nothing the draw thread only. `draw_sampler_watch` (none) is
a list of game functions, by the RVA of their start in hex, whose inclusive
time is printed whatever their rank: table 4 shows only the top 15, table 4b
the listed ones in the list's order, a function on no sampled stack with 0.

**Where the report is.** `Frame draw sampler:` lines in `d2r-vr-frame.log`
(a start line, then about ten lines when it ends), and every table in
`d2r-vr-draw-sampler.txt` in the same `logs` folder, written anew by each
capture. The last log line names the file. The file ends with every loaded
module's base, size and PE link timestamp, which together name one build of a
binary: the game's `D2R.exe` row is what to check a disassembly against.

**How it works.** A thread of its own ticks about every millisecond, each tick
up to 25% early or late at random so the samples do not keep step with the
frame. The mod marks the stretch of `HookDrawGameScreen` and `DrawTurn` in
which the game draws one eye; outside it nothing is sampled. In it, the
sampler stops the draw thread, reads its registers and copies its stack from
the stack pointer up to the mod's own call of the eye pass (at most 256 KB),
lets it run again, and only then works out the callers from the copy: up to
32 frames are kept, and the walk goes on to the pass's call to know that it
got there. Menus, loading and the flat desktop draw no eye pass: a capture
started there waits. The same capture times the game's render tasks (table 7,
below) and samples the threads that run the watched ones (table 8, "Inside
the render tasks" below).

**Reading it.** Each sample is where the draw thread was at one instant of an
eye pass. A row's percentage is its samples over all samples; its
milliseconds are that share of the measured mean pass time, so the rows of a
table add up to the pass. With 30,000 samples one sample stands for about
0.3 us of a pass; a row of a few samples is noise. Addresses are
`module+0xRVA` of the **start of the function** the sample was in, from the
module's unwind table, so all samples inside one function count together and
the RVA can be looked up in a disassembler. `~` after an RVA marks code with no
unwind row (a leaf function at or after that address). A name after an address
is the module's export at exactly that address.

1. **Where the thread was**, by whose code the sampled instruction is in: the
   game, this mod, ReShade, the GPU driver's user-mode DLLs (NVIDIA, AMD,
   Intel, anything in the driver store), DLSS, D3D12, DXGI, ntdll,
   kernel32/KERNELBASE, win32u/user32/gdi32, the OpenXR runtime and layers,
   other modules, and code in no module (hook trampolines). Table 1b is the
   same by module.
2. **Waiting or running.** A sample stopped in one of the system's wait calls
   (`NtWaitForSingleObject`, `NtWaitForMultipleObjects`,
   `NtWaitForAlertByThreadId`, where SRW locks, critical sections and
   condition variables park; keyed events; `NtDelayExecution`; the win32u
   message and GPU waits; `NtYieldExecution`) is waiting. Table 2b lists the
   calls and 2c who waits: the first caller outside the system's own DLLs and,
   after `<`, the nearest game function behind it. Table 2d lists the other
   samples in ntdll and win32u: locks spinning, and system calls that are not
   waits (a D3DKMT call into the kernel driver counts as running).
3. **Top 25 functions** by the sampled instruction: self time.
4. **Top 15 game functions on the stack**: a sample counts once for every
   `D2R.exe` function it is inside, so these rows overlap and do not add up.
   This is which game subsystem owns the time, also when the instruction
   itself is in the driver or in ntdll.
5. **Graphics calls**: the samples in the driver, D3D12, DXGI, DLSS or
   ReShade, by the nearest `D2R.exe` function on the stack: the game code
   making the expensive calls.
6. **The two eyes** as two totals; the tables also carry a left and a right
   column. In a pair the right pass is drawn with the frame time held.
7. **Render tasks**: what the draw thread's drain waits for. See "Render
   tasks" below.
8. **Inside the render tasks**: for each watched task, where the threads that
   ran it were. See "Inside the render tasks" below.

**Check the walk first.** The head of the file and one log line say what
share of the samples' walks up the stack **reached the eye pass's own call**
in this mod (`HookDrawGameScreen` or `DrawTurn`). Every sample is taken inside
that call, so a sound capture is near 100%. Much less means the callers are
wrong or missing: then only self time (tables 1 to 3) stands, and tables 2c, 4
and 5 do not. Beside it: how many walks were cut short and why (the 32-frame
limit; a "return address" that is not in executable memory; one that no call
instruction ends at; the walk left the stack copy; unreadable memory), how
many frames were unwound with a module's own unwind table because the system
had none, and how many caller addresses were no code. An address outside a
module's executable sections is never shown as a function: as a caller it is
left out of every table and counted; as the sampled instruction it is a row
"(not code by the module's sections: the page)".

**Its cost.** Each sample stops a thread for about 20 millionths of a
second. `draw-sampler-test` on the owner's PC measured 19-21 us a sample, the
longest 30-73 us, 2.0% of the sampled thread's time at 1,000 samples a second.
That thread had a shallow stack; the game's is deeper and more of it is
copied, so expect somewhat more. The report states the capture's own figures:
the mean and longest stop, and their share of the passes' time. The stops are
inside the measured pass time, so a profiled pass is that much longer than an
unprofiled one; do not compare frame rates across a capture. A thread inside
a watched task is stopped as often and as briefly, so that task runs about 2%
longer too, and the sampler's own thread works that much more. When no capture
runs the cost is two reads of a flag per eye pass and one per render task.

**Why it cannot hang the game.** The stopped thread may hold any lock: the
heap's, the loader's, the log's, the one on the system's unwind tables. While
it is stopped the sampler makes three system calls on the thread's handle
(`SuspendThread`, `GetThreadContext`, `ResumeThread`) and reads plain memory
into buffers allocated before the capture: the flags the thread published
itself, the stack bounds in its TEB, the stack. It does not allocate, log,
call the loader, or unwind (`RtlLookupFunctionEntry` takes the unwind-table
lock, and dispatching an exception would too, so the stack is read only
within the TEB's bounds, without a guarded read). Unwinding runs after the
thread is running again, on the copy: the registers that point into the stack
are moved to point into the copy and `RtlVirtualUnwind` walks that. The
threads inside watched tasks are stopped by the same rule, one at a time, and
the sampler never holds a lock of its own nor stops its own thread.

**Limits.** Callers beyond 32 frames or 256 KB of stack are cut (the report
counts them); a sample cut before any `D2R.exe` frame shows as "no game
function within the frames kept". A sample taken inside a hook's trampoline,
or code without unwind rows between the sample and its caller, ends the walk
there: counted as cut short, no longer continued wrongly. The sampling of the
threads inside watched tasks has not run in the game yet: its figures are from
the test's own threads. The tables are `steamvr/draw_sampler.h` and
`steamvr/draw_tasks.h`, the table of which thread is in which task
`steamvr/task_slots.h`, the sampling `steamvr/draw_sampler_capture.cpp`, the
hooks `vr/render_task_hooks.cpp`, the test `draw-sampler-test` (made-up
samples and task records, the slot table, the watch list, then live captures
of a busy, a waiting and a lock-taking thread, with and without the system's
unwind table, and of two threads inside watched tasks).

### First capture, November 10, 17:16

30 s in the world, both eyes: 20,913 samples in 2,202 eye passes of 9.48 ms
(left 9.59, right 9.36). The sampler stopped the thread 21.5 us a sample
(longest 296 us), 2.2% of the passes' time; nothing froze.

- **Whose code** (self time, a pass): the game 70.2% (6.65 ms), the GPU driver
  10.4% (0.98), ntdll 10.0% (0.94), win32u 3.6% (0.34, mostly the D3DKMT
  submit calls), D3D12 2.0%, ReShade 1.3% (0.12), this mod 1.2% (0.11).
- **Waiting** only 1.8% (0.17 ms): by the system's account the thread runs.
- **One cluster is 28% of the pass**: four game functions at `+0x9E9D40`
  (11.2%), `+0x9E9EC0` (7.5%), `+0x9E8E70` (5.5%) and `+0x9E9770` (4.0%), 2.67
  ms a pass. Read in the game's code they are the job system's "help while
  waiting" path: get the job system, make one attempt to take a job
  (`0x9E9EC0`), which looks through the queue's priority lists under its spin
  lock (`0x9E9D40`) and, when it finds one it may take, runs and frees it
  (`0x9E9770`). The loop around them that matters here is the render graph's
  drain (`0xF1BD50`, 4.2% self, 0.40 ms): after the pass's render tasks are
  started it loops, without sleeping, until all of them are done.
- So about **3 ms of a 9.5 ms pass the draw thread is not computing: it spins
  while worker threads finish the pass's render tasks**. Each pass registers
  23 of them (`Renderer::PrepareGraph`, `0xE25970`): Initial Setup, UI Pass,
  Collect Draw Calls, the light buffer, the shadow collects and passes,
  terrain, Popcorn (particles), Depth Pass, Forward Pass, the post processing
  and transparent passes and others. A task that is ready runs as one job.
  What lengthens the slowest chain of tasks lengthens the pass, the mod's own
  work inside a task included (the per-draw callbacks, the gather hook, the
  skeleton hook).
- `+0xF13FC0`, where the thread does wait (0.135 ms a pass): the game's GPU
  profiler counts every draw call under one lock, taken by every thread that
  records draws.
- The two eyes cost the same: nothing is cheaper in the right pass today.

**What was wrong with its caller tables.** Table 4 could not be right: a
function whose only callee had 11.2% self time showed 4.1% inclusive, no game
function was on nearly every stack, and its top row, 28%, was
`D2RLoader.exe+0x1CAF505~` - no function, but the label for anything past the
last row of the unwind table. The cause: to walk up a stack the unwinder needs
each function's unwind row, and asks the system for it
(`RtlLookupFunctionEntry`). The system keeps the table a module had when it
was loaded. The game's executable is loaded packed: on disk its exception
directory is a 3-row table for the unpacking stub, and its real table of
150,572 rows appears in memory later, with the header changed to point at it.
The system never looks again (checked on this Windows: after a module's header
is edited in memory the lookup still answers from the table captured at
load). So for every address in the game the system answered "no row". The
sampler took that for a leaf function and read the top of the stack as the
return address, then the next slot, and so on: the "callers" were whatever
the stack held, among them pointers into the game's data (the job system's
object, vtables), all labelled `+0x1CAF505~`. Frames in system DLLs, the
driver and this mod unwound correctly, which is why the wait tables looked
sound. From that capture: **self time, the system-call tables and "who waits"
stand; tables 4 and 5 and every `<` caller through game code do not** (the
9.1% "inclusive" of the game's allocator free is one such ghost).

**The walk now.** For an address the system has no row for, the sampler looks
in that module's own unwind table as it is in memory (the one it already read
function starts from) and hands that row and the module's base to
`RtlVirtualUnwind`, which follows chained rows itself. Only an address with no
row in either table is a leaf. Every unwound return address must lie in
executable memory (the module's executable sections, or memory executable
now) and directly after a call instruction; if not, the walk stops and the
sample counts as cut short. The walk ends at the pass's own call. Nothing
changed in what happens while the thread is stopped, except one more plain
read (the mark of the pass's call) so that less stack is copied.
`draw-sampler-test` proves it on a live thread: with the system's lookup
withheld for the executable, as in the game, all walks reach the pass's call
through the module's own table (and through ntdll's and KERNELBASE's when
withheld for every module); with the table withheld too, as the first sampler
walked, none do and the report says so.

### Render tasks

While a capture runs the mod also times every render task, the drain and the
pass. Two hooks go in when the first capture of a session is asked for, never
before: on the game's task runner (`0xF18BC0`, which runs one task as one job;
its only caller is the job's functor) and on the drain (`0xF1BD50`). Each is
put in only where the game's bytes are the known ones: the runner's first 39
bytes, which are also the proof of what the hook reads (the task's index and
the graph, a task slot of 0x2A0 bytes), two places in the task registration
for the name pointer at slot + 0x238, and the drain's first 23 bytes. On any
difference - another game build, code not yet run - that hook is left out,
the frame log says which (`Frame draw sampler: ...`), and the report says
what is missing: without the runner no task times, without the name proof
tasks are numbered instead of named, without the drain offsets count from the
pass's start. The fingerprints are `vr/render_task_signatures.h`; they are
not in the game-code table of the Status tab, so a build that lacks them
shows nothing there.

With no capture running a hooked call costs one flag test. In a capture,
inside an eye pass, it reads the task's index and name pointer (two guarded
reads, before the clock starts), reads the clock before and after the game's
function, and writes one record into a buffer made before the capture: no
lock, no allocation, no log, on whichever of the game's threads runs the job.
The arguments are passed on untouched and the result is returned as it was.

**Reading table 7** (per eye) and the `render tasks` log lines:

- The head: passes counted, **the drain's time a pass** and its share of the
  pass, when the last task ends, and how the drain divides into the draw
  thread running tasks itself and having none (spinning, or helping with
  jobs that are not render tasks).
- A row per task name: **runs a pass**; its **mean and longest run**; the
  share of runs **on the draw thread** (the rest on workers); runs begun
  **inside** another task's run on the same thread (that task was waiting and
  helped, so its own time includes them); mean **start and end**, in ms from
  the drain's start (a task started before the drain has a negative start);
  **last**: in what share of passes it was the last task to end; and **idle
  by then**: in those passes, how long the draw thread had been without a task
  of its own when that task ended.
- The task that ends last is the end of the critical chain; the drain cannot
  end before it. Follow the chain back through the rows: the task before it
  is the one that ends where it starts. "Idle by then" is what shortening
  that chain could give back to the pass, at most.
- A long task on a worker that is never last is not the limit. A task on the
  draw thread delays the pass only by its own time.

**Limits.** A task belongs to the pass in which it starts. Passes cut by the
capture's start or end are left out and counted. A capture set in the INI
before the game starts asks for the hooks before the game has run that code:
it gets samples and no task times; start captures in the world. The hooks stay
in until the game exits. They ran in the game in the second capture, below.

### Second capture, November 10, 18:10

The same scene with the fixed walk and the render task hooks, both run in the
game for the first time: 21,657 samples in 2,092 eye passes of 10.34 ms; the
thread stopped 20.4 us a sample, 2.0% of the passes' time. 93.4% of the walks
reached the eye pass's own call (1,428 ended at an address that is not code,
23 at the frame limit), and 198,895 of 258,993 frames were unwound by the
game's own table: the caller tables stand now. Every task was named; the drain
was timed in every pass.

- **The drain is 6.2 ms of the 10.3 ms pass** (60%): the draw thread ran tasks
  itself for 2.5 ms of it and had none for 3.7 ms. On the stacks, the drain
  (`0xF1BD50`) is on 59.6% of the samples and the job system's help attempt
  (`0x9E9EC0`) on 49.2%.
- **The chain the drain waits for**, mostly on worker threads, in ms from the
  drain's start (left eye; the right is the same within 0.2 ms):
  1. `Collect Draw Calls`, 1.2 ms (+0.13 to +1.33; longest 2.8-4.5), one
     serial job, 99% on a worker. Beside it `Shadow Directional Draw Call
     Collect`, 1.1 ms.
  2. `Depth Pass` 2.85 ms and `Forward Pass` 2.83 ms side by side (+1.38 to
     +4.2), one job each, always on workers.
  3. `Late Post Processing`, 3.8-3.9 ms (+2.44 to +6.2), 93% on a worker: it
     starts before the Forward Pass ends and its end is the drain's end
     (`Release Popcorn Draw Calls`, 5 us, follows it and is the last task in
     99.7% of passes).
- Off the chain, but long: `Directional Shadows` 2.1 ms (62% on the draw
  thread), `Clutter + Height + Fluid + Friends` 1.1 ms, `Transparent Pass`
  1.0 ms.
- Waiting is still only 1.7% of the draw thread's samples: it spins.

So the pass is as long as Collect Draw Calls, then the Depth or Forward Pass,
then Late Post Processing, and what happens inside those links decides it.
That capture could not say: it sampled the draw thread only, and those tasks
ran on workers. Table 8 is for that.

### Inside the render tasks

During a capture the sampler also stops **whichever thread is running a
watched render task** and takes the same kind of sample of it.

**Which thread is in which task.** The hook on the task runner already
brackets every task's run on the thread that runs it. Around the run it now
also writes that into the thread's own slot of a fixed table
(`steamvr/task_slots.h`): 64 slots, one per thread that ever ran a task. A
thread finds its slot by its id and claims an empty one with one atomic
compare-exchange; slots are never given back. A slot holds the thread's TEB
and a stack of up to four open runs (task name, index, eye, a run number, and
an address in the hook's stack frame), because a task that waits helps with
other jobs, another render task among them: the inner run is then the
thread's task, and the outer one again when it ends. Only the slot's own
thread writes it, with its sequence number odd while it does, so a reader
never takes two states for one. It is stores into memory that is there from
the start: no allocation, no lock, no log, and only while a capture watches
tasks.

**The sampling.** At each tick, before the draw thread's own sample, the
sampler reads the 64 slots, keeps the threads whose innermost run is a watched
task, and stops at most three of them, one after the other, starting after
the last one stopped at the tick before - so when more than three threads are
in watched tasks they take turns. A thread's handle is opened once and kept;
the system is asked once where that thread's TEB is, and the slot's word must
agree. Stopped, the thread's registers are read, then its slot: only if it
still names the run the thread was picked for is the sample kept (the slot
cannot change while its thread is stopped), otherwise it is dropped and
counted as "moved on". Then the stack is copied from the stack pointer to the
hook's frame, within the bounds in the TEB, and the thread runs again. The
draw thread is not stopped a second time: its own sample notes the task its
slot names, and the frames up to that task's call are that task's sample too.
The walk up a task's stack ends at the hook's own frame in this mod.

**Reading table 8.** After the head (what was watched, samples, how many ticks
had more threads than could be stopped, the stops' cost, what was lost) each
task that got samples has:

- a head line: **samples**, how many from the draw thread and from other
  threads, the **achieved rate** in samples per second of the task's run time
  (about 1,000 when every tick could take it; less when tasks took turns),
  its runs and mean run time from table 7, and the share of walks that
  **reached the task's own call** - near 100%, or only self time stands for
  that task;
- **a.** whose code the sampled instruction was in, as % of the task and ms of
  a run;
- **b.** waiting or running, the wait calls, and who waits (the first caller
  outside the system's DLLs, then the nearest game function);
- **c.** the top 15 functions by self time (module + RVA of the function's
  start);
- **d.** the top 15 game functions on the stack, inclusive;
- **e.** the samples in the GPU driver, D3D12, DXGI, DLSS, ReShade or this
  mod, as `whose code < the nearest game function`: which game code the
  outside work is done for;
- **f.** the samples in this mod and ReShade by function. The RVA is the
  function's start in the DLL: look it up in the mod's link map to name the
  callback. A name after it is the DLL's export at that address.

A row's ms is its share of the task's samples times the task's mean run. The
eyes are shown together; when a run's time, or what a tenth or more of it
goes to, differs between them by more than 10%, the tables carry a left and a
right column instead. The log has four or five `task <name>:` lines per task:
the head, whose code, waiting, the top functions, and this mod's and
ReShade's.

**Limits.** Samples inside a run nested in another count for the inner task
only, while the outer task's run time still includes it. A thread stopped
while it holds one of the game's spin locks keeps the others spinning for the
20 us of the stop, as the draw thread's stops already do. With `all`, more
threads can be in tasks at once than are stopped at a tick, and each task
gets fewer samples: its head line says what it got. Not yet run in the game.
## Draw thread: the bodies' physics on its own thread, November 10

**Gain not yet measured in a headset.** Built and tested natively only.

Evidence, the owner's headset log of 2026-11-10 16:32-16:39: the `input` part
of `Frame pacing: XR begin, ms a pair` was 0.26-0.30 ms a pair with no ragdoll
alive, 0.37-0.39 with 1-2, 0.53 with 3 and 0.58-0.84 with 5-6 (`Frame bodies:
ten seconds: ... ragdolls most=N`). So the bodies that give way cost the draw
thread roughly 0.3-0.5 ms a pair in a big fight. This is inferred from those
timings: the step itself was not timed.

The bodies' Box3D world now lives on one worker thread (`limb_worker.h`), which
makes it, steps it and destroys it. Each frame the draw thread hands over that
frame's time, player position, weapon capsules and posed bodies, and picks up
what finished since the frame before. Only the newest frame waits: one handed
over while the worker is still stepping replaces it, and the fixed 1/120 s
steps are counted from the frames' own times, so nothing queues and no
simulated time is lost. The worker gives each batch's answers straight to the
board the skeleton hook reads, the moment its steps end, so a pose made later
in the same frame is bent by that frame's steps as before; a pose made in the
half millisecond before the batch ends uses the frame before's answer. The
hand's tick and the counters are picked up at the next frame's input, one
frame later than before. The worker runs at normal priority. Making and
destroying a Box3D world takes one lock (`physics_worlds.h`): Box3D keeps all
worlds in one table, and the bottles' world is still made on the draw thread.

The bottle and prop world stays on the draw thread: the same frame reads it
back many times (a let-go bottle, the thrown potion's pose, props' matrices,
traces for the throw sigil), and it already skips its step at rest.

**What to read in the next log.** `Frame bodies: worker: ten seconds: N step
batches, mean X ms, longest Y ms; N frames handed over, N replaced before they
were stepped` is the cost that left the draw thread. `input` in `Frame pacing`
with 5-6 ragdolls should be near its no-ragdoll value (0.26-0.30 ms a pair).
Replaced frames mean the worker did not finish within a frame; a few are
harmless, many would show as bodies reacting late.

## Draw thread: panel uploads and prop physics, November 10

**Not yet measured in a headset.** The changes below passed the native build
and its tests; none has run in a headset, so the gains are expected, not
measured. A headset log from the owner's PC showed the game's draw thread as
the limit: in fights a stereo pair ran 1-2 ms over its slot. Three pieces of
work on that thread were cut.

**The wrist atlas uploads only what changed.** Any life or mana change
re-uploaded the whole 1024 x 1024 interaction atlas: 0.80 ms on the draw thread
each (0.61 ms of it the copy into the upload buffer), 15-34 times in 10 s. The
painter's thread now compares each atlas with the one it painted before
(`atlas_dirty.h`) and hands over the 64-texel tiles that differ; the draw thread
copies those tiles' rectangles alone, and uploads nothing when the picture is
the same. A swapchain hands out several images in turn, so each image also gets
what it missed while the others were written: the image shown is always whole.
The swapchain's image list is read once instead of twice per upload.

**The head-locked overlays do less per repaint.** Blood, Arcane Decay, guard
strain and the glyph trail get the same changed-tile uploads into the shared
master, and their pictures arrive in the atlas's channel order, so the draw
thread never exchanges channels pixel by pixel. An upload no longer has a
command list of its own: the frame's one list at its end puts the staged
pictures into the master and copies on to the swapchain image only what that
image is behind by, where it copied the whole 2048 x 2056 master (16 MB) for any
picture. Their looks and repaint rates are unchanged: Arcane Decay's picture
really differs at each 25 Hz repaint, so its 1 MB copy remains.

**Prop physics does not step at rest.** With level props catalogued the Box3D
world stepped at 120 Hz on the draw thread although every body in it was
static. Without a bottle, a thrown bottle or a moving prop no step is taken; the
weapons' bodies are placed where the steps would have left them and the step
clock keeps its phase, so a prop a weapon reaches is set going and stepped on
the same frame as before (`dropped_bottles_test.cpp` compares the two). The
weapon sweep also skips props outside its bounds before the closer test.

**What to read in the next log.** `Frame UI refresh:` every 10 s now gives the
share of the atlas copied and how many refreshes were unchanged; its `copy`
should fall well below 0.61 ms. A new `Frame pacing: XR begin, ms a pair:` line
splits the frame's begin into the runtime's wait, locating the head and eyes,
and the input step, which holds the panel uploads; compare `input` with and
without Arcane Decay active (begin rose from 0.31-0.36 to 0.75-1.2 ms a pair
when it came on).

## Render thread waits, October 20

**By turns' passes built in the background.** The passes that turn and move
the eye not drawn were built on the render thread at the first turned eye of
every OpenXR session: 9 shader compiles at optimisation level 3 and 7
pipelines, under the transport lock. Timed on the owner's PC (RTX 5090,
Ryzen 9 5950X), that took about 215 ms in a new process (107 ms compiling, the
rest the driver building the pipelines for the first time) and 112 ms at every
later session. A session starts at each game entry, resolution change and
graphics Apply. The shaders now compile once a process, and a background worker
builds the passes once when a session is set up. The render thread's own build
then takes about 3 ms.

**The transport lock costs no frame time.** The render thread holds the
transport lock through the OpenXR frame wait, begin and end. The earlier notes
below suggested that other threads stall on it. A private counting build
measured 8 minutes of By turns play (town, melee, bow, spells, VR Settings).
Other threads waited 1.5-4.1 s per 10 s in total, mostly during the frame wait,
and all of that waiting was on the mod's own 1 kHz update thread: melee
sampling 107 s, the bow's world epoch 19 s, shield, bow and spell shots under
1 s. The game's threads waited twice (about 0 ms), and the render thread about
0.4 ms per 10 s. The update thread waits for the very poses it then reads,
which the frame publishes when it releases the lock, so nothing arrives later.
The frame loop was left as it is.

## Replay removed, October 20

Replay left Stereo rendering (now VR Settings > Graphics > Performance > Eyes drawn per frame). Walks on the owner's PC
(RTX 5090, Ryzen 9 5950X, 3072 square per eye, 90 Hz headset):

- The game set its biome at every line of its 80-unit map grid, so the
  240-pair settle restarted every 1-5 s while walking and Replay ran on no
  pair. Within one level, the private test builds let it run through those
  lines. Those builds waited for the last replay on every free the game made,
  and never followed a held left present with a second pass, which stalled
  the game for 1 s. With that, Replay ran on about 9 pairs in 10 while
  walking.
- It halved the game thread's CPU a pair (about 18 to 10 ms; fpsVR's CPU
  frame time 17.6 to 12.8 ms), but not the frame time. The right eye's GPU
  work can start only after the whole left pass is recorded, so a frame
  spanned about 20 ms, the GPU busy about 13 of it (60% in fpsVR). SteamVR
  paced it at 45 Hz, as it did Both eyes. By turns ran 74-90 frames/s in that
  day's sessions.

A profile saved with Replay goes by turns. Its code is kept but no longer
registered; the test builds are on a local branch.

## Draw distance and the frame, October 20

Lowering the VR resolution from 3072 to 2560 and then 1536 square changed
nothing: each eye's pass took 8-11 ms of CPU at every size. The game's drawing
thread was busy 46-74% of a core, and the frame waited 2.5-8.5 ms for the
headset because it had missed the 11.1 ms frame. The owner then stepped through
the settings in Rogue Encampment, standing at one spot facing one way, and
watched the readout on VR Settings > Graphics > Performance. The same timings are in the log's 10-second
lines. The run used By turns, a 90 Hz headset and an RTX 5090 with a Ryzen 9
5950X:

| Setting | Drawing a frame | Frames/s |
| --- | --- | --- |
| Rings 3, objects 360, game Shadow Quality 4 (1536 square) | 10.8-11.6 ms | 45 |
| Shadow Quality 4, then 2, then 1 | 9.8-11.4 ms | 45-50 |
| Rings 2, objects 260 | 7.7-9.1 ms | 55-80 |
| Objects 210 | 6.7-7.4 ms | 88-90 |
| The same, ReShade's Generic Depth add-on off (restart) | 7.1-7.3 ms | 89-90 |
| The same, at 3072 square | 7.0-7.3 ms | 89-90 |
| Objects 160, 2560 square | 6.4-6.5 ms | 89-90 |

The draw distances did it. Going from rings 3 / objects 360 to rings 2 /
objects 210 halved the draws counted per frame, from about 14,000 to 6,500,
and with that the drawing time. Once the frame fit, resolution made no
difference. Shadows took off about half a millisecond, and Generic Depth
nothing measurable. The default object distance became 210, just past the
fog's end at 200, where further objects cost frames and hardly show. The
shipped default had been 300, and 260 still missed the frame in the camp.
Profiles that set the key keep their value.

About 10 s after each VR resolution change the game stops drawing the world
for about 3 s ("no world camera" in the log) while it rebuilds at the new size.
That is the game's own work, not a gameplay stall.

## Replay, October 19

**Replay** ports upstream's right-eye command-list replay (see the Issue 20
notes below, where it was first identified as the main architectural
difference). One CPU pass draws the left eye; its lists run again on the GPU
with the right eye's camera constants. Upstream reported 127-159 stereo pairs/s
with it against 108 with two passes on the author's PC, and about 5-6 ms of CPU
per eye pass as the limit. On the owner's PC a pair took about 16.7 ms of work
(left 6.86, right 6.95 ms of it), so a CPU-limited session should gain most of
the right pass; a GPU-limited one gains little, as the GPU still draws both
eyes.

First working run (Act 1 camp, 3072 square per eye, DLSS off, the game's
temporal anti-aliasing on): 446 of 446 pairs from one pass, the game's 35
lists in its 5 calls (0.08 ms to submit), about 94 camera records folded a
pair in 46 slots, none overflowed. The right eye's CPU time fell from about
6.2 to 0.8 ms, but the rate stayed at 44.6 pairs/s: SteamVR paced the game at
half of 90 Hz, and the end-of-frame wait for the GPU rose from about 4.9 to
8.9 ms - the GPU, drawing both eyes in full, became the limit.

The limit was the end-of-frame wait, not the GPU's speed: with the
conservative wait the CPU and GPU take turns, so a frame costs the CPU's time
plus the GPU's. With `defer_gpu_wait=1`, the game's FXAA and Vertical Sync
off (3128 square per eye, Headset; Act 1 camp, standing), Replay drew 889 of
889 pairs from one pass: 88.9 pairs/s with the runtime predicting 88.9 Hz,
against 44-45 before. Leaving the camp, a biome set paused it and it took
about a minute to settle again, at 40-48 pairs/s in two passes meanwhile; the
10-second line now counts what starts the settle again. Replay briefly became
the default stereo rendering, and the installer now sets `defer_gpu_wait=1`.

A later session (3128 square, the deferred wait on, switching modes with
fpsVR running; the owner found By turns best) measured:

| Stereo rendering | Headset frames/s | CPU per frame |
| --- | ---: | --- |
| By turns | 86-88 (each eye drawn 43-44) | game pass 5.7-7.4 ms |
| Replay, replaying | 57-67 | left 7.9-8.3 + right 0.75 ms |
| Replay, paused | about 45 | two passes |
| Both eyes | 44.7 | 6.7 + 6.4 ms |

Outside the camp the game set the same biome 1-13 times in 10 seconds, each
restarting Replay's 240-pair settle, so it drew two passes much of the time.
Noting the left pass's lists costs about 1.5 ms, which left a replayed pair
just over the 11.1 ms budget. By turns needs the deferred wait as much as
Replay: an earlier run at 3072 square without it went 43-46 frames/s, the
frame's end waiting 5.4-6.3 ms for the GPU (1.2-1.4 ms deferred). By turns
became the default, and the Video page offers the deferred wait in every mode.
At 2048 square every mode's pass took 12-14 ms, against 6-7 ms at 3128, for
reasons not yet known; the interaction atlas upload took 5.4-7 ms on the
frame thread, up to once a second (1.2 ms on October 10).

Differences from upstream: the right eye's camera math is a pure header with
tests (the fold's V*P_R matches a true right-eye camera's clip coordinates);
camera positions inside a found record's matrices are not taken for stand-alone
ones; the native command-list hooks and the upload-buffer mappings are made
only once Replay is first wanted; the left eye reaches the headset through the
transport's normal capture at the held present, and the right eye's pose is
the left one moved along its x, so the layer matches what was drawn.

## Eyes by turns, October 19

On the owner's Windows PC a stereo pair took about 16.7 ms of work: game 0.90,
left draw 6.86, right draw 6.95 and OpenXR submission 1.95 ms. That is over the
11.1 ms budget at 90 Hz, so the runtime paced the game at about 44 pairs/s.
These are one session's 10-second averages, not a controlled benchmark.

VR Settings > Graphics > Performance > **Eyes drawn per frame: One by turns** (`[stereo] rendering` 1)
draws one eye per game frame and resubmits the other eye's last image at its
own pose, following upstream's "Native OpenXR - eyes by turns" mode. It removes
the second CPU draw from every headset frame without replaying command lists,
so culling, labels, effects, foveation and DLSS stay per eye. Each eye still
updates at half the headset rate, and the eyes are one game frame apart. The
right-eye replay described below would keep both eyes from one frame but
was then unported (it is now Replay, above). Both eyes each frame was then the
default.

The first headset test (SteamVR, Steam Frame, 3072x3072 eyes; DLSS off - the
game creates a DLSS instance at start but never evaluates it - and the game's
temporal anti-aliasing, `Anti Aliasing` 3, on) looked
right with the head still but jittered and lost convergence in every head
turn. Then the other eye went to the runtime at its own older pose, which
SteamVR should reproject per eye. The candidate now turns that eye itself:
each eye's image as shown is kept (`KeepTurn`), and on the frames that draw
the other eye a full-screen GPU pass rotates it to this frame's view
(`TurnEye`, `turn_warp.h`). Both views then carry one frame's poses, as from
a pair. In that session the GPU, not the CPU, limited the rate: both eyes ran
at 25-28 pairs/s, by turns at 42 frames/s (21 per eye), and one eye's pass
took 11-14 ms against about 7 ms per eye in the measurement above.

The second test: head turns were right, but walking left one eye lagging. The
turned eye still showed the world from where the hero stood a frame earlier,
10 cm or more at a run, which a rotation cannot correct; that needs the scene's
depth (a positional reprojection). That candidate became **Hybrid** (since
removed; By turns keeps its rule until both eyes have depth): a pair
from the hero point's first step to 0.3 s after its last and on a snap turn,
by turns only in first person, stick and mouse turns part of the GPU turn.

**By turns** then added the positional reprojection. Each eye's scene depth is
kept with its image (scenedepth's per-present copy, kept even when no effect
wants it), and where the eye stood in the world (View) and its near plane. The
eye not drawn is a grid of 4-pixel cells over the old image, each vertex put
at near / depth along its ray, carried through the world to the current eye
(TurnMove) and rasterised with a reversed depth test, over the rotation-only
turn for the edges. GPU tests check a wall, the sky, occlusion by a nearer post
and DLSS's drawn corner. Not yet measured in the headset: its GPU cost (a 3072
square eye is about 3.5 million grid vertices) and how the stretched
disocclusion edges look.

## Issue 20 investigation, October 12

[#20](https://github.com/bearstonem/d2r-pcvr/issues/20) reports roughly 60 FPS
and less than 50% GPU utilization on an RTX 5080, compared with 90 FPS and
better clarity in another mod. The CPU, headset/runtime, refresh rate, exact
mod versions, frame metric and comparable settings are still unknown. No
reporter capture has arrived. This candidate addresses costs found in our
code; it does **not** establish that the RTX 5080 report is fixed.

The saved October 10 native Windows log contains a ten-second window with
left/right draw means of 6.77/6.12 ms, including Present means of 0.50/0.38 ms.
The two draws alone exceed the 11.11 ms full-90-Hz budget. A separate 109.5 ms
hitch spent 89.1 ms in XR begin, showing why a long frame cannot always be
attributed to drawing. These are local historical captures, not the reporter's
hardware, matched A/B measurements, or evidence of a specific FPS cap.

Current upstream at
[`4b6284c0766c089139693a504333b9a19201cdd2`](https://github.com/natpoh/diablo2-vr-port/tree/4b6284c0766c089139693a504333b9a19201cdd2)
has a significant architectural difference: its
[`replay_right=1` default](https://github.com/natpoh/diablo2-vr-port/blob/4b6284c0766c089139693a504333b9a19201cdd2/d2r_vr.ini#L91)
records the engine's CPU draw once, then replays GPU commands with right-eye
camera constants. Our build still invokes the engine draw twice. If the
reporter's comparison version uses this path, it is a plausible larger source
of the difference. Its identity/version must be confirmed.

A replay port needs per-eye view/projection/history buffers, direct/compute/copy
queue ordering and resource lifetimes, correct right-eye depth for effects,
and one desktop Present per pair. Our native OpenXR capture, VRS masks,
physical controls and spatial UI also need integration. The upstream path has
fallbacks and recent area-transition/depth fixes; copying it wholesale would
not validate those behaviors here. No replay code is included in this candidate.

Implemented changes:

- HUD bind/scissor/reset callbacks reject command lists outside the UI pass
  before taking the shared HUD mutex. A bounded atomic membership filter allows
  false positives only; collisions still consult the locked authoritative map.
  UI-list reset/destruction removes membership. UI capture, hiding and map
  redirection retain their existing critical sections.
- Per-thread resource-description caches avoid repeated native metadata calls
  in VRS, depth and HUD bindings. Resource creation/destruction and device
  destruction invalidate them. RTV/DSV-to-resource resolution is deliberately
  uncached: D3D12 descriptor copies can replace those mappings without an
  `init_resource_view` event. A HUD exit reuses its resolved metadata locally.
- Missing `[render] rings` and `model_radius` keys use the shipped defaults
  (2/300), rather than 4/1000. Camera and settings UI share those defaults;
  explicit INI values are preserved. Object-distance adjustments use steps of
  50 instead of jumping directly from 300 to 50.
- Routine ten-second logs add `Frame pacing`: predicted runtime application rate,
  XR begin/wait, end/submit and total GPU fence averages alongside the existing draw
  timings. Bounded hook captures include resource lookups and HUD lock waits.
- The report defaults to `1000 / refresh_hz`, one complete stereo pair per
  refresh. `--pair-refreshes 2` retains an explicit half-rate comparison. Older
  CSV/log formats still parse. Historical late-pair counts below used the old
  half-rate budget and must not be read as full-refresh success rates.

Validation on Windows, Ryzen 9 5950X (local machine, not the reporter's CPU):

- `powershell -NoProfile -ExecutionPolicy Bypass -File steamvr/build_windows.ps1 -Test`:
  native DLL builds, **42/42 CTest cases pass**. New cases cover description
  lifetime/device invalidation, descriptor rebinding, worker isolation,
  membership collisions, removal/reuse and concurrent membership. Existing
  settings fixtures cover partial INIs and retention of explicit distances.
- `.\deps\python\python.exe -m unittest discover -s steamvr -p profile_report_test.py -v`:
  **7 tests pass**, including a synthetic 13 ms pair that misses full 90 Hz but
  passes an explicitly requested half-rate comparison.
- `resource-descriptions-test.exe --benchmark`: native D3D12 metadata query
  versus cache hit, 30.10 versus 2.58 ns/query with one thread. Absolute cost
  is small and cannot explain the reported FPS gap by itself.
- `active-keys-test.exe --benchmark`: isolated empty HUD registry, 5.70 versus
  0.71 aggregate wall ns/query with one thread; 38.91 versus 0.20 with eight
  workers. These are synthetic contention measurements, not game frame-time
  savings. Real UI work can still wait on the HUD lock.
- Candidate runtime commit `f014e6d` was installed into the local Steam and
  Battle.net copies after backing up the previous DLLs, settings and saves.
  Installation preserved their settings and player data. The Steam edition
  (game 3.3.93787) was launched and measured in offline Paladin gameplay on a
  Ryzen 9 5950X / RTX 5090, using SteamVR OpenXR and Steam Link to Steam Frame
  at 90 Hz. Battle.net gameplay and the reporter's RTX 5080 remain untested.

Local headset measurements, October 12 evening:

| Capture | Scene scale / terrain rings | Mean pair ms | Throughput FPS | Pair p95 ms | Left + right draw ms |
| --- | --- | ---: | ---: | ---: | ---: |
| Moving, sequence 10121839 | 133% / 4 | 25.887 | 38.6 | 32.665 | 16.395 |
| Standing, sequence 10121844 | 100% / 2 | 24.779 | 40.4 | 32.451 | 15.898 |

Each capture contains 360 stereo pairs, with `profile_gpu=0` and
`profile_hooks=0`. GPU timestamp queries and all-thread hook attribution were
disabled; main-eye scopes remained active. Routine ten-second windows ranged
from 41.8-44.1 FPS early in gameplay and 33.2-39.0 FPS during movement. GPU
utilization spot samples were 29-39% on the RTX 5090, including 34% after the
second capture. These are application stereo-pair rates, not headset delivery
or compositor reprojection measurements.

The user changed both scene scale and terrain distance before the planned
terrain-only comparison could start. Position/view and motion also differ
between the captures; this table does **not** isolate either setting's effect
or establish a gain from the candidate DLL. There is no matched previous-DLL
capture. The bounded captures cannot establish the reporter's bottleneck.

Eye images remain 3840 x 2160. Both runs used fixed foveation and symmetric
projection, object radius 300, and `defer_gpu_wait=0`; shadows, AO and
atmospherics were 2, with DLSS and dynamic resolution disabled. In the second
capture, average XR begin/end were 2.708/4.721 ms, with 3.216 ms of GPU fence
waiting included in XR end. Coarse per-thread CPU totals averaged 14.714 ms
across the two eye draws, consistent with CPU draw work and synchronization
limiting throughput rather than sustained GPU saturation. They are not
exclusive high-resolution CPU profiles. Periodic roughly 80-90 ms hitches
included an eye draw around 62 ms without pipeline creation; their cause is
unresolved. Neither capture reaches the full 90 Hz budget of 11.111 ms.

Temporary profiling keys were removed after each capture, with the INI verified
byte-identical to its pre-capture contents. The user's final 100% scale and
two-ring setting were retained. Raw logs, CSVs, DLLs and backups remain local
under ignored `build-frame/` paths; only aggregate results are recorded here.
Deferred GPU waiting, scene resolution and projection source defaults were
not changed by this candidate.

Remaining validation needs the same offline character/scene, runtime and
settings before/after a DLL swap, with routine logs plus separate 360-pair
stationary and walking captures (`profile_gpu=0`, `profile_hooks=0`). An
attribution capture can then enable hooks. Test the map tab, labels and spatial
NPC/inventory menus as well; those UI regressions have not been checked here.
Record actual eye dimensions, scene scale, symmetric projection and VRS when
comparing clarity. Fresh/full installs use 100% scene scale from v0.3.10;
the previous 80% default rendered only 64% as many pixels. Update / repair
preserves existing video settings. Lower resolution does not remove CPU draw/submission work.
Keep #20 open until the reporter's bottleneck and improvement are measured.

### Follow-up: periodic diagnostic stalls

The ten-second hitches in the `f014e6d` session line up with
`OnReshadePresent` calling `BusyThreads` synchronously. Its Toolhelp snapshot
enumerates system threads before querying this process's threads. The native
standalone scanner benchmark measured 52.078-53.467 ms (median 52.850 ms),
consistent with the roughly 54 ms added to an otherwise 8 ms eye draw.

Native builds now start a bounded diagnostics worker during plugin load.
Present submits a value-only request and polls for the completed report;
snapshot creation, thread queries, allocation and sorting run on the worker.
Addon callbacks are unregistered before the worker is joined at unload. The
worker reads OS thread counters only and never follows game pointers or uses
XR/render resources. Percentages use elapsed thread CPU time, retaining thread
creation identities to reject recycled IDs, instead of a cycle/CPU-time ratio
dependent on clock speed. Worker startup failure disables the scan.

`steamvr/build_windows.ps1 -Test` passes **43/43** native checks. The new fixture
covers CPU percentages, reused IDs, absent/invalid counters, restart and
render-side polling while the scanner is deliberately blocked. In its native
benchmark the background scan took 53.182 ms while request submission took
0.300 microseconds.

Runtime commit `918bd5e` was installed and tested with the same local Windows
5950X / RTX 5090 / Steam Frame setup, Steam game 3.3.93787 and offline Paladin.
Three 360-pair captures with hooks/GPU queries disabled contained diagnostics
scans of 57.63, 62.61 and 60.14 ms on the worker. Their maximum complete pair
times were 34.944, 28.648 and 34.026 ms respectively: the scan no longer
appears as a roughly 62 ms eye draw. The session's remaining logged >80 ms
hitch at entry spent 417 ms in the game gap while loading. No average FPS gain
from the diagnostics change is established by a matched previous-DLL run.

A separate native Windows trial changed only the existing GPU wait option,
keeping 100% scale, two rings, radius 300, fixed foveation and symmetric
projection. Each row is 360 pairs with hooks and GPU timestamps disabled:

| Sequence | `defer_gpu_wait` | Mean pair ms | Application FPS | Pair p95 ms | Eye draws ms | GPU fence ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1791856478 | 0 | 25.302 | 39.5 | 32.594 | 15.750 | 3.337 |
| 1791856539 | 1 | 22.378 | 44.7 | 25.436 | 15.930 | 0.000 |
| 1791856550 | 0, restored | 24.005 | 41.7 | 31.543 | 16.018 | 3.219 |

The character stayed at one position, but head yaw changed within and between
rows (124-153, 111-124 and 124-131 degrees). These are not exact view matches.
Eye draw times remain similar; with overlap enabled XR end fell to 1.234 ms,
while XR begin rose to 3.936 ms. This supports a local pacing benefit, not
eliminated rendering work or a universal percentage gain. Copy allocator
reuse and shutdown still wait for GPU completion. The INI was restored
byte-for-byte after this trial; source defaults remain conservative because
earlier Linux deferred-wait testing did not establish stable streaming.

A subsequent one-minute walking/turning trial held 44.7-45.0 FPS in complete
ten-second windows with GPU overlap enabled. These moving views are not
matched before/after benchmarks. The owner confirmed the image, tracking and
controls looked normal. After the automatic rollback, `defer_gpu_wait=1` was
enabled as a local preference on this PC; 100% scale, two rings and fixed
foveation were retained. The shipped default remains 0. Longer sessions,
area transitions and the broader UI regression checks remain outstanding.

Attribution sequence 1791856607 (`profile_hooks=1`, GPU queries off) covered
18 threads. Approximately 22,565 pipeline binds/pair reached callbacks;
sampled VRS pipeline/draw and UI world-bind costs on the main draw thread were
0.130/0.131/0.120 ms per pair, while its two eye draws totalled 16.359 ms.
Skeleton game/mod estimates peaked at 0.088/0.034 ms per worker per pair.
These inclusive concurrent estimates cannot be added into a frame cost.
The input-tick estimate includes transport-lock waiting and is not exclusive
CPU work. Sparse resource/HUD-lock timing rounded to zero and must not be
treated as proof of zero cost. The capture's 36.2 FPS includes attribution
overhead and changing head direction; it is not a comparable throughput run.
Profiling keys were restored byte-for-byte afterward. The larger
two-engine-draw cost remains the primary architectural follow-up.

## Native Windows continuation, October 10 afternoon

Native SteamVR streaming to Steam Frame now launches the mod and an offline
character successfully. The owner reports the native performance candidate runs
"superbly". This is subjective feedback; no bounded native baseline/candidate
comparison has completed. Windows uses 80% resolution scale and shadows/AO/atmospherics 2,
fixed foveation on, gaze off, wait 0 and radius 300. Actual game eye images are
3840×2160; the standalone probe's 2160×2160 recommendation is a separate value.
The scene/settings differ from Linux; no cross-OS performance gain is inferred.

Build `e27084ed…`, installed at 17:39 PDT, adds the owner's requested body
calibration and shoulder swap controls (32 native tests pass). The settings-menu
calibration saved eye height 1.65854 m and controller span 1.50859 m live.
That changes world scale and arm proportions: any later baseline/candidate
comparison must hold this calibration and the corrected camera INI constant.
Do not include calibration/INI writes or coordinate probes in timed captures.
The new shoulder gesture uses the existing confirmed native equipment request;
hip overlay anchors are removed. Cave swing mismatch diagnostics are expanded,
but collision/warp guards are retained and the cave issue remains open.

The 17:52 cave reproduction supplied paired native/render positions confirming
terrain elevation shear on X/Z. Candidate `f559b3e5...` corrects melee's player
comparison and enemy capsules without changing the 0.65 m warp limit. All 33
native tests pass; installed at 17:55 after normal exit. The owner reports "it all
works" after the offline retest. Logs confirm accepted cave melee contacts with
no position mismatches, return outdoors, and normal exit at 18:02. This validates
the gameplay correction, not a performance improvement.
The bounded read-only coordinate capture is diagnostic evidence, not a timed run.

Before a bounded baseline capture began, Akara dialogue froze desktop and
headset. Dump analysis points to synchronous `SetForegroundWindow` inside the
mod's render/input callback, re-entering a game focus path waiting on an SRW
lock. The performance candidate now defers activation through the window queue.
25 native C++ tests pass, including the focus regression. Candidate SHA256:
`9b3ce9df5ba307222c5d1d04848ed74ab2aeec83a6f1e4325155268a55f075f7`.
Its log records Akara dialogue opening/closing twice, followed by gameplay and
normal Save & Exit. Original baseline and saves remain backed up.

The owner now requests fixes for missing torso/belt potions and loss of wrist
vitals/free-swing damage after a dungeon transition. A follow-up DLL
`996cc430ca276d65a1aaa877de960b2c95a8dd4ea2c5ae2d1062cdabcfbe134d`
is installed, preserving the performance changes and current graphics/INI.
SteamVR's native probe confirms requested formats 29/10 use resource formats
27/9 (typeless). Potion and UI conversion GPU tests failed with typeless
textures before the fix and pass with explicit typed views afterward. All 29
native tests pass, plus potion stereo/readback tests including SteamVR's sRGB
format. Callback tickets recover discarded game/UI work without executing late
callbacks against newer requests. Headset validation and torso diagnosis remain
pending; the callback cause of the reported transition issue is not yet proven.
Diagnostic stereo captures must be excluded from performance measurements.
Owner testing confirms belt models render with `996cc430…`; torso and cave
swings still fail. Cave diagnostics show fresh UI snapshots but expired native
local-player identity, ruling out a stalled UI queue for that wrist failure.
Next candidate `5847a204…` is installed with UI-thread identity refresh, closer
belt configuration support and stable empty-set detection; 30 native tests pass.
Normal game closure and backups preceded installation at 17:14 PDT. Graphics
are unchanged; belt_forward is now 0.06 m at the owner's request. Headset cave
validation confirms wrist HP/mana survives the cave transition. Cave swings
still fail: callbacks run, but the server/render player-position guard rejects
the requests. Normal-posture captures confirmed torso/shield clipping. The
installer had emitted a malformed first camera section, so Win32 ignored the
intended near=0.2 and used the default 1.5. Correcting the installed INI live
fixed torso/arms/shield clipping (owner-confirmed); installer parsing and its
Win32 API regression test now pass. The actual camera settings changed to the
intended values at 17:24:50 PDT. Future controlled comparisons must use the same
corrected configuration for both DLLs. No performance measurement is inferred.
See the current [Windows handoff](../WINDOWS_HANDOFF.md) for local evidence.

## Afternoon retest and Windows handoff

The owner returned and tested the restored baseline: **"Still stalls and loses
image quality"**. After a full PC reboot, fresh SteamVR and Frame connection,
the same baseline still failed: **"Still happening"**. The fresh driver log
recorded **119 stream reset requests before D2R launched**, from SteamVR startup
at 15:40:34 to the launch at 15:41:22 PDT. At least one failure exists outside
the mod; separate native game-update stalls remain unresolved.

| Restored-baseline capture | Pairs | Mean ms | p95 ms | Max ms |
| --- | ---: | ---: | ---: | ---: |
| Before reboot / 10201 | 360 | 23.759 | 31.631 | 37.521 |
| After reboot / 10202 | 360 | 22.932 | 30.004 | 35.161 |

Views/routes differ, and these short windows miss larger intermittent stalls
visible elsewhere in the logs. They do not demonstrate a reboot performance
gain or refute the owner's feedback. Graphics/DLL settings were unchanged.

A manual 50 Mbps streaming test was started but **not evaluated**: the owner
chose a clean Windows installation before providing a comparison. SteamVR Link
was restored to automatic bandwidth, target 200 Mbps, with OpenVR readback
verified. No conclusion can be drawn about the 50 Mbps setting.

Current next step is [WINDOWS_HANDOFF.md](../WINDOWS_HANDOFF.md), baseline first;
native Windows is untested. Portable numeric evidence, DLL hashes, validation
and limitations are in [evidence/2026-10-10-handoff.json](evidence/2026-10-10-handoff.json).
Raw logs are retained locally, excluded from GitHub. The handoff release keeps
the baseline distinct from the current-source experimental performance DLL.

## Current disposition: rollback after severe stalls

After the captures below, the owner reported random stalls during movement,
combat and menus, stuck/catching-up frames and severe temporary image-quality
loss. He requested further investigation without headset use and went to bed.
The game was closed; the pre-performance DLL `16e24f55…` was restored with
`defer_gpu_wait=0`, `model_radius=300` and all profiling off. Other settings,
game graphics, saves and SteamVR/network configuration were preserved. No game
launch or headset test was performed during this follow-up. The rollback is a
comparison baseline, not a demonstrated cure. Both candidates and all source
changes are preserved; `build-frame/d2rl-vrcam.dll` now contains the later,
**staged-only** `bc51fd37…` candidate, not the installed DLL.

Records: `build-frame/latest-perf-regression.json` and
`build-frame/latest-perf-offline-stage.json`. Original logs, ten Link histories,
configuration and replaced DLL are preserved under
`build-frame/backups/perf-regression-20261010-023124`.

### Streaming was also failing

Saved SteamVR Link histories contain 10,711 unique driver rows from
02:20:54.816 to 02:24:53.801 PDT, after merging 18,993 overlapping input rows.
The Link log records **147 video stream reset requests** in that interval,
including bursts of retransmission requests for messages no longer retained.

| Driver stage | Median ms | p95 ms | Maximum ms |
| --- | ---: | ---: | ---: |
| Gate release → app submit | 17.799 | 23.226 | 126.808 |
| Encode start → end | 7.576 | 8.866 | 12.371 |
| Send start → end | 0.528 | 0.795 | 1.564 |
| Send start → reported receive | 7.772 | 80.810 | 734.133 |
| Receive → decode start | 0.059 | 0.189 | 146.378 |
| Decode start → end | 5.560 | 7.129 | 26.534 |

These stages have different valid sample counts. Missing decode/receive fields
are unknown, not zero work; some frames never acquired those timestamps. The
driver clocks wrapped during this interval and must be handled as 32-bit
microseconds. Do not subtract remote-clock timestamps from host timestamps.
The displayed receive values are the driver's already-aligned fields, not a
direct measurement of pure radio latency.

For example, the frame released at 02:23:54.746 had gate→app submission of
16.401 ms and encode time of 7.493 ms, but send→reported receive of 674.954 ms.
At 02:23:55.546, the same measurements were 16.240, 6.319 and 734.133 ms;
that row had no decode completion. Game rendering alone does not explain those
delivery delays. The evidence implicates transport/receiver handling, but
does not distinguish wireless problems, driver queuing/retransmission or client
handling. Actual bitrate/resolution is absent, so the reported picture collapse
cannot be quantified from these logs.

Reset requests also occurred at 01:52–01:54 before installing the first CPU
candidate, and before enabling deferred wait at 02:01:10. Thus the streaming
problem cannot be attributed solely to the new DLL or wait setting. The last
session's compositor summary records 14,376 presents and 733 drops, but includes
startup/menus and uses different accounting from stereo-pair profiles; it is
not a like-for-like FPS benchmark against the earlier sessions.

Current adapter inspection found Wi-Fi power saving already off. Kernel logs
covering 01:45–02:26 showed no GPU error or USB reset; their connection-time WMM
parameter warnings do not establish a stall cause. No network tuning or global
driver changes were made. D2R settings remain resolution scale 100, FXAA,
DLSS off and dynamic resolution off. The owner briefly tried room rings 4 and 1
in the VR settings during the last session and returned to 2; final INI changes
from baseline were only wait/radius and disabled hook profiling. The later
menu/settings intervals should not be treated as identical gameplay scenes.

`steamvr/stream_report.py` reproduces these results offline. It merges repeated
histories, retains repeated present IDs at distinct times, prefers completed
records, excludes absent/invalid timings, handles timestamp rollover and scopes
reset counts to the selected interval. Five tests pass; saved full report is
`build-frame/perf-stream-report.json`. These auto-dumps are **fault-triggered
histories**, not an unbiased whole-session FPS or packet-loss survey.

### Additional code finding, staged only

Every INI reload previously marked render distance dirty, even when changing
only a profiler switch, foveation option or unrelated control. Applying model
radius forces the game's visibility sort every tick for 500 ms. The new guard
marks it dirty only for actual ring/radius changes, retaining initial and failed
application retries. This also removes a confound at the start/end of future
profiling captures. It does not fix the independent Link delivery failures or
establish a cure for large native simulation ticks. The candidate cross-build
and 14 report/launcher tests pass; this guard is not runtime/headset verified.

Next session should first establish the restored baseline's delivery behavior,
collecting app timings and Link telemetry together. If resets persist, compare
a fresh streaming session before adding DLL optimizations; then isolate stream
quality/bandwidth if needed. Avoid changing rendering, wait mode, radio settings
and refresh rate together. No further headset testing requested tonight.

## Earlier comparison and its limitations

Linux, Proton Experimental, SteamVR, Steam Frame at 90 Hz; offline Nekro in
town. Owner confirmed the installed candidate's image looked normal, then
reported definite hitches while running. No game graphics settings or
saves were modified. Resolution stayed 100%, shadows/AO 4, DLSS off, fixed and
eye-tracked foveation on, fog end 200.

Each row contains 360 stereo pairs with `profile_gpu=0`. `profile_hooks=0`
except the attribution row. Total includes game update, eye rendering and XR
pacing/waiting; reciprocal throughput is not a compositor drop/reprojection
measurement. GPU profiling was deliberately disabled because it forces the
completion fence being compared.

| Capture / sequence | Wait deferred | Model radius | Mean pair ms | Eye passes ms | Pair p95 ms |
| --- | --- | --- | ---: | ---: | ---: |
| Previous DLL / 10101 | No | 300 | 31.38 | 18.03 | 35.40 |
| Candidate / 10102 | No | 300 | 31.69 | 17.57 | 34.96 |
| Candidate + thread counters / 10103 | No | 300 | 31.72 | 17.42 | 35.28 |
| Deferred wait / 10104 | Yes | 300 | 24.60 | 17.74 | 32.31 |
| Shorter radius / 10105 | Yes | 210 | 22.70 | 15.33 | 27.41 |
| Radius repeat / 10106 | Yes | 300 | 22.53 | 15.38 | 26.41 |
| Radius repeat / 10107 | Yes | 210 | 22.46 | 14.75 | 25.87 |

The code-only comparison did **not** demonstrate increased frame rate. It also
was not an exact scene match: baseline hero position was (8791.1,11261.1),
candidate (8794.6,11255.8), and head direction changed. Launcher polling changes
were already used by both runs, so this does not measure that improvement.

Deferred waiting produced the clearest mean-cycle reduction in this session,
but was subsequently rolled back after the owner's severe-stall report. Candidate and
deferred-wait views were close (125–127 and 128 degrees). The explicit fence
fell from 4.29 ms to zero; `xrEndFrame` grew from 0.68 to 2.68 ms and
`xrWaitFrame` fell from 7.19 to 2.00 ms. This is improved overall pacing, not
7 ms of eliminated rendering work. Image copies still wait before allocator
reuse and shutdown.

The first radius comparison kept nearly the same view (128–129 degrees) and
reduced eye-pass time by 2.40 ms. During the repeats head direction changed to
154–163, then 118–155 degrees. Those repeats cannot establish a clean percentage
gain from radius alone. Fog coverage does not prove all distant models/shadows
are invisible; walk/turn and check silhouettes before calling this verified.

## What the worker counters found

Sequence 10103 covered 18 threads including input. Roughly 19,291 pipeline
binds/pair reached 17 render threads, but only 277 VRS pipeline-map lookups/pair
remained after the existing same-pipeline fast path and new generation cache.
It counted 1,368 guarded memory reads/pair. Only two memory writes/pair occurred
in this scene (~23.8 KB); none of those worker buckets reached a timing sample.
The reporter displays missing samples as `n/a`, never as evidence of free work.

The input tick's sampled inclusive wall time was 9.81 ms/pair, including waiting
and work. The transport lock still spans blocking XR/fence calls. This is a
useful follow-up target, but the number is not exclusive CPU time or a measured
saving available from lock removal. Worker/hook scopes overlap and nest; do
not sum their estimates into a frame cost.

## Candidate changes and validation (now rolled back)

- Generation-aware thread-local pipeline caches and native SRW callback locks.
- Guarded local copies instead of writes routed through wineserver; no page
  permission changes. Invalid, freed, read-only and crossing-page buffers fail
  without entering application exception handlers in the Proton test.
- Bounded per-instance portal classification reused within particle batches,
  retaining mixed portal/nonportal lanes and the verified return-portal math.
- Sparse routine CPU-time sampling; idle mouse cursor queries skipped.
- Optional UI tracing decided at startup, with no live callback-list mutation.
- Full launcher process scans every five seconds during play; known-game PID
  identity/exit checks still run every half second.
- Bounded per-thread hook/memory diagnostics with backward-compatible reports.

The DLL cross-build, host/Proton counter/cache/lock tests, Proton memory tests,
portal tests, five launcher tests and four report tests passed. An isolated
64-byte copy microbenchmark improved from 15.2 to 0.14 microseconds on one
thread. This does not imply an equivalent game frame-time saving.

Candidate SHA256:
`a3bc1aeacb1859144d160c3169347b4f8c6286234b518b6bc08885c7cfdd414e`.
Previous DLL:
`16e24f5564a822531682629a5753c0b5ef248ef48dc33f0fbe358e1e30ed15fc`.
Local ignored evidence: `build-frame/perf-*.log/.json/.csv`,
`build-frame/perf-comparison.json`, and
`build-frame/latest-perf-headless-deployment.json`. The deployment's ready and
backup directories retain both DLLs and settings. Replace DLLs only after
Save & Exit. Settings-only rollback is `defer_gpu_wait=0`, `model_radius=300`.

Shadow quality 2, transport lock separation, a dedicated XR frame thread,
shared inter-eye work, different eye image dimensions and 96/108 Hz remain
untested. Source defaults were not changed by the owner's live settings trial.

## Movement follow-up

The owner ran for three further 360-pair captures with the original candidate,
deferred waiting on and radius 210. These are separate moving scenes, not a
matched static A/B.

| Sequence | Mean pair ms | p95 ms | Maximum ms | Input stage over 4 ms |
| --- | ---: | ---: | ---: | ---: |
| 10108 | 22.94 | 24.88 | 197.56 | 4 |
| 10109 | 22.82 | 28.22 | 35.88 | 8 |
| 10110 | 23.45 | 32.22 | 36.54 | 8 |

The 20 input-stage spikes were typically 12–13 ms. CPU/GDI painting of the
1024-square interaction atlas still ran synchronously in that stage. A local
Proton test measured 10.427 ms per repaint with actual artwork and icons.
The new candidate paints on a bounded worker and uploads completed pixels on
the frame thread, with a fast RGBA row copy. No game pointers, D3D12 objects or
XR calls are passed to the worker. Changed skill/character/page contents cannot
be clicked using an obsolete image. Vitals and hover refreshes retain the wheel.

Host/Proton tests cover latest-only work, failures, shutdown/restart and stale
UI contents. Twelve worker-painted images exactly matched the synchronous
images with varying pages, hover and vitals. Installed after Save & Exit:
`d44762d4cc4a9b2cefad350a6ada3b6779b3c9bf83211be835e7b1430b28442f`.
Record: `build-frame/latest-perf-ui-deployment.json`. Subsequent moving captures
10111–10113 had **zero input stages over 4 ms in 1,080 pairs** (maximum 1.811 ms).
Two HUD refreshes measured background paint 10.12/10.28 ms and frame-thread
upload 1.27/1.16 ms. Mean pair times were 23.21, 23.62 and 22.46 ms; the routes
and views differ from the earlier runs, so no overall FPS gain is inferred.
Evidence: `build-frame/perf-running-ui-{1,2,3}.log/.json` and
`build-frame/perf-ui-comparison.json`. Headset wheel/wrist usability feedback
is pending. The owner subsequently reported severe global stalls/quality loss,
and this candidate was rolled back; the narrow UI result does not establish
overall smoothness.

The 198 ms pair included a 173 ms LevelTranslationLayer simulation tick;
other traversal ticks in the live log reached 208–753 ms. Their recorded
pipeline creations, measured room discovery and extra VR tiling were zero.
The remaining game-update cost is unresolved; native room/model activation
or loading is a follow-up hypothesis, not a demonstrated diagnosis. The
asynchronous atlas change does not address these larger stalls.

## Skeleton hook cost in the log

The pose hook (`vr/skeletons.cpp`) runs for every skeleton, every pose, on the
game's worker threads. Its cost can be read from a headset log without a
profiler:

- `Frame skeleton hook: ten seconds:` poses a second, ms a second across every
  helper, guarded reads a second and per pose (each read is a system call),
  the longest single pose, and the identity look-ups (model path read, rig
  learned, entity searched for) with their total time.
- `Frame skeleton hook: forgot N of M remembered skeletons at once` when a
  cache sweep drops 256 or more entries, or any to make room; one second later
  `in the 1.0 s after forgetting ...` gives the look-ups and the longest pose
  that followed. Compare their times with the `longest` field of
  `vrcam: a pair, ms:`.
- `Frame look-at:` and `Frame bodies:` keep their own `ms a second`; both are
  included in the hook total.

The remembered skeletons are aged (`steamvr/aged_cache.h`), a registry storage
is read as one block (`steamvr/ecs_storage.h`), and look-at and bodies share
one identity, buffer and placement read per pose call. These were built from a
code review; the gain has not been measured in a headset. The 2026-11-09 16:27
session before them logged look-at 6-14.6 and bodies 5-8.4 ms a second in
fights, with a 38-53 ms longest pair in every ten-second window.

### 2026-11-10: fewer guarded reads and less waiting on locks

Built from a count of the reads in the code; **the gain has not been measured in
a headset**. Compare the `Frame skeleton hook: ten seconds:` line (ms a second,
guarded reads a pose) of a session before and after, in town and in a fight.
Every read is still a guarded one; what is posed, when and how is unchanged.

- **A monster or townsperson near you** (head turned, body within reach): 11
  guarded calls a pose before (13 when the body was also bent), 8 now. The
  bodies take the pose look-at has read and turned instead of reading the buffer
  again, and a bend's write is the pose's one write (look-at writes only when
  nothing was bent). The entity's transform is found at the index it had last
  time, checked against the storage's packed list (`DenseHint` in
  `steamvr/ecs_storage.h`: 3 reads for 5).
- **What a skeleton is** is remembered once for look-at and bodies (they kept
  one cache each), read with their settings under one shared lock a pose. The
  model's path is read again only when the instance's name object, model or
  skeleton pointer changed, not every 250 / 500 ms; the entity is still checked
  that often.
- **The hero's pose** asked for the hero's transform 2 to 4 times (13 reads
  each, under the registry's exclusive lock) and read its matrix each time. It
  is now taken from the look-up the pose makes anyway.
- **The registry's lock** is taken shared by everything that only reads it
  (the hero's transform, the ceiling's entities, the shield and crossbow
  checks); exclusive only to find the storages or an entity again. A body's
  placement read no longer waits on them.
- **A bow drawn, a crossbow held**: every skeleton's pose read 3 to 4 fields of
  its own and took the bow rigs' lock exclusively. Now 1 read, and no lock for a
  skeleton this thread noted as not the bow in the last second.
- **`Frame room parts`** looked every skeleton's entity up for 300 ms after
  each `Frame room body` line (10 reads a pose, under the exclusive lock). That
  sampling is in developer builds only; the two lines remain.
## Draw and bind callbacks, November 10

The add-on's ReShade callbacks run for every draw and every pipeline bind on
the game's recording threads, about 11,000 of each per eye pass. Three changes
take work out of them; none changes what is drawn in VR:

- New full installs ship ReShade's Generic Depth add-on off (`[ADDON]
  DisabledAddons=Generic Depth` in the installed ReShade.ini). It watched every
  draw call for a depth buffer the VR picture does not read. Updates keep the
  player's ReShade.ini; `[render] reshade_depth=1` turns it back on.
- With Lower detail at edges off and Effects quality on Full, the foveation draw, bind, target and viewport
  callbacks return after one load (`steamvr/foveation_switch.h`). The log then
  says `Frame foveation: off; draws not counted` instead of counting draws.
  Switched on while playing, a command list is followed from its next reset.
- The light-bounds and menu-world bind callbacks compare the bound pipeline
  with the few they replace (`steamvr/pipeline_set.h`) before the device
  checks, the cache and any lock.

The gain is an estimate from reading the code, about 0.1 ms a pass on the draw
thread; it has not been measured, in a headset or otherwise.

## By turns: the mod's own GPU work after the scene, December 28

What the mod does on the GPU between the game's last draw and the headset: the
effect (fog, sky, marks), the kept copies, the eye not drawn. Each part below is
a commit of its own. The gains named are estimates from the pixels and bytes
saved; none has been measured. `[debug] lens_gpu=1` logs the parts these
change, `Frame lens GPU: ... scene/effects/prepare/copy+overlays` for the eye
drawn and `... turn/interface+copy/belt/elements` for the one that is not.

Always on since December 29; they were switches on VR Settings > Graphics >
Optimization before. By hand, `[render] fog_all_passes=1` (the smaller sizes of
the effect) and `turn_all_passes=1` (the turn after the grid, the empty
interface, four vertices a cell) run the code from before each, at once. The old
keys `fog_passes` and `turn_passes` are not read: they were saved as 0 wherever
the settings were.

### Smaller sizes of the effect

The headset logs show the sky's size of `D2R_DepthFog.fx` (Mask) outdoors, and
Lean elsewhere. Both draw passes that change nothing in ordinary play, and
ReShade copies the whole picture for the pass after each one that writes it:
five copies a frame.

- The four passes that find the game's interface in the picture are for a picture
  with the interface in it. By turns the interface is taken out before the
  effect and laid back after it, so there is nothing to find. They are left out
  then (`SizeFor(uses, interfaceOut)`), and `HudMaskOn` tells the fog pass not to
  read the old mask.
- The frame stamp is read by FlatVR alone. It is not drawn while this plugin
  draws for the headset itself.
- `Bare` (11 passes, one copy) draws the fog, the sky and the lights. `Marks`
  (13 passes, two copies) adds the outline pass: outlines, circles, beams.
  Immunity sprites, Teleport's arc and the shader ceiling still take Lean (25).

A mark that begins without a wish known a frame before (campfire sparks, snow)
starts one frame later. The shaders themselves are the same; only which passes
run changes. The log line `Frame effects: optional passes on: ...` names the
size: 11 passes in a quiet place, 13 with an outline.

### The turn after this eye's own grid

The eye not drawn was read twice for nearly every pixel: turned whole, then
covered by its own grid moved with the depth. Each read is Catmull-Rom, nine
texture reads. The grid now goes first and the turn fills what it left, by a
depth test (`restPipeline`): the void, and the edge the move uncovers. The
pixels are the same ones as before. Without a depth of its own that frame, or
without the pipeline, the turn goes first and whole as it did.

`turn-warp-test --lens-benchmark` times exactly this pair of passes at 1536.

### The interface layer where it is empty

The interface is laid over both eyes every frame, a pass over the whole picture
from a 16-bit float layer, nine reads a pixel. Nearly all of it is empty. The
four texels round the point are read first now; where they are the same, that is
the answer (the sharp read never leaves the range of those four), and where they
are empty nothing is blended. Text and icons read as before.

### Four vertices a cell

Each cell of the two grids was six vertices, and in the drawn eye's grid each
vertex reads the depth in five places for its whole cell. A cell is four
vertices now, with an index buffer of one row that every row of the grid reuses
(an instance is a row). A third of the vertex work goes; the triangles and what
each vertex computes are the same. The cells stay separate: neighbours do not
share vertices, for a cell across an edge is drawn as two layers.

Looked at and left: a compute pass that works out each cell once (another
target, a barrier and a wait before the draw, for what the vertices read in one
gather each), and drawing the second layer only where a cell has an edge (needs
that pass and an indirect draw).

`turn-warp-test --lens-benchmark` covers this eye's own grid.

With `turn_all_passes=1` the old passes run from pipelines of their own.
`turn-warp-test` runs every check both ways and compares the two pictures;
`--lens-benchmark` prints both.

### Shadow reuse, taken out

Keeping the sun's shadow map for one frame more in By turns never happened in the
measured builds: the two eyes never asked for the same casters. A version that
would have reused it was written and taken out before it ran. It leaves out one of
the game's own draws after its casters were collected, and shows a map drawn in an
earlier frame. What the game does with those casters, and whether it made the map
anew in between, the mod cannot see, so a crash could not be ruled out.
(`shadows_once` is another thing: there the second eye collects nothing either.)

## At the game's cull step, December 28

Estimates from the code; none has been measured.

### The corner planes before the game's box test

With Culling optimization on, `LensBoxHook` stands on the box test of the game's
cull jobs. The game's test is eight corners times a matrix, ours four planes. A
box is kept only when both keep it, so the order is free, and the planes are
asked first (a switch of its own, Faster checks, until December 29): what lies
behind the eye or past a rounded corner never reaches the game's test. `LensPlanes::Outside` works two planes at a time in
SSE2, which every x64 processor has, in the same order as the plain loop, so it
gives the same answer to the last bit (`cull-volume-test` compares them). It is
for PCs the processor limits. `cull-volume-test --benchmark` times both orders
without the game.

The hook on the box test goes in with the patches of the first world frame, when
Culling optimization is on then, and never later: cull jobs run
it on many threads, and whether D2RLoader's hook minds a thread that is inside it
cannot be seen from here. Turned on later, it waits for the next start of the
game and VR Settings says so (`gamepatches::CullingNeedsRestart`). Off passes every
call through.

### Small objects, taken out

A switch that left out objects of a few pixels at the same test (December 28)
showed no gain in the headset on December 29, and far items and arrows went
missing. It was taken out the same day; its key `small_objects` is not read.

### Comparing the switches

Stand still at one place, One by turns, and change one row at a time: Off, On,
Off again. The log names the values at each change (`Optimization page: ...`).
Give each about 30 seconds, for the ten-second lines to belong to one state.

| Row | What to read |
| --- | --- |
| `fog_all_passes` (ini) | `[debug] lens_gpu=1`: `effects`; `Frame effects:` names the passes |
| `turn_all_passes` (ini) | `[debug] lens_gpu=1`: `turn` and `interface+copy`; `turn-warp-test --lens-benchmark` |
| `culling_optimization` | the page's CPU time and `scene`; `[debug] lens_counts=1` for the count, then 0 |

## Particles outside the view, December 28

Looked into, not built.

- The game calls its box test from one place, its own objects' cull jobs
  (`BoxCaller`). Whether particles have a cull of their own is not known.
  PopcornFX keeps exact bounds for each group of particles it draws together
  and lets the game refuse a group by them while it collects draws (`LateCull`;
  its Unreal plugin does so). Only the game's code tells whether D2R does.
- The mod knows each emitter's origin, not its size, and one group can hold
  several emitters' particles. An origin outside the view says nothing sure.
- `effect.isRenderingEnabled`, which hides the auras, is the wrong switch for
  it: PopcornFX ties it to every renderer of an effect, lights too, so a torch
  behind the player would stop lighting the wall in front.
- The simulation must go on. A paused emitter freezes, and carries on from there
  when seen again; a cast or a hit that should have ended goes on late, and the
  game listens for effects ending (`effect_listener_guard`). Emitters are also
  simulated in groups, so there is little to skip for one.

To tell whether the game culls them already: stand by many effects, take a
`draw_sampler` capture with `draw_sampler_tasks=Popcorn CollectDrawCalls` facing
them and another facing away. Far less time facing away means it does. If not,
the place for it is that group test, with the lens planes, for the eye alone.

## Sky pictures in graphics memory, December 28

`[render] sky_memory`, Off by default, VR Settings > Graphics > Optimization >
More optimizations > Unload unused skies. It saves graphics memory and nothing else. Sizes are worked out
from the textures' declared sizes; nothing here has been measured.

ReShade loads every texture with a file when it builds the effect, and keeps it:

| Pictures | Graphics memory |
| --- | --- |
| Six skies (five acts and act 5's snow), day and night, band and cap | 192 MB |
| The menu's acts 2 to 5, with their smaller levels | 171 MB |
| The campfire's panorama, with its smaller levels | 171 MB |

With the switch on, the effect is built with `D2R_SKY_MEMORY` 1. Its sky textures
have a semantic and no file, and `vr/sky_memory.cpp` puts the pictures there.
`vr/sky_plan.h` says which:

- In a game, caves too: the act's four pictures, 32 MB; act 5 and its snow
  together, 64 MB. No panorama.
- In the menus: every panorama and act 1's sky, about 373 MB, so that going
  through the menu's acts loads nothing.
- On a loading screen, or in an area of no known act: what was there.

One thread below normal priority reads the files, one group after another, and
copies them to the card on a copy queue of its own. The game's queue does not
wait for that. The pictures before stay until the new ones are on the card, and
all four of an act change places together between two frames. Freed ones are kept
for 16 presents more, and then until the card has nothing left to do. A picture
that cannot be loaded, for want of memory too, is not tried again there: the last
sky or the one the shader draws stays. While ReShade builds effects nothing is
changed.

What is left to see:

- A change of act: the last act's sky for as long as the loading takes, most of
  it behind the loading screen. ReShade waits for the card once at the change,
  about a frame.
- Back in the menu, and at the first start: the last act's sky, or the one the
  shader draws, until the panorama is there. The campfire's picture is the
  largest.
- The switch itself: ReShade builds the effect again on the render thread. On
  the 4 GB laptop a build took 50 to 60 seconds. ReShade keeps what it built, so
  going back and forth is quicker after the first time.

To compare: Diagnostics > Show advanced stats > Graphics memory, at one place in
a game, Off and On, a few seconds after the sky is there. The log says what is on
the card at each change: `vrcam: sky memory: act 2 loaded in ... ms; ... MB of
pictures on the card`. On a card over its budget Windows may already have moved
unused pictures out, so the number can fall by less there.

### Ceiling pictures and full-size copies under the same switch

What else the mod kept after an area was left, and what the switch does now:

| Kept | Graphics memory | With Unload unused skies On |
| --- | --- | --- |
| Eight pictures for the ceilings the shader draws | 43 MB | One, 5 MB, and only where the shader draws the ceiling. By default the game draws them, so none |
| Two eye-sized copies for the death screen and boss kills | 4 bytes a pixel: about 50 MB for two eyes of 2500 x 2600 | Freed 30 s after their last use |

The game-drawn ceilings (15 kinds, about 4 MB of textures each) stay loaded until
the game is left, with the switch too. Letting one go in the middle of a game
could free something the game still uses, and nothing in the code rules that out.

What is left to see: where the shader draws the ceiling, its own plain stone
shows until the picture is loaded.

The log names each: `ceiling picture ... loaded`,
`Frame memory saver: ... freed`.

## Interface optimization, December 31

`[render] interface_optimization`, Off by default, VR Settings > Graphics >
Optimization > More optimizations > Draw sky and labels faster. One switch for two savings, one in each stereo mode. It applies
while playing. Off runs the code from before. Nothing here has been measured.

One by turns:

- The game's interface was copied whole out of its layer for the effect, and then
  whole again for the eye's next turn (8 bytes a pixel, 50 MB at 2560 x 2560).
  Now each eye's first copy has a texture of its own (`hud::PairInterface`) and
  stays there until that eye is drawn again, so the second copy is left out
  (`HoldLayer`). The effect has both textures bound and a uniform says which one
  to read: ReShade waits for the card whenever a binding changes.
- The card counts whether laying the interface over the drawn eye changed any
  pixel. If it did not, nothing is laid over that eye when it is turned, which
  also saves the turn's extra target and its copy. The answer is read after that
  eye's work is done. Until then the interface counts as not empty.

The first copy stays, also when the interface is empty: whether it is can only be
told by reading it.

Both eyes: with the added sky the effect ran its Mask size, 29 passes and five
picture copies an eye. Four of the passes compare pictures to find the interface
in the bottom 30%. The effect already has the game's own layer for the fog
(`UiMaskOn`), which is exact, so the sky uses it too and the size falls to Bare,
11 passes and one copy, or Marks. Where the layer is missing, in menus for
example, Mask runs as before. With the fog off the layer is now copied for the
sky alone.

It needs the shaders of setup generation 10. With older ones the by turns copy
stays as it was.

To compare: stand still, Off, On, Off, 30 seconds each, with `[debug] lens_gpu=1`.
By turns read `prepare`, `copy+overlays` and `interface+copy`; with both eyes
`effects`. `Frame effects: optional passes on:` names the passes an eye.
Look at labels while turning the head, chat, and text against the sky.

## Old areas in graphics memory, December 31

`[render] area_unload`, Off by default, VR Settings > Graphics > Optimization >
More optimizations > Unload old areas. Experimental: not built, run or measured yet.

The game takes an area's objects out when it is left. Whether their textures and
models go too is the game's decision, and it asks Windows for its graphics memory
limit (`IDXGIAdapter3::QueryVideoMemoryInfo`) all the time. Two observations say
that it goes by the answer; neither is proof:

- A test build on the 4 GB laptop that answered 8 GB: 5.0 to 5.3 GB in use,
  against 3.2 to 4.4 GB in other runs with the real 3.1 GB.
- natpoh/diablo2-vr-port, notes in `vr/diag/budget_asks.cpp`: on a 4 GB card the
  slow first minute in town ended when the limit fell.

Against it: with the real 3.09 GB the game was once at 4.41 GB, so it does not
keep to the limit strictly.

With the switch on (`vr/area_memory.cpp`, the times and sizes in `vr/area_trim.h`):

- 3 s after the biome changed, if at least 80% of the limit is in use, the game is
  told a quarter less than the smaller of the limit and what is in use, never
  below 1 GB. 5 s later it is told the real limit again.
- Below 80% nothing is told. Areas of one biome, such as a cave's levels, share
  their textures and count as no change.
- Another change of area lifts the lower limit at once, so an area never starts
  loading under it. If the presents stop, it ends after 10 s.
- Only that one answer is changed. The game frees its own resources by its own
  rules; the mod frees nothing of the game's.

What can be seen: textures blurry for some seconds, and a slower way back.

The log, for each change of area:

```
vrcam: old locations: act1_... to act1_..., 3.40 of 3.08 GB in use: the game is told 2.31 GB for 5 s
vrcam: old locations: 2.90 GB in use after it, 3.40 before (-512 MB); the lower limit was read 900 times
vrcam: old locations: 3.00 of 3.08 GB in use 20 s later (-410 MB)
```

(The numbers are an example.) Read many times and no less in use: the game does
not free anything this way, and the switch should go. Read 0 times: the game did
not ask, and the same holds.
