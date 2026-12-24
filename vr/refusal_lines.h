#pragma once
#include <cstddef>
#include <cstdint>
namespace D2RL {struct PluginContext;struct LocalizationService;}
// The character's refusals kept off the message panel (steamvr/refusal_lines.h).
namespace refusallines {
// Whether the message panel is in use this frame: off, the game's list is the game's.
void Hide(bool on);
// UI thread: the lines in the game's language, asked for again when that changes.
void Refresh(const D2RL::PluginContext* context,const D2RL::LocalizationService* strings);
// A label's new text (area_banner.cpp's hook on the game's setter): true, leave it empty.
bool Hidden(const char* text,size_t size);
}
