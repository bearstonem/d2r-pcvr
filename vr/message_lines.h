#pragma once
#include <cstddef>
#include <cstdint>
namespace D2RL {struct PluginContext;struct LocalizationService;}
// The kinds of the game's message lines (steamvr/message_lines.h) kept off the message panel.
namespace messagelines {
// The kinds left out from now on (framevr::messagelines::Hidden); 0: the game's list is the game's.
void Hide(unsigned kinds);
// Just before a mercenary's voice line is played: the line the game prints for it gets the mercenary's name.
void MercenarySpeaks(const char* name);
// UI thread: the hook on the game's list, then the texts in the game's language, asked for again when that changes.
void Refresh(const D2RL::PluginContext* context,const D2RL::LocalizationService* strings);
}
