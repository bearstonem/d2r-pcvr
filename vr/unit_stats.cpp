#include "unit_stats.h"
#include <cstddef>
#include <D2RLPlugin/context.h>
#include <D2RLPlugin/stats.h>
#include "logging.h"

namespace unitstats {
static_assert(sizeof(D2RL::Stats::ValueKind) == sizeof(uint32_t) && sizeof(D2RL::Stats::Result) == sizeof(uint32_t));
static_assert(uint32_t(D2RL::Stats::ValueKind::Effective) == Effective && uint32_t(D2RL::Stats::Result::Success) == 0);

void Init(const D2RL::PluginContext* ctx) {
	say = [](const char* line) { framevr::logging::Write(line); };
	const D2RL::StatService* stats = nullptr;
	constexpr uint32_t readEnd = static_cast<uint32_t>(offsetof(D2RL::StatService, readUnitStat) + sizeof(D2RL::Stats::ReadUnitStatFn));
	if (ctx != nullptr && ctx->QueryService(&stats) == D2RL::ServiceQueryResult::Success && D2RL::HasStatServiceField(stats, readEnd) &&
	    stats->readUnitStat != nullptr) {
		context = ctx;
		// The same calling shape: its value kind and result are 32-bit enums (asserted above).
		read = reinterpret_cast<ReadFn>(stats->readUnitStat);
		framevr::logging::Write("Frame stats: units' stats read through D2RLoader's stat service (the game's own reader only without it)");
	} else {
		read = nullptr;
		framevr::logging::Write("Frame stats: D2RLoader has no stat service; units' stats read through the game's own reader");
	}
}
}
