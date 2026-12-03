#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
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
// What the reads cost, said every ten seconds (owner 2026-12-03: slower under D2RLoader 1.4.0 - is the service a part?).
inline std::atomic<uint64_t> serviceReads{0}, serviceTicks{0}, gameReads{0}, reportAt{0};
inline void (*say)(const char*) = nullptr;   // the plugin's log, set by Init (tests link no logging)
inline void ReportCost() noexcept {
	const uint64_t now = GetTickCount64(), due = reportAt.load(std::memory_order_relaxed);
	uint64_t expected = due;
	if (now < due || !reportAt.compare_exchange_strong(expected, now + 10000)) return;
	if (due == 0 || say == nullptr) return;   // the first call only starts the clock
	LARGE_INTEGER frequency{};
	QueryPerformanceFrequency(&frequency);
	const uint64_t reads = serviceReads.exchange(0), ticks = serviceTicks.exchange(0), game = gameReads.exchange(0);
	const double ms = frequency.QuadPart ? 1000.0 * double(ticks) / double(frequency.QuadPart) : 0;
	char line[200];
	std::snprintf(line, sizeof line, "Frame stats: ten seconds: %.0f reads a second through D2RLoader's stat service, %.2f ms a second (%.2f us each); %.0f through the game's reader",
	              reads / 10.0, ms / 10.0, reads ? 1000.0 * ms / double(reads) : 0.0, game / 10.0);
	say(line);
}
inline int __cdecl GetStat(uintptr_t unit, int stat, int layer) noexcept {
	ReportCost();
	if (read != nullptr && unit > 0x10000) {
		int32_t value = 0;
		LARGE_INTEGER a{}, b{};
		QueryPerformanceCounter(&a);
		const bool ok = read(context, reinterpret_cast<void*>(unit), uint32_t(stat), uint32_t(layer), Effective, &value) == 0;
		QueryPerformanceCounter(&b);
		serviceTicks.fetch_add(uint64_t(b.QuadPart - a.QuadPart), std::memory_order_relaxed);
		serviceReads.fetch_add(1, std::memory_order_relaxed);
		if (ok) return value;
	}
	gameReads.fetch_add(1, std::memory_order_relaxed);
	const auto game = reinterpret_cast<int (*)(uintptr_t, int, int)>(d2rsig::Addr(GameReaderRva));
	return game != nullptr ? game(unit, stat, layer) : 0;
}
}
