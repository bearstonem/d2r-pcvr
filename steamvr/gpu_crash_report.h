#pragma once
// GPU crash report: D3D12's Device Removed Extended Data (DRED), for the crashes where the GPU stops answering,
// Windows resets the driver (TDR) and the game's device is lost. Without it the log shows only the result (a
// whole-process freeze of 2-4 s, then a crash on a null mapping); with it the report names the GPU work that was
// running when it stopped (the last finished operation of every command list that did not finish, and the game's own
// event names around it) and, when the GPU read or wrote freed memory, the address and the kinds of the objects there.
//
// [debug] gpu_crash_report (d2r_pcvr.ini; VR Settings > Graphics > Diagnostics > GPU crash report): 0 by default, 1 on.
// Read once at start: DRED has to be on before the game makes its device. Its cost is the D3D12 runtime's own
// bookkeeping: a few percent of the GPU (Microsoft's figure, 2-5% in large engines), a little on resource creation.
//
// The report goes to the frame log and, written at once from this module's own thread, to d2r-gpu-crash.log in the
// same folder: the frame log's writer can lose its last quarter second when the game crashes right after.
#include <windows.h>
#include <string>
#include <vector>

struct ID3D12Device;
struct ID3D12GraphicsCommandList;

namespace framevr::gpucrash {
using LogFn = void (*)(const char*);
// Before the game's D3D12 device exists (the plugin's load, before ReShade). plugin is this DLL, for the logs folder.
void Enable(bool on, HMODULE plugin, LogFn log);
// Every present, with the game's native device: cheap after the first call for a device. Arms a fence that D3D12
// completes when the device is removed, and a thread that waits for it and writes the report once.
void Watch(ID3D12Device* device);
// Whether DRED was switched on at this start (the setting takes effect at the next start).
bool Active();
// Whether this start asked for it ([debug] gpu_crash_report=1 when the plugin loaded), whether or not D3D12 allowed it.
bool Requested();
// What the next start will read: [debug] gpu_crash_report as the plugin reads it at load, noted each time the ini is
// read (LoadSettings). For Diagnostics' state line: logging now, or only after a restart.
void NoteSetting(bool on);
bool NextStart();
// A marker in a command list, kept with its breadcrumbs (the report shows it by the operation it precedes): only while
// the report is on, so a list carries nothing extra otherwise. text: a literal (D3D12 copies it).
void Marker(ID3D12GraphicsCommandList* list, const wchar_t* text);
// A D3D12 call of the mod's own that failed (what: a literal naming the call and its list; hr: its result), from any
// thread, whether the report is on or not. Only kept (the first and the latest few, with the time): the report's
// verdict line says whether the mod had a failed call before the device was lost. The caller logs it as before.
void NoteModError(const char* what, long hr);
// VR Settings > Diagnostics > Show advanced stats: graphics memory (the game's card, DXGI's budget), the shared
// memory the card uses and the game process's own, a line each. Read only; the card is known after the first frame.
std::vector<std::string> StatsLines();
}
