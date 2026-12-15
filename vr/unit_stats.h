#pragma once
#include <cstdint>
#include "sigscan.h"

// A unit's stats as the game uses them, through D2RLoader's stat service when the loader has one (D2RLoader 1.4.0,
// PluginSDK 0.4.0 StatService::readUnitStat, the Effective value: every bonus and rule), else through the game's own
// reader at its address, as before. Each D2RLoader build detours that reader anew: 1.4.0 moved its jump, and the orbs
// emptied and melee stopped until the jump was accepted (owner 2026-12-03; issue #652). Header-only apart from Init,
// so the units compiled into tests need nothing more than sigscan.
namespace D2RL { struct PluginContext; }
namespace unitstats {
// readUnitStat's calling shape (context, unit, stat, layer, value kind, out) -> result, 0 = success.
using ReadFn = uint32_t(__cdecl*)(const void* context, void* unit, uint32_t stat, uint32_t layer, uint32_t kind, int32_t* value) noexcept;
inline const void* context = nullptr;
inline ReadFn read = nullptr;   // set at load by Init when D2RLoader has the stat service
inline constexpr uint32_t Effective = 1;   // D2RL::Stats::ValueKind::Effective
// The game's GetStat(unit, stat, layer): nativeui::abi::StatRva, combat's GetStatRva.
inline constexpr uint64_t GameReaderRva = 0x2f5020;

void Init(const D2RL::PluginContext* ctx);   // unit_stats.cpp: the service, and which path is used
inline bool Service() { return read != nullptr; }

// The value the game uses for stat (at layer) of unit. The same signature as the game's own reader, so it stands in
// for it wherever that was called; callers keep their own fault guards.
inline int __cdecl GetStat(uintptr_t unit, int stat, int layer) noexcept {
	if (read != nullptr && unit > 0x10000) {
		int32_t value = 0;
		if (read(context, reinterpret_cast<void*>(unit), uint32_t(stat), uint32_t(layer), Effective, &value) == 0) return value;
	}
	const auto game = reinterpret_cast<int (*)(uintptr_t, int, int)>(d2rsig::Addr(GameReaderRva));
	return game != nullptr ? game(unit, stat, layer) : 0;
}
}
