#pragma once
namespace D2RL { struct PluginContext; }

// D2RLoader 1.4.0's combat service (PluginSDK 0.4.0 combat.h), first as an observer (#652 part 2): which damage,
// item-effect, timed-state, proc and reflected-damage events the game sends during a fight, logged once per kind
// (owner 2026-12-03). Combat's own rules - the scaled monster hit, Defense lost per hit, Life Tap's heal and the
// prevent-heal curse on a gated swing - still use their hooks (combat.cpp); the log tells which event each maps to.
namespace combatevents {
void Init(const D2RL::PluginContext* ctx);   // at load: the listeners, lowest priority, observing only
}
