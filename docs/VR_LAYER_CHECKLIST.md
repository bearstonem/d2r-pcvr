# OpenXR layer allocation and regression checks

**Before adding a visible feature, document its worst-case quad count, source rectangles, simultaneous overlays and fallback.** A new quad can displace an existing control even if the frame has fewer than 16 visible layers. Include a before/after allocation for the busiest affected frame in the PR.

This guide covers the steady-slot path for the ally HP implementation. The examples describe specific inputs, not every possible combination of active features or runtime behavior. The implementation lives in [transport.cpp](../steamvr/transport.cpp) (`motionQuad`, `PlaceInSlots`, `CopySlots`) and [layer_slots.h](../steamvr/layer_slots.h) (`ClassFor`, `Assign`, `Places`). See also [the Steam Frame flashing constraint](../CONTRIBUTING.md#panels-in-the-headset-one-size-per-place-the-steam-frame-flash).

## Which feature wins?

There are three decisions per frame. Trace them separately when something disappears.

1. **Admission.** Can the producer append a layer before the list fills? Earlier requests generally win. A rejected request never reaches the allocator.
2. **Placement.** Can an admitted layer get a compatible destination? On the steady path, size class and dedicated reservations take priority. Within a class, the first eligible entry in the assembled list wins. Ally overhead bars are assigned last.
3. **Occlusion.** Which submitted picture draws on top? Higher fixed indices draw over lower ones. A picture may be present but covered. A fallback to a larger cell can move it behind another panel.

### 1. Admission order in transport.cpp

The runtime supplies `maxLayerCount`. The plugin caps the working list at 32 and defaults to 16. The ordinary SteamVR case below assumes 16, including **one stereo projection**. Wine's mixed-layer padding path can reserve one entry and skips steady placement. The steady allocator uses at most 16 places even if the runtime advertises more.

Read this table from top to bottom. These are conditional producers, so the rows describe code order across modes. Some combinations cannot appear together.

| Order | Requests in order of admission | Constraints |
| --- | --- | --- |
| 1 | World projection, palette or menu map, held bottles, belt labels, wrist or critical vitals | Opaque menu paths can omit the world. The wheel suppresses wrist vitals. |
| 2 | Wrist map, compass strip, marker, location, companion or buff row, wrist ally HP panel | Navigation budgets two compass quads plus a map if available. Location gets room before companion status, which gets room before wrist HP. Portraits and individual wrist HP each use one quad for the whole roster. |
| 3 | Right and left skill cues, sewer hint, notice, arrow guides, nock, bow path and endpoint | The bow path comes after the bow guides. |
| 4 | Campfire pointer, leather and native menu surfaces, caption, menu controls and HUD, keyboard, VR Settings, collection, glyph and pointer | Check the active mode. For example, the caption uses a second crop of the native UI. |
| 5 | Blood visor, guard strain, Arcane Decay | Each needs remaining capacity. These are inserted below the HUD after admission. The visor can lose to earlier requests even though it draws near the world. |
| 6 | Detached map, chat group, game message panel, grab hint | The map is moved back to its visual anchor. Chat checks the required group size. The message panel is one C picture (512 × 340), asked for last of its class: with the vitals and the compass up it goes to a free D or the spare map place, and is left out while those are taken. The hint uses up to six quads and sheds border strips first. |
| 7 | Up to two directional hit glows | After cinematic filtering, before overhead allies. Earlier requests can exhaust capacity. |
| 8 | Up to eight overhead ally bars | Pointed ally first, then in-view allies, then out-of-view allies, with distance breaking ties. Only the first two drawn are candidates for detail. Wrist overlap can force compact strips earlier. |

Two details matter when tracing a live frame.

- Blood, strain and decay each insert immediately after the world. When all three are admitted, the assembled list starts with world, decay (C), strain (B), blood (D). Decay therefore gets a C before vitals or compass. The fixed-slot pass still assigns D before C. The wheel suppresses the visor, avoiding a collision for the only D place.
- Wrist sorting is independent of overhead priority. The roster orders mercenary, players, major pets, then other pets, breaking ties by pet type and unit ID. An overhead strip that still overlaps the wrist after shrinking is skipped before allocation, even for the pointed ally.

Keep `firstHit`, `firstAlly` and `allyTail` consistent when changing this sequence. The tail after `firstHit` is optional for logging. Only the ally tail gets the special last-pass allocation. Hit glows compete as regular A pictures. Cinematics explicitly filter the assembled list before the hit and ally passes.

### 2. Fixed places and fallback order

| Index | Kind | Destination or role |
| --- | --- | --- |
| 0 | Eye | Projection or supported eye-backed cinema surface |
| 1 | D | 1280 Ă— 1024, e.g. blood visor or settings canvas |
| 2 | Hide | Leather background, below native UI |
| 3 | Ui | Native menu |
| 4â€“5 | Map | Native maps, then campfire caption. Only 5 can be borrowed for a 512 Ă— 512 atlas copy. |
| 6â€“7 | C | 512 Ă— 512, e.g. compass, vitals, detailed ally label |
| 8â€“10 | B | 256 Ă— 256, e.g. location and wrist roster |
| 11â€“14 | A | 128 Ă— 128, e.g. hit glow or compact ally strip |
| 15 | Flex | 768 Ă— 864, reserved for folded wrist status when present, otherwise available to A |

`ClassFor` uses both pixel dimensions of the source crop. World-space width and transparency do not affect classification. A 512 Ă— 96 strip needs C. A 768 Ă— 864 ordinary crop needs D. Flex requires explicit handling. Unsupported sources and oversized crops become `None`.

With all 16 places, valid static/shared atlases and both compass pieces on the static chain, the marker is copied into the strip. The companion/status quad gets Flex first if present. **The marker already consumed admission capacity.** Folding it does not reopen the submission list. With fewer places the list is truncated from the high end, so Flex disappears first.

After Flex, `Assign` handles Eye, D, Hide, Ui, Map, Caption, C, B, A in that order. The first free destination in each sequence wins.

| Request | Search sequence |
| --- | --- |
| D | D only |
| C | C â†’ D â†’ spare map 5 |
| B | B â†’ C â†’ D â†’ spare map 5 |
| A | A â†’ Flex â†’ B â†’ C â†’ D â†’ spare map 5 |
| Detailed overhead ally, after all ordinary requests | C â†’ spare map 5 â†’ D, then the compact sequence |
| Compact overhead ally | A â†’ Flex â†’ B â†’ C â†’ spare map 5 â†’ D |

An unplaced entry receives `-1` for that frame. A detailed ally that lands in a narrow cell uses the same unit's prepainted 128 Ă— 14 strip instead of the 380 Ă— 60 label. No general downscaling occurs. Hide and Ui cannot absorb overflow. The first map place cannot absorb ordinary atlas copies.

### 3. Worked example with the wrist raised

Assume 16 places, valid compass folding, eight eligible allies, no wrist overlap, no other producers. Include the world, critical vitals, wrist map, compass and marker, location, a visible buff row, wrist HP and blood. These are **nine admission requests**. After folding, the world uses 0, blood 1, map 4, vitals and compass 6â€“7, location and HP 8â€“9, buffs 15.

| Additional requests | Allies admitted at most | Overhead bars placed | Reason |
| --- | ---: | ---: | --- |
| None | 7 | 6 | One detailed in 5, four compact in 11â€“14, one compact in 10 |
| Two visible hit glows | 5 | 4 | Hits take 11â€“12. Allies get 5, 13, 14 and 10. |
| Two hit glows and detached map | 4 | 3 | Both map places are occupied. All three bars are compact in 13, 14 and 10. |
| Two hit glows, guard strain and Arcane Decay, no detached map | 3 | 2 | Decay takes C, pushing the third C into 5. Strain fills the remaining B capacity. Hits use 11–12. Only compact strips 13–14 remain. |

These are allocator expectations for the listed inputs. The existing combat fixture in `layer_slots_test.cpp` passes four allies directly to `Assign` after folding. It also places two. The live admission pass above counts the marker before folding, so only three reach placement. Missing buffs, stale unit data, different active effects or another belt quad change the outcome. **Zero overhead bars is valid when no compatible places remain.**

## Adding a feature

- Prefer painting into an existing panel if pose, lifetime and ordering match. Two quads reading one atlas still consume two entries.
- Define the region in [panel_atlas.h](../steamvr/panel_atlas.h). Check the largest crop in every state, including hover, expanded text and localization. Use a supported chain and keep the destination rectangle stable.
- Specify which existing feature may yield. For optional content, check both admission and placement. Appending a large D quad late can still displace a smaller picture that needs D as fallback. Never append unrelated content inside the ally tail.
- Preserve the fixed cells, margins and same-size stand-ins. SteamVR 2.19 can flash on Steam Frame when it recreates a shared texture after an index changes size. A stand-in count is not a count of interchangeable free cells.
- For cached copies, verify source, revision, crop and destination per acquired image. Repaint on content changes and clear exposed margins. Check both hover directions and the first frame after closing.
- If steady placement fails, inspect the separate `composition::StablePlaces` fallback. Its behavior differs from `Assign`. Use `[render] steady_places=0` only for an A/B diagnosis.

## Regression matrix

Run `ctest --test-dir <build-dir> --output-on-failure -R "layer-slots-test|panel-atlas-test|frame-generation-test"`. Review [layer_slots_test.cpp](../steamvr/layer_slots_test.cpp) and add a fixture for the actual new combination. Assert exact indices and rejected identities, since the total count can stay constant while the wrong picture disappears.

| Allocator input | Expected result |
| --- | --- |
| Eight B requests at 16 places | 8, 9, 10, 6, 7, 1, 5, then -1. Empty A places cannot help. |
| Eye, Ui, Caption, Map | 0, 3, 5, 4. Map wins even though Caption arrived first. |
| Eye and two D requests | First D gets 1, second is omitted. Check mode gating before adding another full-screen effect. |
| Two A requests at 12 places | 11 then 8. No Flex. |
| Two maps, D, two C, three B, Flex, five A and an eye, then one ally label | The fifth A already fails without the ally. Adding the ally leaves all 15 prior assignments unchanged and rejects the label. |
| Proposed integration check for the worked examples above | Assert the pointed unit survives first, hits retain their places and the detailed-to-compact fallback keeps the same unit ID. |

| Headset check | Pass condition |
| --- | --- |
| Raise wrist at low HP with active buffs and a large summon group. Take hits from two directions. | Check compass marker, status, roster and visor separately. Hits precede overhead bars when eligible. Compare with the same scene without allies. |
| Turn head, switch pointed allies and move the wrist across labels. | Priority changes without a group-wide blank frame. Compact strips stay attached to the correct ally. |
| Pull out the map, use belt labels, switch skills and draw a bow in separate runs. | Compare each control against the base branch under the same load. Record which request yields at saturation. |
| Open settings at low HP, hover repeatedly between pages, close leather menus and return to character creation. | No stale crop, flash or one-frame rectangle. Leather stays behind native UI. Class caption remains visible. |
| Repeat affected transitions with frame generation off and on where supported. | Check both eyes and record runtime, mode and whether steady placement succeeded. |

## Diagnosing a missing panel

In `d2r-vr-frame.log`, search for `Frame layers: N pictures left out`. This aggregates placement failures over ten seconds. It excludes the folded marker and unplaced optional hit/ally entries. Admission failures never reach this counter. For a missing picture, inspect producer eligibility, `count` versus `contentLimit`, then `kinds[i]`, `placeOf[i]` and the final draw index in that order.

The plugin infers remakes from changes in submitted sizes. It does not measure SteamVR allocations directly. Check `Frame layers: ten seconds: N copies made or remade by SteamVR` after warm-up. Expect zero during steady play. A menu transition can remake the eye place once. Correlate repeated changes with `Created shared texture 'Scene resize` in `xrclient_D2RLoader.txt`. A clean resize log does not rule out stale atlas contents or occlusion.
