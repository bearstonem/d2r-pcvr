#include "combat_events.h"
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <set>
#include <tuple>
#include <D2RLPlugin/context.h>
#include <D2RLPlugin/combat.h>
#include "logging.h"

namespace combatevents {
namespace {
using namespace D2RL;
const CombatService* combat = nullptr;

// Once a session per kind of event: what it is, and who to whom. At most 300 lines.
std::mutex toldMutex;
std::set<std::tuple<int, uint32_t, uint32_t, uint32_t, uint32_t>> told;
bool First(int kind, uint32_t a, uint32_t b, uint32_t from, uint32_t to) {
	std::lock_guard lock(toldMutex);
	return told.size() < 300 && told.insert({kind, a, b, from, to}).second;
}
const char* Kind(Lifecycle::UnitType type) {
	static const char* const names[] = {"player", "monster", "object", "missile", "item", "tile", "deleted"};
	const auto i = uint32_t(type);
	return i < sizeof names / sizeof names[0] ? names[i] : "none";
}
void Say(const char* line) { framevr::logging::Write(line); }

void __cdecl OnDamage(const PluginContext*, Combat::DamageEvent* e, void*) noexcept {
	if (e == nullptr || !First(0, uint32_t(e->type), 0, uint32_t(e->attacker.type), uint32_t(e->target.type))) return;
	static const char* const types[] = {"physical", "fire", "lightning", "cold", "magic", "poison"};
	const auto t = uint32_t(e->type);
	char line[240];
	std::snprintf(line, sizeof line, "Frame combat events: damage %s from %s (class %u) to %s (class %u): base %d, after resistance %d (1/256 life)",
	              t < 6 ? types[t] : "?", Kind(e->attacker.type), e->attacker.classId, Kind(e->target.type), e->target.classId, e->baseDamage, e->damage);
	Say(line);
}
void __cdecl OnItemEffect(const PluginContext*, Combat::ItemEffectEvent* e, void*) noexcept {
	if (e == nullptr || !First(1, e->handler, e->eventType, uint32_t(e->owner.type), uint32_t(e->target.type))) return;
	char line[260];
	std::snprintf(line, sizeof line, "Frame combat events: item effect handler %u (event %u) of %s (class %u) on %s (class %u): stat %u layer %u, args %d %d%s",
	              e->handler, e->eventType, Kind(e->owner.type), e->owner.classId, Kind(e->target.type), e->target.classId,
	              unsigned((e->argument >> 32) & 0xFFFF), unsigned(e->argument & 0xFFFFFFFF), e->arg1, e->arg2, e->damage ? ", with damage" : "");
	Say(line);
}
void __cdecl OnTimedState(const PluginContext*, Combat::TimedStateEvent* e, void*) noexcept {
	if (e == nullptr || !First(2, e->stateId, uint32_t(e->origin), uint32_t(e->source.type), uint32_t(e->target.type))) return;
	char line[260];
	std::snprintf(line, sizeof line, "Frame combat events: timed state %u (origin %u) from %s (class %u) on %s (class %u): skill %u level %d, stat %d value %d, "
	              "%d frames%s", e->stateId, uint32_t(e->origin), Kind(e->source.type), e->source.classId, Kind(e->target.type), e->target.classId,
	              e->skillId, e->level, e->statId, e->value, e->duration, e->hasExisting ? ", over an existing one" : "");
	Say(line);
}
void __cdecl OnProc(const PluginContext*, Combat::ProcCastEvent* e, void*) noexcept {
	if (e == nullptr || e->result != Combat::ProcResult::Pending || !First(3, e->handler, e->skillId, uint32_t(e->owner.type), uint32_t(e->target.type))) return;
	char line[220];
	std::snprintf(line, sizeof line, "Frame combat events: proc handler %u skill %u level %d (stat %u, %d%%) of %s (class %u) at %s (class %u)", e->handler,
	              e->skillId, e->level, e->statId, e->chance, Kind(e->owner.type), e->owner.classId, Kind(e->target.type), e->target.classId);
	Say(line);
}
void __cdecl OnReflected(const PluginContext*, Combat::ReflectedDamageEvent* e, void*) noexcept {
	if (e == nullptr || !First(4, e->handler, 0, uint32_t(e->owner.type), uint32_t(e->attacker.type))) return;
	char line[200];
	std::snprintf(line, sizeof line, "Frame combat events: reflected damage handler %u from %s (class %u) back at %s (class %u): %d (1/256 life)", e->handler,
	              Kind(e->owner.type), e->owner.classId, Kind(e->attacker.type), e->attacker.classId, e->damage);
	Say(line);
}
}  // namespace

void Init(const PluginContext* ctx) {
	constexpr uint32_t damageEnd = static_cast<uint32_t>(offsetof(CombatService, registerDamageListener) + sizeof(Combat::RegisterDamageListenerFn));
	if (ctx == nullptr || ctx->QueryService(&combat) != ServiceQueryResult::Success || !HasCombatServiceField(combat, damageEnd)) {
		combat = nullptr;
		Say("Frame combat events: D2RLoader has no combat service (1.4.0 adds it); combat's rules keep their hooks");
		return;
	}
	constexpr int32_t last = INT32_MIN;   // after every other listener: what the game finally uses
	Combat::ListenerHandle handle = Combat::InvalidHandle;
	int ok = 0;
	Combat::DamageListener damage{sizeof damage, 0, last, 0, &OnDamage, nullptr};
	ok += combat->registerDamageListener(ctx, &damage, &handle) == Combat::Result::Success;
	Combat::ItemEffectListener effect{sizeof effect, 0, last, Combat::AnyHandler, &OnItemEffect, nullptr};
	ok += combat->registerItemEffectListener(ctx, &effect, &handle) == Combat::Result::Success;
	Combat::TimedStateListener state{sizeof state, 0, last, Combat::AnyState, &OnTimedState, nullptr};
	ok += combat->registerTimedStateListener(ctx, &state, &handle) == Combat::Result::Success;
	Combat::ProcCastListener proc{sizeof proc, 0, last, 0, &OnProc, nullptr};
	ok += combat->registerProcCastListener(ctx, &proc, &handle) == Combat::Result::Success;
	Combat::ReflectedDamageListener reflected{sizeof reflected, 0, last, 0, &OnReflected, nullptr};
	ok += combat->registerReflectedDamageListener(ctx, &reflected, &handle) == Combat::Result::Success;
	char line[160];
	std::snprintf(line, sizeof line, "Frame combat events: D2RLoader's combat service: %d of 5 observers registered (once per kind of event in this log)", ok);
	Say(line);
}
}
