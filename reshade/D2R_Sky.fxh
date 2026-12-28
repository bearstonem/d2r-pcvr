// D2R_Sky.fxh: the sky: its uniforms, pictures, Arcane Sanctuary sky, Sky().
// A feature header of D2R_DepthFog.fx, #included by it: a pure move out of the one effect, no line changed. The headers come after the effect's own inputs and in an order where
// every name is defined before it is used; where features interleaved in the old single file the order differs from it, which cannot change what the shader draws.

// Sky, all set by vrcam.
//
// Both eyes' values, each present: which eye a frame is for comes from the
// technique (D2R_DepthFog = left, D2R_DepthFog_R = right), never from a
// uniform. Under D3D12 ReShade keeps one constant buffer per effect and
// rewrites it in place at every present; with a pair drawn per game frame the
// right eye's present wrote it before the GPU had run the left eye's effect,
// and the left eye drew the right eye's sky.
uniform bool SkyOn < hidden = true; > = false;
uniform bool ArcaneSkyOn < hidden = true; > = false;
// vrcam, [sky] cover_rims: the sky goes over the dark rim the game leaves round
// anything against the void (DepthFogWorld).
uniform bool SkyOverRims < hidden = true; > = true;

// These are prepared from the player's game, never distributed. Without a
// complete cache the original native weather cards remain installed.
#ifndef D2R_ARCANE_SKY_CACHE
 #define D2R_ARCANE_SKY_CACHE 0
#endif
#if D2R_ARCANE_SKY_CACHE
texture2D ArcaneStarsTex < source = "PCVR_Arcane/stars.png"; > { Width = 1024; Height = 512; Format = RGBA8; };
sampler2D ArcaneStarsSmp { Texture = ArcaneStarsTex; AddressU = WRAP; AddressV = WRAP; };
texture2D ArcaneCloudsTex < source = "PCVR_Arcane/clouds.png"; > { Width = 512; Height = 512; Format = RGBA8; };
sampler2D ArcaneCloudsSmp { Texture = ArcaneCloudsTex; AddressU = WRAP; AddressV = WRAP; };

// World-direction triplanar sampling covers all six directions, including
// below the floating platforms. No flat card edge, longitude seam or pole.
// Only direction matters: head translation cannot make a nearby star screen.
float3 ArcaneStars(float3 p, float3 weights)
{
    return tex2Dlod(ArcaneStarsSmp, float4(p.yz, 0, 0)).rgb * weights.x
         + tex2Dlod(ArcaneStarsSmp, float4(p.zx, 0, 0)).rgb * weights.y
         + tex2Dlod(ArcaneStarsSmp, float4(p.xy, 0, 0)).rgb * weights.z;
}
float ArcaneClouds(float3 p, float3 weights)
{
    return tex2Dlod(ArcaneCloudsSmp, float4(p.yz, 0, 0)).r * weights.x
         + tex2Dlod(ArcaneCloudsSmp, float4(p.zx, 0, 0)).r * weights.y
         + tex2Dlod(ArcaneCloudsSmp, float4(p.xy, 0, 0)).r * weights.z;
}
float3 ArcaneSky(float3 dir)
{
    float3 weights = pow(abs(dir), 8.0);
    weights /= max(dot(weights, float3(1, 1, 1)), 0.0001);
    const float3 maps = ArcaneStars(dir * 1.8 + float3(0.13, 0.37, 0.61), weights);
    const float stars = dot(maps, float3(0.38, 0.55, 0.8));
    const float broad = ArcaneClouds(dir * 0.7 + float3(0.1, 0.3, 0.7), weights);
    const float detail = ArcaneClouds(dir * 2.4 + float3(0.6, 0.8, 0.2), weights);
    const float density = smoothstep(0.18, 0.78, broad) * (0.25 + 0.75 * detail);
    const float tint = smoothstep(-0.8, 0.8, dot(dir, normalize(float3(0.6, 0.2, -0.7))));
    const float3 nebula = lerp(float3(0.025, 0.05, 0.17), float3(0.015, 0.14, 0.11), tint);
    return float3(0.001, 0.002, 0.006) + nebula * density + stars * float3(0.8, 0.9, 1.0);
}
#endif
// The camera's axes in the world (y up); it looks along -CamBack. 0 = left eye, 1 = right.
uniform float3 CamRight0 < hidden = true; > = float3(1.0, 0.0, 0.0);
uniform float3 CamUp0 < hidden = true; > = float3(0.0, 1.0, 0.0);
uniform float3 CamBack0 < hidden = true; > = float3(0.0, 0.0, 1.0);
uniform float3 CamRight1 < hidden = true; > = float3(1.0, 0.0, 0.0);
uniform float3 CamUp1 < hidden = true; > = float3(0.0, 1.0, 0.0);
uniform float3 CamBack1 < hidden = true; > = float3(0.0, 0.0, 1.0);
// Each eye's projection: M[0], M[5], M[8], M[9].
uniform float4 SkyProj0 < hidden = true; > = float4(0.5625, 1.0, 0.0, 0.0);
uniform float4 SkyProj1 < hidden = true; > = float4(0.5625, 1.0, 0.0, 0.0);
uniform float3 SkyZenith < hidden = true; > = float3(0.10, 0.13, 0.18);
uniform float3 SkyHorizon < hidden = true; > = float3(0.35, 0.30, 0.28);
uniform float3 SunDir < hidden = true; > = float3(0.0, 0.2, 1.0);
uniform float SkySun < hidden = true; > = 0.5;          // 0 = no sun
uniform float SkyClouds < hidden = true; > = 0.7;       // cover 0..1
uniform float SkyStars < hidden = true; > = 0.0;
uniform float SkyBrightness < hidden = true; > = 1.0;
uniform float SkySaturation < hidden = true; > = 1.0;   // the painted sky's colour kept (0 = grey; the main menu's, [frontend] sky_saturation)
// The main menu ([frontend] sky_blend): its painted sky is a card that ends in a dark band, and our sky over
// the void met it in a hard line (2026-11-13). What is drawn farther than SkyBlendFar and darker than
// SkyBlendLo..SkyBlendHi (luma), above the horizon, fades into our sky by up to SkyBlendDark.
uniform float SkyBlendDark < hidden = true; > = 0.0;
uniform float SkyBlendFar < hidden = true; > = 300.0;
uniform float SkyBlendLo < hidden = true; > = 0.03;
uniform float SkyBlendHi < hidden = true; > = 0.22;
uniform bool SkyEdgeFix < hidden = true; > = false;   // [frontend] sky_edges: edges against the void laid over the sky by how much they cover
// The main menu ([frontend] cut_right / cut_left): the other acts' scenes stand beside each act's; what lies
// farther than SkyCutRight to the camera's right (SkyCutDir: right on the ground, x z) or SkyCutLeft to its
// left is our sky instead, faded in over 25 units.
uniform bool SkyCutOn < hidden = true; > = false;
uniform float2 SkyCutDir < hidden = true; > = float2(0.0, 1.0);
uniform float SkyCutRight < hidden = true; > = 1e9;
uniform float SkyCutLeft < hidden = true; > = 1e9;
uniform float SkyCutVoidRight < hidden = true; > = 2.0;   // drawn with no depth this far to the right (dot with the right, 0..1): our sky
uniform float SkyCutVoidLeft < hidden = true; > = 2.0;
uniform float SkyCutFarRight < hidden = true; > = 1e9;   // the right cut's far part: this far to the right ...
uniform float SkyCutFarAhead < hidden = true; > = 1e9;   // ... past this far ahead
uniform float SkyTex < hidden = true; > = 0.0;        // 0 = drawn here, 1..6 = painted: act 1-5, act 5 snow
uniform bool SkyCapOn < hidden = true; > = true;       // the painted sky has its zenith picture
// One panorama round the viewer instead of the band and cap (the campfire, [campfire] panorama):
// once round the circle, turned by SkyPanoYaw degrees, its bottom row at SkyPanoLow degrees and its top
// row at SkyPanoHigh; above that it fades into its own top row, blurred. No drift: mountains stand still.
uniform bool SkyPano < hidden = true; > = false;
uniform float SkyPanoYaw < hidden = true; > = 0.0;
uniform float SkyPanoLow < hidden = true; > = -10.0;
uniform float SkyPanoHigh < hidden = true; > = 40.0;
// 0: the campfire's picture (D2R_SKY_PANO); 1..5: the main menu's act N scene's own ([frontend] pano_N, D2R_SKY_FRONT_N)
uniform float SkyPanoSlot < hidden = true; > = 0.0;
uniform float Timer < source = "timer"; >;

// Painted skies (tools/gen_sky.py, or any picture), one pair per act. vrcam sets
// the file names as preprocessor definitions from d2r_pcvr.ini [sky] texture_* /
// cap_* (bare names are looked for in reshade-shaders\Textures); a slot with no
// picture keeps the act 1 files here and is never sampled. Pictures of another
// size are scaled to the declared one.
// The band goes once round the viewer, 3072 x 1024 (3:1), so a painted landmark
// is seen once: its bottom edge 8 degrees under the horizon, its top 65 degrees
// up, its left and right edges meeting. Our generated skies are 1536 px pictures
// laid twice side by side (tools/gen_sky.py), so they look exactly as they did
// when the band was wrapped twice round the circle. Above 40 degrees it
// hands over to the cap, a square picture of the clouds seen straight up, laid
// flat over the viewer (a band's top rows would only pinch into a point there).
// How many times the panorama goes round the circle (1: a whole 360-degree equirectangular picture, 2:1).
#ifndef D2R_PANO_WRAPS
 #define D2R_PANO_WRAPS 1
#endif
// [render] sky_memory (VR Settings > Graphics > Optimization): 1 = these textures have no file. vrcam puts the pictures
// in use there while playing (vr/sky_memory.cpp) and frees the others; it says by SkyTex, SkyPano and SkyPanoSlot what is
// there. A is the act's, B act 5's snow beside act 5. 0 (the default, left unset): every picture below, loaded at once.
#ifndef D2R_SKY_MEMORY
 #define D2R_SKY_MEMORY 0
#endif
#if D2R_SKY_MEMORY
texture2D OwnSkyADayTex : D2R_OWN_SKY_A_DAY;
sampler2D OwnSkyADaySmp { Texture = OwnSkyADayTex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyADayCapTex : D2R_OWN_SKY_A_DAYCAP;
sampler2D OwnSkyADayCapSmp { Texture = OwnSkyADayCapTex; AddressU = WRAP; AddressV = WRAP; };
texture2D OwnSkyANightTex : D2R_OWN_SKY_A_NIGHT;
sampler2D OwnSkyANightSmp { Texture = OwnSkyANightTex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyANightCapTex : D2R_OWN_SKY_A_NIGHTCAP;
sampler2D OwnSkyANightCapSmp { Texture = OwnSkyANightCapTex; AddressU = WRAP; AddressV = WRAP; };
texture2D OwnSkyBDayTex : D2R_OWN_SKY_B_DAY;
sampler2D OwnSkyBDaySmp { Texture = OwnSkyBDayTex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyBDayCapTex : D2R_OWN_SKY_B_DAYCAP;
sampler2D OwnSkyBDayCapSmp { Texture = OwnSkyBDayCapTex; AddressU = WRAP; AddressV = WRAP; };
texture2D OwnSkyBNightTex : D2R_OWN_SKY_B_NIGHT;
sampler2D OwnSkyBNightSmp { Texture = OwnSkyBNightTex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyBNightCapTex : D2R_OWN_SKY_B_NIGHTCAP;
sampler2D OwnSkyBNightCapSmp { Texture = OwnSkyBNightCapTex; AddressU = WRAP; AddressV = WRAP; };
texture2D OwnSkyCampfireTex : D2R_OWN_SKY_CAMPFIRE;
sampler2D OwnSkyCampfireSmp { Texture = OwnSkyCampfireTex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyFront1Tex : D2R_OWN_SKY_FRONT_1;
sampler2D OwnSkyFront1Smp { Texture = OwnSkyFront1Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyFront2Tex : D2R_OWN_SKY_FRONT_2;
sampler2D OwnSkyFront2Smp { Texture = OwnSkyFront2Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyFront3Tex : D2R_OWN_SKY_FRONT_3;
sampler2D OwnSkyFront3Smp { Texture = OwnSkyFront3Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyFront4Tex : D2R_OWN_SKY_FRONT_4;
sampler2D OwnSkyFront4Smp { Texture = OwnSkyFront4Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D OwnSkyFront5Tex : D2R_OWN_SKY_FRONT_5;
sampler2D OwnSkyFront5Smp { Texture = OwnSkyFront5Tex; AddressU = WRAP; AddressV = CLAMP; };
#else
#ifndef D2R_SKY_ACT1
 #define D2R_SKY_ACT1 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT1
 #define D2R_SKYCAP_ACT1 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_ACT2
 #define D2R_SKY_ACT2 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT2
 #define D2R_SKYCAP_ACT2 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_ACT3
 #define D2R_SKY_ACT3 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT3
 #define D2R_SKYCAP_ACT3 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_ACT4
 #define D2R_SKY_ACT4 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT4
 #define D2R_SKYCAP_ACT4 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_ACT5
 #define D2R_SKY_ACT5 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT5
 #define D2R_SKYCAP_ACT5 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_SNOW
 #define D2R_SKY_SNOW "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_SNOW
 #define D2R_SKYCAP_SNOW "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif

// Each act's night picture, blended in by SkyNightMix; an act without one keeps
// the act 1 day file here and is never sampled.
#ifndef D2R_SKYN_ACT1
 #define D2R_SKYN_ACT1 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT1
 #define D2R_SKYCAPN_ACT1 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_ACT2
 #define D2R_SKYN_ACT2 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT2
 #define D2R_SKYCAPN_ACT2 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_ACT3
 #define D2R_SKYN_ACT3 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT3
 #define D2R_SKYCAPN_ACT3 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_ACT4
 #define D2R_SKYN_ACT4 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT4
 #define D2R_SKYCAPN_ACT4 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_ACT5
 #define D2R_SKYN_ACT5 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT5
 #define D2R_SKYCAPN_ACT5 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_SNOW
 #define D2R_SKYN_SNOW "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_SNOW
 #define D2R_SKYCAPN_SNOW "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
texture2D SkyNBand1Tex < source = D2R_SKYN_ACT1; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand1Smp { Texture = SkyNBand1Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap1Tex < source = D2R_SKYCAPN_ACT1; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap1Smp { Texture = SkyNCap1Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand2Tex < source = D2R_SKYN_ACT2; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand2Smp { Texture = SkyNBand2Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap2Tex < source = D2R_SKYCAPN_ACT2; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap2Smp { Texture = SkyNCap2Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand3Tex < source = D2R_SKYN_ACT3; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand3Smp { Texture = SkyNBand3Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap3Tex < source = D2R_SKYCAPN_ACT3; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap3Smp { Texture = SkyNCap3Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand4Tex < source = D2R_SKYN_ACT4; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand4Smp { Texture = SkyNBand4Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap4Tex < source = D2R_SKYCAPN_ACT4; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap4Smp { Texture = SkyNCap4Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand5Tex < source = D2R_SKYN_ACT5; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand5Smp { Texture = SkyNBand5Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap5Tex < source = D2R_SKYCAPN_ACT5; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap5Smp { Texture = SkyNCap5Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand6Tex < source = D2R_SKYN_SNOW; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand6Smp { Texture = SkyNBand6Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap6Tex < source = D2R_SKYCAPN_SNOW; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap6Smp { Texture = SkyNCap6Tex; AddressU = WRAP; AddressV = WRAP; };

texture2D SkyBand1Tex < source = D2R_SKY_ACT1; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyBand1Smp { Texture = SkyBand1Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap1Tex < source = D2R_SKYCAP_ACT1; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap1Smp { Texture = SkyCap1Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand2Tex < source = D2R_SKY_ACT2; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyBand2Smp { Texture = SkyBand2Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap2Tex < source = D2R_SKYCAP_ACT2; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap2Smp { Texture = SkyCap2Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand3Tex < source = D2R_SKY_ACT3; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyBand3Smp { Texture = SkyBand3Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap3Tex < source = D2R_SKYCAP_ACT3; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap3Smp { Texture = SkyCap3Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand4Tex < source = D2R_SKY_ACT4; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyBand4Smp { Texture = SkyBand4Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap4Tex < source = D2R_SKYCAP_ACT4; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap4Smp { Texture = SkyCap4Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand5Tex < source = D2R_SKY_ACT5; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyBand5Smp { Texture = SkyBand5Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap5Tex < source = D2R_SKYCAP_ACT5; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap5Smp { Texture = SkyCap5Tex; AddressU = WRAP; AddressV = WRAP; };
#ifndef D2R_SKY_PANO
 #define D2R_SKY_PANO "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
texture2D SkyPanoTex < source = D2R_SKY_PANO; > { Width = 8192; Height = 4096; Format = RGBA8; MipLevels = 14; };
sampler2D SkyPanoSmp { Texture = SkyPanoTex; AddressU = WRAP; AddressV = CLAMP; };
// The main menu's act scenes' own skies ([frontend] pano_N): one texture each, all loaded once, so changing acts in the
// menu only changes SkyPanoSlot (2026-11-15: one shared slot, renamed per act, recompiled the effect at every change -
// a half-second to a second's hitch). D2R_SKY_FRONT_ON_N 0: that act has none - a tiny stand-in, no memory spent.
// The defaults are what vrcam sets with [frontend] as it ships - acts 2-5 their pictures (installed with the effect),
// act 1 none - so a preset without these names builds the right effect at once: vrcam reads a name missing from the
// preset as this default and leaves it unset (setting one rebuilds the effect, a long freeze; 2026-11-17).
#ifndef D2R_SKY_FRONT_1
 #define D2R_SKY_FRONT_1 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKY_FRONT_ON_1
 #define D2R_SKY_FRONT_ON_1 0
#endif
#if D2R_SKY_FRONT_ON_1
texture2D SkyFront1Tex < source = D2R_SKY_FRONT_1; > { Width = 4096; Height = 2048; Format = RGBA8; MipLevels = 13; };
#else
texture2D SkyFront1Tex < source = D2R_SKY_FRONT_1; > { Width = 16; Height = 8; Format = RGBA8; };
#endif
sampler2D SkyFront1Smp { Texture = SkyFront1Tex; AddressU = WRAP; AddressV = CLAMP; };
#ifndef D2R_SKY_FRONT_2
 #define D2R_SKY_FRONT_2 "D2R_Sky_ours/D2R_Front_act2.png"
#endif
#ifndef D2R_SKY_FRONT_ON_2
 #define D2R_SKY_FRONT_ON_2 1
#endif
#if D2R_SKY_FRONT_ON_2
texture2D SkyFront2Tex < source = D2R_SKY_FRONT_2; > { Width = 4096; Height = 2048; Format = RGBA8; MipLevels = 13; };
#else
texture2D SkyFront2Tex < source = D2R_SKY_FRONT_2; > { Width = 16; Height = 8; Format = RGBA8; };
#endif
sampler2D SkyFront2Smp { Texture = SkyFront2Tex; AddressU = WRAP; AddressV = CLAMP; };
#ifndef D2R_SKY_FRONT_3
 #define D2R_SKY_FRONT_3 "D2R_Sky_ours/D2R_Front_act3.png"
#endif
#ifndef D2R_SKY_FRONT_ON_3
 #define D2R_SKY_FRONT_ON_3 1
#endif
#if D2R_SKY_FRONT_ON_3
texture2D SkyFront3Tex < source = D2R_SKY_FRONT_3; > { Width = 4096; Height = 2048; Format = RGBA8; MipLevels = 13; };
#else
texture2D SkyFront3Tex < source = D2R_SKY_FRONT_3; > { Width = 16; Height = 8; Format = RGBA8; };
#endif
sampler2D SkyFront3Smp { Texture = SkyFront3Tex; AddressU = WRAP; AddressV = CLAMP; };
#ifndef D2R_SKY_FRONT_4
 #define D2R_SKY_FRONT_4 "D2R_Sky_ours/D2R_Front_act4.png"
#endif
#ifndef D2R_SKY_FRONT_ON_4
 #define D2R_SKY_FRONT_ON_4 1
#endif
#if D2R_SKY_FRONT_ON_4
texture2D SkyFront4Tex < source = D2R_SKY_FRONT_4; > { Width = 4096; Height = 2048; Format = RGBA8; MipLevels = 13; };
#else
texture2D SkyFront4Tex < source = D2R_SKY_FRONT_4; > { Width = 16; Height = 8; Format = RGBA8; };
#endif
sampler2D SkyFront4Smp { Texture = SkyFront4Tex; AddressU = WRAP; AddressV = CLAMP; };
#ifndef D2R_SKY_FRONT_5
 #define D2R_SKY_FRONT_5 "D2R_Sky_ours/D2R_Front_act5.png"
#endif
#ifndef D2R_SKY_FRONT_ON_5
 #define D2R_SKY_FRONT_ON_5 1
#endif
#if D2R_SKY_FRONT_ON_5
texture2D SkyFront5Tex < source = D2R_SKY_FRONT_5; > { Width = 4096; Height = 2048; Format = RGBA8; MipLevels = 13; };
#else
texture2D SkyFront5Tex < source = D2R_SKY_FRONT_5; > { Width = 16; Height = 8; Format = RGBA8; };
#endif
sampler2D SkyFront5Smp { Texture = SkyFront5Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyBand6Tex < source = D2R_SKY_SNOW; > { Width = 3072; Height = 1024; Format = RGBA8; };
sampler2D SkyBand6Smp { Texture = SkyBand6Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap6Tex < source = D2R_SKYCAP_SNOW; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap6Smp { Texture = SkyCap6Tex; AddressU = WRAP; AddressV = WRAP; };
#endif   // D2R_SKY_MEMORY

// Zenith-to-horizon gradient; below the horizon the haze darkens toward the ground.
float3 SkyGradient(float h)
{
    if (h < 0.0) return lerp(SkyHorizon, SkyHorizon * 0.55, saturate(-h * 3.0));
    return lerp(SkyHorizon, SkyZenith, pow(saturate(h), 0.45));
}

#if D2R_SKY_MEMORY
float3 BandAt(int slot, float4 t, bool night)
{
    if (night) {
        if (slot == 6) return tex2Dlod(OwnSkyBNightSmp, t).rgb;
        return tex2Dlod(OwnSkyANightSmp, t).rgb;
    }
    if (slot == 6) return tex2Dlod(OwnSkyBDaySmp, t).rgb;
    return tex2Dlod(OwnSkyADaySmp, t).rgb;
}
float3 CapAt(int slot, float4 t, bool night)
{
    if (night) {
        if (slot == 6) return tex2Dlod(OwnSkyBNightCapSmp, t).rgb;
        return tex2Dlod(OwnSkyANightCapSmp, t).rgb;
    }
    if (slot == 6) return tex2Dlod(OwnSkyBDayCapSmp, t).rgb;
    return tex2Dlod(OwnSkyADayCapSmp, t).rgb;
}
float3 PanoAt(int slot, float4 t)
{
    if (slot == 1) return tex2Dlod(OwnSkyFront1Smp, t).rgb;
    if (slot == 2) return tex2Dlod(OwnSkyFront2Smp, t).rgb;
    if (slot == 3) return tex2Dlod(OwnSkyFront3Smp, t).rgb;
    if (slot == 4) return tex2Dlod(OwnSkyFront4Smp, t).rgb;
    if (slot == 5) return tex2Dlod(OwnSkyFront5Smp, t).rgb;
    return tex2Dlod(OwnSkyCampfireSmp, t).rgb;
}
#else
float3 BandAt(int slot, float4 t, bool night)
{
    if (night) {
        if (slot == 1) return tex2Dlod(SkyNBand1Smp, t).rgb;
        if (slot == 2) return tex2Dlod(SkyNBand2Smp, t).rgb;
        if (slot == 3) return tex2Dlod(SkyNBand3Smp, t).rgb;
        if (slot == 4) return tex2Dlod(SkyNBand4Smp, t).rgb;
        if (slot == 5) return tex2Dlod(SkyNBand5Smp, t).rgb;
        return tex2Dlod(SkyNBand6Smp, t).rgb;
    }
    if (slot == 1) return tex2Dlod(SkyBand1Smp, t).rgb;
    if (slot == 2) return tex2Dlod(SkyBand2Smp, t).rgb;
    if (slot == 3) return tex2Dlod(SkyBand3Smp, t).rgb;
    if (slot == 4) return tex2Dlod(SkyBand4Smp, t).rgb;
    if (slot == 5) return tex2Dlod(SkyBand5Smp, t).rgb;
    return tex2Dlod(SkyBand6Smp, t).rgb;
}
float3 CapAt(int slot, float4 t, bool night)
{
    if (night) {
        if (slot == 1) return tex2Dlod(SkyNCap1Smp, t).rgb;
        if (slot == 2) return tex2Dlod(SkyNCap2Smp, t).rgb;
        if (slot == 3) return tex2Dlod(SkyNCap3Smp, t).rgb;
        if (slot == 4) return tex2Dlod(SkyNCap4Smp, t).rgb;
        if (slot == 5) return tex2Dlod(SkyNCap5Smp, t).rgb;
        return tex2Dlod(SkyNCap6Smp, t).rgb;
    }
    if (slot == 1) return tex2Dlod(SkyCap1Smp, t).rgb;
    if (slot == 2) return tex2Dlod(SkyCap2Smp, t).rgb;
    if (slot == 3) return tex2Dlod(SkyCap3Smp, t).rgb;
    if (slot == 4) return tex2Dlod(SkyCap4Smp, t).rgb;
    if (slot == 5) return tex2Dlod(SkyCap5Smp, t).rgb;
    return tex2Dlod(SkyCap6Smp, t).rgb;
}

float3 PanoAt(int slot, float4 t)
{
    if (slot == 1) return tex2Dlod(SkyFront1Smp, t).rgb;
    if (slot == 2) return tex2Dlod(SkyFront2Smp, t).rgb;
    if (slot == 3) return tex2Dlod(SkyFront3Smp, t).rgb;
    if (slot == 4) return tex2Dlod(SkyFront4Smp, t).rgb;
    if (slot == 5) return tex2Dlod(SkyFront5Smp, t).rgb;
    return tex2Dlod(SkyPanoSmp, t).rgb;
}
#endif   // D2R_SKY_MEMORY

// The campfire's panorama ([campfire] panorama): PaintedSky hands over to it while SkyPano is set.
float3 PanoSky(float3 dir)
{
    const float pel = degrees(asin(clamp(dir.y, -1.0, 1.0)));
    const float pu = (atan2(dir.x, dir.z) / 6.2831853 + SkyPanoYaw / 360.0) * D2R_PANO_WRAPS;
    const float pv = (SkyPanoHigh - pel) / max(SkyPanoHigh - SkyPanoLow, 1.0);
    const int slot = (int)round(SkyPanoSlot);
    const float4 at = float4(pu, saturate(pv), 0, 0);
    const float3 pc = PanoAt(slot, at);
    // over the picture's top: one colour, its top row's average all round (not a per-direction
    // colour, which pinched into a cone overhead)
    float3 top = 0.0;
    [unroll] for (int k = 0; k < 8; ++k) {
        const float4 tt = float4((k + 0.5) / 8.0, 0.04, 0, 6);
        top += PanoAt(slot, tt);
    }
    top /= 8.0;
    // near the zenith (or the picture's top, if lower) into that one colour: a picture's pole pinches
    const float edge = min(SkyPanoHigh, 90.0);
    return lerp(pc, top, smoothstep(edge - 25.0, edge - 3.0, pel));
}

float3 PaintedSky(float3 dir)
{
    if (SkyPano) return PanoSky(dir);
    const float el = degrees(asin(clamp(dir.y, -1.0, 1.0)));
    // once round the circle, drifting slowly so the clouds move; the half (exact in
    // floats) keeps the drift's old speed and puts a twice-laid picture's texels
    // where the 1536 px band wrapped twice had them
    const float u = (atan2(dir.x, dir.z) / 3.14159265 + Timer * 0.000001 * SkyDrift) * 0.5;
    const float v = (65.0 - el) / 73.0;
    const float w = smoothstep(40.0, 62.0, el);
    const int slot = (int)(SkyTex + 0.5);
    const float n = saturate(SkyNightMix);   // the night picture's share: the same clouds, at night
    float3 c = float3(0.0, 0.0, 0.0);
    if (w < 1.0) {
        const float4 t = float4(u, v, 0, 0);
        c = BandAt(slot, t, false);
        if (n > 0.0) c = lerp(c, BandAt(slot, t, true), n);
    }
    if (w > 0.0) {
        float3 z = SkyZenith;   // no zenith picture: the palette's colour
        if (SkyCapOn) {
            // the cloud layer straight overhead; one tile spans the whole cap
            const float2 p = dir.xz / max(dir.y, 0.2) * 0.4 + Timer * 0.0000004 * SkyDrift * float2(1.0, 0.3);
            const float4 t = float4(p, 0, 0);
            z = CapAt(slot, t, false);
            if (n > 0.0) z = lerp(z, CapAt(slot, t, true), n);
        }
        c = lerp(c, z, w);
    }
    return c;
}

float3 Sky(float3 dir)
{
#if D2R_ARCANE_SKY_CACHE
    if (ArcaneSkyOn) return ArcaneSky(dir);
#endif
    if (SkyTex > 0.5) {
        const float3 pc = PaintedSky(dir);
        return lerp(dot(pc, float3(0.2126, 0.7152, 0.0722)).xxx, pc, SkySaturation) * SkyBrightness;
    }
    const float h = dir.y;
    float3 c = SkyGradient(h);
    const float cs = saturate(dot(dir, normalize(SunDir)));
    const float3 sunTint = float3(1.0, 0.85, 0.6);
    c += SkySun * (pow(cs, 600.0) * 6.0 + pow(cs, 12.0) * 0.35) * sunTint;
    if (h > 0.0) {
        if (SkyStars > 0.0) {
            const float2 g = dir.xz / (h + 0.25) * 220.0;
            const float star = step(0.995, Hash(floor(g))) * smoothstep(0.35, 0.0, length(frac(g) - 0.5));
            c += SkyStars * star * saturate(h * 4.0);
        }
        if (SkyClouds > 0.0) {
            // A flat layer overhead: the direction meets it at dir.xz / dir.y.
            const float2 p = dir.xz / (h + 0.12) * 1.6 + Timer * 0.00001 * float2(1.0, 0.4);
            const float n = Fbm(p);
            const float edge = lerp(0.75, 0.3, saturate(SkyClouds));
            const float dens = smoothstep(edge, edge + 0.25, n) * smoothstep(0.0, 0.15, h);
            const float3 cloud = SkyHorizon * (0.75 + 0.6 * n) + SkySun * 0.15 * sunTint * pow(cs, 4.0);
            c = lerp(c, cloud, dens * 0.9);
        }
    }
    return c * SkyBrightness;
}

// Lower detail at edges (VR Settings > Graphics > Performance), as the world's meshes have it: past the same ellipse one
// sky colour covers a block of 2 x 2 or 4 x 4 pixels. The fog pass writes the whole picture, so it cannot be shaded
// coarsely itself without coarsening the scenery's edges: PS_SkyEdge paints the blocks' colours first, and SkyAt takes
// them for the sky's pixels only. Set by vrcam per eye, both present as the camera's are (see the top of this file):
// the center in the picture (0..1, y down), the full-quality radius (1 = half the picture), the block's side (0 = off).
uniform float4 SkyEdge0 < hidden = true; > = float4(0.5, 0.5, 8.0, 0.0);
uniform float4 SkyEdge1 < hidden = true; > = float4(0.5, 0.5, 8.0, 0.0);
// One texel per block, from the top left; the 4 x 4 blocks fill a quarter of it. a: 1 = painted, 0 = SkyAt paints its own.
texture2D SkyEdgeTex { Width = (BUFFER_WIDTH + 1) / 2; Height = (BUFFER_HEIGHT + 1) / 2; Format = RGB10A2; };
sampler2D SkyEdgeSmp { Texture = SkyEdgeTex; MinFilter = POINT; MagFilter = POINT; };

// Two triangles over the blocks, or none without a sky or with full quality everywhere. The ray is worked out here, for
// its eye, so that both eyes share one pixel shader: the whole sky is inlined in it (seconds of ReShade's build).
void SkyEdgeVertex(uint id, int eye, out float4 pos, out float2 uv, out float3 ray, out float3 edge)
{
    const float4 at = eye == 0 ? SkyEdge0 : SkyEdge1;
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    pos = float4(0.0, 0.0, 0.0, 1.0);
    uv = float2(0.0, 0.0);
    ray = float3(0.0, 0.0, -1.0);
    edge = at.xyz;
    if (SkyOn && at.w > 1.5) {
        const float2 size = float2(BUFFER_WIDTH, BUFFER_HEIGHT);
        const float2 corner = float2((id == 1 || id == 2 || id == 4) ? 1.0 : 0.0, (id == 2 || id == 4 || id == 5) ? 1.0 : 0.0);
        const float2 texel = corner * ceil(size / at.w);
        const float2 share = texel / floor((size + 1.0) * 0.5);
        pos = float4(share.x * 2.0 - 1.0, 1.0 - share.y * 2.0, 0.0, 1.0);
        uv = texel * at.w / size;
        const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
        const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0);
        ray = eye == 0 ? v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0
                       : v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1;
    }
}
void VS_SkyEdge(in uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD0, out float3 ray : TEXCOORD1, out float3 edge : TEXCOORD2)
{
    SkyEdgeVertex(id, 0, pos, uv, ray, edge);
}
void VS_SkyEdgeR(in uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD0, out float3 ray : TEXCOORD1, out float3 edge : TEXCOORD2)
{
    SkyEdgeVertex(id, 1, pos, uv, ray, edge);
}
float4 PS_SkyEdge(float4 pos : SV_Position, float2 uv : TEXCOORD0, float3 ray : TEXCOORD1, float3 edge : TEXCOORD2) : SV_Target
{
    float4 c = float4(0.0, 0.0, 0.0, 0.0);
    const float2 off = (uv - edge.xy) * 2.0;
    // Scenery in the block's middle: no sky is painted for it, and what sky its other pixels have is painted in SkyAt.
    [branch] if (dot(off, off) > edge.z * edge.z && DepthAt(UpsideDown ? float2(uv.x, 1.0 - uv.y) : uv).x <= 1e-6)
        c = float4(saturate(Sky(normalize(ray))), 1.0);
    return c;
}
// The sky at a pixel of the picture: its block's colour where there is one, else its own.
float3 SkyAt(float2 pixel, float3 dir, int eye)
{
    const float block = eye == 0 ? SkyEdge0.w : SkyEdge1.w;
    float4 c = float4(0.0, 0.0, 0.0, 0.0);
    [branch] if (block > 1.5) c = tex2Dfetch(SkyEdgeSmp, int2(floor(pixel / block)));
    [branch] if (c.a < 0.5) c.rgb = Sky(dir);
    return c.rgb;
}
