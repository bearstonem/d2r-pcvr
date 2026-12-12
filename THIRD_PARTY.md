# Provenance and third-party notices

D2R PCVR is an independently developed mod that adds VR support and motion
interactions on top of the original Diablo II: Resurrected. It is not a
standalone game. You must purchase and install your own legitimate copy of
the game; this Windows preview supports the Steam edition and experimental
Battle.net installations.

No Blizzard game executables, models, textures, audio or other game assets
are distributed in this repository, graphical installer or release ZIP. Required native artwork
and potion models are read from the user's own installation into local
caches, which must not be redistributed. The mod includes licensed
open-source components and retains their notices below.

This adaptation starts from [natpoh/diablo2-vr-port](https://github.com/natpoh/diablo2-vr-port)
at `10cfb0a2a9080184101794d3ac8c238c35717967`, under the retained [MIT license](NOTICE),
copyright 2026 BodyWalkVR. Existing source, original generated sky art, and
attribution remain. BodyWalk and FlatVR are separate upstream products; this
native OpenXR preview does not distribute them or use them as runtime dependencies.
The original user reference, `emmericp/D2R-3D`, is a separate checkout.

The private scene-depth channel and D3D12 event filter in
`steamvr/scene_depth.*`, `vr/game_device_only.h`, `reshade/D2R_DepthFog.fx`
and the feature headers `reshade/D2R_*.fxh` (the code of that effect, split one file per feature)
adapt further work from `natpoh/diablo2-vr-port` at
`4b6284c0766c089139693a504333b9a19201cdd2` (MIT, copyright 2026 BodyWalkVR).
The native OpenXR adaptation uses current-eye color/depth bindings, tracked
resource states and device lifetimes to keep square shadow maps out of fog/sky
sampling.

The stereo replay in `vr/stereo_replay.*`, `vr/ecl_hook.*`,
`steamvr/replay_camera.h`, `steamvr/replay_groups.h` and `steamvr/replay_pause.h`
adapts upstream's
"one pass, two pictures" renderer (`camfix` and `replay` in `vr/vrcam.cpp`,
`vr/ecl_hook.*`, `vr/replay_groups.h`, `vr/replay_pause.h`) at
`8bd1d3bc7f9f8a7d5fc2f49d250d57988ec6256e` (MIT, copyright 2026 BodyWalkVR).
Upstream's DLSS predication, held queue signals, stall guard and stack dump
are not included. Replay is no longer a Stereo rendering choice (removed in
v0.3.24); the adapted code remains in the tree.

Native renderer/entity pool growth, its allocator checks, signatures and snapshot
test are adapted from Sergious / BodyWalkVR
[`natpoh/diablo2-vr-port`](https://github.com/natpoh/diablo2-vr-port) at
`47a258c971c6a3be030769acba39764fcc1f6067` (MIT, copyright 2026 BodyWalkVR).
Game snapshots used for optional local allocator tests are not distributed.

The game-drawn dungeon ceiling is adapted, with its author's permission, from
Sergious / BodyWalkVR's
[`natpoh/diablo2-vr-port`](https://github.com/natpoh/diablo2-vr-port) at
`91cb1e85466c730652eecb665f5355e92b56d1dc` (MIT, copyright 2026 natpoh): the
ceiling's tables and measures (`shared/game_ceiling.h`, `shared/ceiling_measures.h`),
its placing and letting go in the game (`vr/engine_units.*`, `vr/engine_held_units.h`,
the hook-vouch and TypeSeqModel entries in `cleanroom/sigscan/`), its tests
(`steamvr/game_ceiling_test.cpp`) and the installer's slab maker, ported to Python
(`steamvr/granny_write.py`, `steamvr/prepare_game_ceiling.py`). The source's own
Granny remesher and pybg3's BitKnit2 decoder (MIT, copyright 2024 Mackenzie Straight)
are kept in `third_party/natpoh_ceiling/` with their licenses for a test that checks
the port writes the same bytes; neither is built into the mod. The slab's models and
units are made by Setup from the player's own game files and are never distributed.

| Component | Source / version | Notice |
|---|---|---|
| MinHook (compiled into plugin) | Vendored `third_party/minhook` | `third_party/minhook/LICENSE.txt`, BSD 2-clause |
| ReShade SDK headers | Vendored `external/reshade` | `external/reshade/LICENSE.md`, BSD 3-clause |
| D2RLoader Plugin SDK headers | [D2RLoader/PluginSDK](https://github.com/D2RLoader/PluginSDK), `03a5af9e0feb3f95f95e148e330e01f6635950df` | `steamvr/licenses/D2RLoader-PluginSDK-MIT.txt` |
| OpenXR headers and Windows loader | [KhronosGroup/OpenXR-SDK](https://github.com/KhronosGroup/OpenXR-SDK), 1.1.62, `57af7fc61f9f2d492580cb28aab6d0ea59d8d417` | `steamvr/licenses/OpenXR-Apache-2.0.txt`, `OpenXR-MIT.txt` |
| JsonCpp (compiled into OpenXR loader) | OpenXR SDK's vendored JsonCpp | `steamvr/licenses/JsonCpp.txt`, public domain / MIT |
| Box3D physics (compiled into plugin; dropped empty bottles) | [erincatto/box3d](https://github.com/erincatto/box3d), 0.1.0, `8441b4a06d6d09dcfb0b0f704df4d847d1437b92`, unmodified | `steamvr/licenses/Box3D-MIT.txt`, MIT, copyright 2026 Erin Catto |
| MinGW runtime and GCC runtime libraries | MinGW-w64 / GCC 13, static linkage | `steamvr/licenses/MinGW-copyright.txt`, `GCC-runtime-copyright.txt`, `GPL-3.0.txt`; GCC Runtime Library Exception applies |
| Cinzel font (embedded in plugin; VR Settings titles) | [google/fonts](https://github.com/google/fonts/tree/e7db6ca603fd4862010383ff17ffd6cc4ffac1c0/ofl/cinzel) `ofl/cinzel/Cinzel[wght].ttf` at `e7db6ca603fd4862010383ff17ffd6cc4ffac1c0`, unmodified, stored as `steamvr/assets/menu/fonts/Cinzel-wght.ttf` | `steamvr/licenses/Cinzel-OFL.txt`, SIL Open Font License 1.1, copyright 2020 The Cinzel Project Authors |
| Alegreya Sans Medium and Bold fonts (embedded in plugin; VR Settings text) | [google/fonts](https://github.com/google/fonts/tree/e7db6ca603fd4862010383ff17ffd6cc4ffac1c0/ofl/alegreyasans) `ofl/alegreyasans/AlegreyaSans-Medium.ttf` and `AlegreyaSans-Bold.ttf` at `e7db6ca603fd4862010383ff17ffd6cc4ffac1c0`, unmodified | `steamvr/licenses/AlegreyaSans-OFL.txt`, SIL Open Font License 1.1, copyright 2013 The Alegreya Sans Project Authors |
| Native Windows C++/compiler runtime | LLVM-MinGW 20260616, Clang 22.1.8, static libc++/compiler-rt and winpthreads | `steamvr/licenses/LLVM-Apache-2.0-with-exceptions.txt`, `LLVM-MinGW-runtime.txt`, `winpthreads-MIT.txt` |

OpenXR loader copyright holders include The Khronos Group Inc. (2017–2026),
Valve Corporation (2017–2019) and LunarG, Inc. (2017–2019), with additional
per-file notices in the linked SDK. The Windows build wrapper adjusts build
flags for MinGW; the loader's source is otherwise unchanged. D3D12 VRS enum and
interface compatibility declarations follow Microsoft's
[DirectX-Headers](https://github.com/microsoft/DirectX-Headers) API definitions.

The installer downloads **D2RLoader 1.4.1-beta** from its [GitHub release](https://github.com/D2RLoader/D2RLoader/releases/tag/v1.4.1-beta) ([d2rloader.net](https://d2rloader.net/))
and **ReShade 6.8.0 with full add-on support** from [reshade.me](https://reshade.me/).
These binaries are not bundled in the release ZIP. The original dependency
licenses and terms govern them. Pinned archive checksums are in `steamvr/install.py`.

On native Windows the installer also downloads **OFXR Bridge 0.4.0 (build v1185)**
by tig3rmast3r, an experimental OpenXR API layer for frame generation, from its
[GitHub release](https://github.com/tig3rmast3r/OFXR-Bridge/releases/tag/v0.4.0).
Source: [tig3rmast3r/OFXR-Bridge](https://github.com/tig3rmast3r/OFXR-Bridge),
release commit `665fcf4a8302d94ca6c95b14d3f9b217399d0413`. OFXR Bridge is
licensed under GPL-3.0-or-later (0.2.1 and earlier were LGPL-3.0-or-later); it
links AMD FidelityFX Optical Flow (MIT) and uses NVIDIA's Optical Flow SDK
headers. Its release's layer folder also carries AMD FidelityFX frame generation
and NVIDIA DLSS frame generation (`nvngx_dlssg.dll`, under NVIDIA's DLSS license)
for its other routes. Setup installs that folder unmodified, with its `LICENSE`,
`THIRD_PARTY.md` and `licenses/`, in `mods/D2R-PCVR/d2rloader/plugins/ofxr`, plus a
layer manifest and settings file that Setup writes; its tray program, 32-bit
layer and RIFE tools are not installed, and nothing else is downloaded for it.
The mod loads the layer only while VR Settings > Graphics > Frames > Frame
generation is on, and writes the layer's own settings to `plugins/ofxr/profile`.
It is not bundled in the release ZIP, and its archive checksum is pinned in
`steamvr/install.py`. If the download fails, frame generation is unavailable and
the rest of the mod installs.

The portable ZIP setup downloads the official **CPython 3.12.10 x64 embeddable
package** from [python.org](https://www.python.org/downloads/release/python-31210/)
into the extracted mod folder. It checks the archive's SHA-256 and the interpreter's
Python Software Foundation signature. Python is not bundled in the release ZIP;
its license is retained in the downloaded package. The graphical Setup EXE
bundles that same verified runtime and its license in `.runtime/python/LICENSE.txt`.
This private runtime does not replace the user's system Python. Its checksum is
in `steamvr/setup_windows.ps1` and `installer/stage_native_installer.py`.

The graphical installer is built with [Inno Setup](https://jrsoftware.org/),
Copyright (C) 1997–2026 Jordan Russell; portions Copyright (C) 2000–2026 Martijn
Laan. Its unmodified installer engine retains its copyright and About-box notices.
The build uses Inno Setup 7.1.0; its license is retained in
[`steamvr/licenses/Inno-Setup.txt`](steamvr/licenses/Inno-Setup.txt).

On Linux the installer also downloads Microsoft's
[Windows SDK for C++ 10.0.26100.9169](https://www.nuget.org/packages/Microsoft.Windows.SDK.CPP/10.0.26100.9169)
and extracts `c/Redist/D3D/x64/d3dcompiler_47.dll` for mod-local shader compilation.
Neither the SDK package nor its compiler is bundled in this repository or release.
Microsoft's [Windows SDK license](https://aka.ms/WinSDKLicenseURL) applies.

The campfire's mountain panorama `reshade/sky/D2R_Campfire_Pano.png` was put together
by contributor Kudlatytrue from three photographs under the
[Unsplash License](https://unsplash.com/license), recoloured, cut and joined with
drawn clouds:

- [Snow covered mountain during daytime](https://unsplash.com/photos/snow-covered-mountain-during-daytime-W4o1oWx0k0g)
  by Denis Linine (Titlis, Switzerland)
- [A view of a snowy mountain range from a ski lift](https://unsplash.com/photos/a-view-of-a-snowy-mountain-range-from-a-ski-lift-uJixBsWq3sU)
  by ENDERjuh (Sochi, Russia)
- [A mountain range covered in snow under a blue sky](https://unsplash.com/photos/a-mountain-range-covered-in-snow-under-a-blue-sky-wck7qMmJk1s)
  by fabio Spano (Rocher de Naye, Switzerland)

The visor blood splatters in `steamvr/assets/blood-splatters.png` are eight
transparent images supplied by contributor ChuckRibbits, who states they are free,
openly licensed vector splatters; their original download source was not
recorded. They are packed by `steamvr/prepare_blood.py` and embedded in the
plugin. See [`steamvr/assets/README.md`](steamvr/assets/README.md#visor-blood).

The riposte impact sound in `steamvr/assets/riposte-impact.wav` is "Combat Impact"
by Universfield, from Pixabay (item 352458), used under the
[Pixabay Content License](https://pixabay.com/service/license-summary/); it was
converted from MP3 to WAV and is embedded in the plugin.

The low-life heartbeat in `steamvr/assets/guard-heartbeat.wav` is one beat cut
from "Heartbeat" by SoundReality, from Pixabay (item 549797), used under the
[Pixabay Content License](https://pixabay.com/service/license-summary/); it was
decoded from MP3, trimmed to a single beat with short fades, peak-normalised and
embedded in the plugin.

The guard break bone snap in `steamvr/assets/guard-break-bone.wav` is "Bone Snap"
by saboteurcomics, from Pixabay (item 408148), used under the
[Pixabay Content License](https://pixabay.com/service/license-summary/); it was
resampled from MP3, given a low shelf, made louder and peak-limited, and is
embedded in the plugin.

Diablo II: Resurrected, its executable, archives and save data belong to Blizzard
Entertainment / their owners and are not distributed in this preview. This
project is not affiliated with or endorsed by Blizzard Entertainment, Valve,
Meta, Virtual Desktop, WiVRn, or the upstream authors.

The read-only Steam static-container/TVFS adapter in `steamvr/steam_assets.py`
is adapted from [levinium/D2RExtractor](https://github.com/levinium/D2RExtractor)
(MIT; its Steam reader credits rustydemon). The retained notice is
[`steamvr/licenses/D2RExtractor-MIT.txt`](steamvr/licenses/D2RExtractor-MIT.txt).
The local SpA1 v31 RGBA decoder and PNG writer use Python's standard library.
Extracted spell/item artwork belongs to the game; it is generated only in the
user's local icon cache, never included in this repository or release ZIP.

The experimental Battle.net asset reader uses
[CascLib 3.0](https://github.com/ladislav-zezula/CascLib/tree/4971d363e665551ac4142f541e5f2d71f1cda653),
MIT, copyright 2014 Ladislav Zezula. The pinned source revision is
`4971d363e665551ac4142f541e5f2d71f1cda653`; `steamvr/build_casclib.ps1` builds a
Unicode x64 DLL with the repository's native Windows toolchain. Its license is
[`steamvr/licenses/CascLib-MIT.txt`](steamvr/licenses/CascLib-MIT.txt).
The DLL is used only during installation to read the owner's local archives;
online storage and downloads are not enabled. Packages made with `--casclib`
include the library and its license, with Battle.net marked experimental.
The wheel/wrist framing is separately generated artwork. Its attribution is
recorded in the [asset notices](https://github.com/bearstonem/d2r-pcvr/blob/vr/quest-2-3-support/steamvr/assets/README.md).

The installation-only BitKnit decoder in `steamvr/vendor/bitknit.py` is vendored
from [Rasetsuu/blendergranny](https://github.com/Rasetsuu/blendergranny) commit
`aec91bbd8e244d82277d1f5435dc20feff3086f9`, MIT, copyright 2026 ciupix and
contributors. Only its imports were adapted to run standalone; the notice is
[`steamvr/licenses/blendergranny-MIT.txt`](steamvr/licenses/blendergranny-MIT.txt).
The local bounded Granny mesh adapter exports static potion geometry only.
The texture header/format mapping was checked against
[D2R-Reimagined's TextureReader](https://github.com/D2R-Reimagined/reimagined-level-editor/blob/master/src/D2RLevel.Assets/TextureReader.cs).
Original potion models and textures belong to the game and are extracted into
the local `d2r_vr_potions` cache; neither that cache nor raw game assets are
distributed in the repository or release. No Granny runtime is needed.

## Sorceress ice armor

`steamvr/assets/ice-armor/` contains geometry adapted from PK Icicles by
FacadeGaikan / PlanetKiller, released under CC0:
https://opengameart.org/content/pk-icicles . The accompanying generated frost
texture and forearm adaptations contain no extracted game assets. See the
asset README for the editable source and runtime format.

## Optional local speech-recognition helper

The desktop speech helper optionally downloads Vosk API 0.3.45 (Windows x64)
and vosk-model-small-en-us-0.15 from their upstream distribution sites. Both are
Apache-2.0 licensed; they are not committed to this repository. The upstream Vosk COPYING notice
is downloaded and checksum-verified beside the helper; the model's README remains in its
folder. See https://github.com/alphacep/vosk-api and
https://alphacephei.com/vosk/models. Versions and SHA-256 hashes are pinned in
steamvr/setup_voice_recognition.py. The runtime wheel includes its packaged native
runtime dependencies; preserve its accompanying notices when redistributing.
