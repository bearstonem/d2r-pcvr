#pragma once
#include <cstdlib>
#include <string_view>

// Setup's generation: what Setup puts outside the plugin DLL, as one number (CONTRIBUTING.md, "Setup generation").
// Setup (steamvr/install.py, which records setup_generation.py's CURRENT, kept equal to this by
// setup_generation_test.py) writes the generation it installed into d2rloader\pcvr-install.json when an install
// completes. The plugin, built with the current one, says at start when the game folder was set up by an older
// Setup; Sync-Dev.cmd (steamvr/dev_sync.py) checks and brings a developer's game folder up to date (owner
// 2026-12-03: developers who sync main without Setup must be brought up to date too).
//
// Bump Current, here and in setup_generation.py, with a line below, whenever Setup installs or changes anything
// the DLL alone does not carry: the loader, layouts, shaders, prepared art, Windows settings it needs.
//  10  2026-12-31  Shaders: the right eye's interface has a texture of its own (D2R_DepthFog.fx)
//   9  2026-12-28  Shaders: the fog, sky and outline passes keep to the area lens culling draws (D2R_DepthFog.fx)
//   8  2026-12-27  Shaders: the sky follows Lower detail at edges (D2R_DepthFog.fx, D2R_FogWorld.fxh, D2R_Sky.fxh,
//                  #738) and the corpse beam in D2R_Targeting.fxh (#740)
//   7  2026-12-24  NPC Talk / Trade menu and scrolling speech layouts at 1.5 times the size (install.py npc_dialog_layouts)
//   6  2026-12-21  Native ally health bars in d2r_vr_icons (prepare_icons.py cache v3)
//   5  2026-12-16  Weapon and shield geometry in d2r_vr_potions for blood stains: held shields, the full shield
//                  model cache (Necromancer heads, quality variants), asset-indexed melee geometry and animated
//                  flail parts (prepare_potions.py cache v7-v9)
//   4  2026-12-13  Voice helper with microphone monitoring before training
//   3  2026-12-08  D2RLoader 1.4.1-beta, from its GitHub release
//   2  2026-12-05  Depth-based grip targeting shaders, including D2R_GripSurface.fxh
//   1  2026-12-03  D2RLoader 1.4.0-beta, Control Flow Guard on for D2RLoader.exe (#649)
namespace framevr::setupgen {
inline constexpr int Current = 10;
// What the current generation needs that an older Setup did not put there, for the player.
inline constexpr const char* Needs = "Interface optimization, sky, corpse beam and lens culling shaders";

// The generation an install record says Setup installed: its "setup_generation" number, 0 when the record has none
// (every Setup before generations were recorded), -1 when there is no record.
inline int Recorded(std::string_view record, bool exists) {
	if (!exists) return -1;
	const auto key = record.find("\"setup_generation\"");
	if (key == std::string_view::npos) return 0;
	auto at = record.find(':', key);
	if (at == std::string_view::npos) return 0;
	++at;
	while (at < record.size() && (record[at] == ' ' || record[at] == '\t' || record[at] == '\r' || record[at] == '\n')) ++at;
	int value = 0;
	bool digits = false;
	while (at < record.size() && record[at] >= '0' && record[at] <= '9' && value < 100000) {
		value = value * 10 + (record[at] - '0');
		digits = true;
		++at;
	}
	return digits ? value : 0;
}
}
