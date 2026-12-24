#pragma once
#include <cstddef>
#include <cstdint>
namespace D2RL {struct PluginContext;struct LocalizationService;}
// The kinds of the game's message lines (steamvr/message_lines.h) kept off the message panel.
namespace messagelines {
// The kinds left out from now on (framevr::messagelines::Hidden); 0: the game's list is the game's.
void Hide(unsigned kinds);
// UI thread: the texts in the game's language, asked for again when that changes.
void Refresh(const D2RL::PluginContext* context,const D2RL::LocalizationService* strings);
// A label's new text (area_banner.cpp's hook on the game's setter): true, leave it empty.
bool LeaveOut(const void* widget,const char* text,size_t size);
}
