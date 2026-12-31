// effect_passes.h: which size of reshade/D2R_DepthFog.fx runs. The effect was one technique of 31 passes an eye,
// nine of them for features that are off in ordinary first-person play: five wrote the whole picture back
// unchanged, four kept a mask of the interface that nothing read. The effect now has five sizes, each a technique
// per eye, and vrcam keeps on the smallest that draws everything wanted (vr/vrcam.cpp OnFinishEffects):
//
//   Bare  11 passes  the fog, the sky, the lights: one write of the picture
//   Marks 13 passes  + PS_GripTrace, PS_Outline: outlines, landing circles, beams
//   Lean  25 passes  + the shader ceiling's height map, immunity sprites, Teleport's arc, and the frame stamp as a
//                    pass over its 48 pixels (PS_StampStrip)
//   Mask  29 passes  + PS_HudCopy, PS_HudMask, PS_HudStore, PS_HudMaskStore: the interface found in the picture
//   Full  33 passes  + PS_Hud, PS_GameHud, PS_Phantom, PS_TableKey, and PS_Stamp for the strip: the effect as it always ran
//
// A pass that writes the picture costs more than itself: ReShade copies the whole picture for the next pass to read.
// Bare makes one such copy, Marks two, Lean and Mask five.
//
// The frame stamp is on by default in AFR stereo. While it needed the Full size nothing smaller ever ran there
// (headset log 2026-11-10: 31 passes an eye throughout), so the smaller sizes draw it themselves.
//
// One technique an eye, never several stacked: the order of the passes is the file's own, whatever order ReShade
// keeps its techniques in. This header is the rule and the names; effect_passes_test.cpp pins the pass lists in
// the .fx against it.
#pragma once
#include <cstdint>
#include <cstdio>

namespace framevr::effectpasses {

// What needs a pass the Lean size leaves out, as bits.
enum Use : uint32_t {
    // Each of these has a pass of its own writing the picture: the Full size.
    HudShift = 1u << 0,     // PS_Hud: [stereo] ui_near above 0 in AFR stereo (reads the mask too)
    GamePieces = 1u << 1,   // PS_GameHud: the toolbar, the map or the labels drawn back into the picture
    DebugLines = 1u << 2,   // PS_Phantom: [debug] phantom_ray, bone_axes, the developer shield guard
    TableKey = 1u << 3,     // PS_TableKey: the game on the table, F5 (reads the mask too)
    // These only read the interface mask, in the fog pass (D2R_FogWorld.fxh, the void under SkyOn or CeilOn): the Mask size.
    Sky = 1u << 5,          // the added sky, or Arcane's
    ShaderCeiling = 1u << 6,// the shader's vault (not the game-drawn ceiling)
    // From Lean up (PS_StampStrip in Lean and Mask, PS_Stamp in Full).
    FrameStamp = 1u << 4,   // the frame's stamp in the bottom row, for FlatVR
    Sprites = 1u << 7,      // PS_Immunity, PS_TeleportArc
    Outlines = 1u << 8      // PS_Outline, whatever it draws: the Marks size
};
inline constexpr uint32_t FullUses = HudShift | GamePieces | DebugLines | TableKey;
inline constexpr uint32_t MaskUses = Sky | ShaderCeiling;
inline constexpr uint32_t LeanUses = ShaderCeiling | FrameStamp | Sprites;

enum Size { Bare = 0, Marks = 1, Lean = 2, Mask = 3, Full = 4, SizeCount = 5 };
inline constexpr int Passes[SizeCount] = {11, 13, 25, 29, 33};
inline constexpr int PassesBefore = 33;   // full equivalent, including the 1-pixel grip trace and the sky's edges
// [size][eye]: the left eye's (and mono), the right eye's. Full keeps the names an older plugin and ReShade's preset know.
inline constexpr const char* Technique[SizeCount][2] = {
    {"D2R_DepthFog_Bare", "D2R_DepthFog_Bare_R"},
    {"D2R_DepthFog_Marks", "D2R_DepthFog_Marks_R"},
    {"D2R_DepthFog_Lean", "D2R_DepthFog_Lean_R"},
    {"D2R_DepthFog_Mask", "D2R_DepthFog_Mask_R"},
    {"D2R_DepthFog", "D2R_DepthFog_R"},
};

// The smallest size that draws everything in `uses`. interfaceOut: the game's interface was taken out of the picture
// (by turns, hud::TakenInterface), so there is none in it to find, or the effect has the game's own layer as an exact mask
// ([render] interface_optimization, Both eyes): the sky and the ceiling do without the mask.
// lean (off with [render] fog_all_passes=1): Bare and Marks may be taken; without it Lean is the smallest, as before them.
inline constexpr Size SizeFor(uint32_t uses, bool interfaceOut = false, bool lean = true) {
    return (uses & FullUses) ? Full : (uses & MaskUses) && !interfaceOut ? Mask : !lean || (uses & LeanUses) ? Lean : (uses & Outlines) ? Marks : Bare;
}

// The size to switch on when not every technique is in the installed effect (an older .fx beside a newer plugin has
// no Bare and Marks, or only the Full pair): the wanted one, else the next larger there is. Full is always there once
// the effect is found. `have` has a bit per size.
inline constexpr Size Available(Size wanted, uint32_t have) {
    for (int s = wanted; s < Full; ++s) if (have & (1u << s)) return Size(s);
    return Full;
}

// "none" or the uses by name, for the log.
inline int Describe(uint32_t uses, char* out, size_t size) {
    static constexpr struct { uint32_t bit; const char* name; } kNames[] = {
        {Sky, "interface mask for the sky"}, {ShaderCeiling, "interface mask for the shader ceiling"}, {HudShift, "HUD shift"},
        {GamePieces, "toolbar / map / labels"}, {DebugLines, "debug lines"}, {TableKey, "table key"}, {FrameStamp, "frame stamp"},
        {Outlines, "outlines / circles / beams"}, {Sprites, "immunity / arc"}};
    int len = 0;
    if (size) out[0] = 0;
    for (const auto& n : kNames) {
        if (!(uses & n.bit) || size_t(len) >= size) continue;
        const int w = std::snprintf(out + len, size - size_t(len), "%s%s", len ? ", " : "", n.name);
        if (w < 0) break;
        len += w;
    }
    if (!len) len = std::snprintf(out, size, "none");
    return len;
}

}  // namespace framevr::effectpasses
