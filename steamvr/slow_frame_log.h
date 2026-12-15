#pragma once
// d2r-slow-frames.log: the lines of VR Settings > Graphics > Diagnostics > Log slow frames ([debug] log_slow_frames),
// in their own file beside the frame log and the GPU crash report (d2rloader\logs), for a user to send on its own.
// Only this file's own rule (the frame log keeps its rule, logging.cpp): the first time Log slow frames is on in a
// session, the last session's file becomes a dated one, d2r-slow-frames.2026-12-11_21-04-37.log (the time it was
// last written), and dated files go when older than a week, or the oldest while they pass 16 MB together. The newest
// is always kept. A session's file stops at 4 MB (at most one line a second: some 0.8 MB an hour).
#include <string>

namespace framevr::slowframes {
// Once Log slow frames is on (not on the XR thread: it moves and deletes files). Again in the same session: the same
// file goes on. False when the file cannot be opened: the lines then go to the frame log. note: what was kept or
// removed, or why the file could not be opened, for the frame log; empty when there is nothing to say.
bool Open(std::string& note);
// One line, with the local time in front as the frame log has it. False when the file is not open: the caller logs
// the line in the frame log instead. Kept in the system's file cache, not flushed: a game crash does not lose it.
bool Write(const char* line);
// Whether d2r-slow-frames.log is open (Open succeeded this session): for Diagnostics' state line.
bool IsOpen();
}
