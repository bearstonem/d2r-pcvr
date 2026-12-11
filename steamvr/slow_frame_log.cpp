#include "slow_frame_log.h"
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

namespace framevr::slowframes {
namespace {
constexpr int KeepDays = 7;
constexpr uint64_t KeepBytes = 16ull << 20;     // the dated files together
constexpr uint64_t SessionBytes = 4ull << 20;   // this session's file
SRWLOCK g_lock = SRWLOCK_INIT;
HANDLE g_file = INVALID_HANDLE_VALUE;
bool g_tried = false;
uint64_t g_written = 0;
bool g_full = false;

uint64_t Ticks(const FILETIME& t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; }

// The logs folder logging::Start uses: beside the folder of this DLL (d2rloader\plugins -> d2rloader\logs).
std::wstring LogsFolder() {
    static const char anchor = 0;   // an address inside this DLL
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&anchor), &self))
        return {};
    wchar_t path[MAX_PATH];
    const DWORD len = GetModuleFileNameW(self, path, MAX_PATH);
    if (!len || len >= MAX_PATH) return {};
    std::wstring p(path);
    const auto last = p.find_last_of(L"\\/");
    if (last == p.npos) return {};
    p.resize(last);
    const auto parent = p.find_last_of(L"\\/");
    if (parent == p.npos) return {};
    p.resize(parent + 1);
    p += L"logs";
    CreateDirectoryW(p.c_str(), nullptr);
    return p;
}

void Append(std::string& note, const char* text) {
    note += note.empty() ? "Frame diagnostics: " : "; ";
    note += text;
}

// The last session's file put aside as a dated one, and the dated ones past a week or 16 MB removed.
void Keep(const std::wstring& folder, const std::wstring& current, std::string& note) {
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (GetFileAttributesExW(current.c_str(), GetFileExInfoStandard, &info) && !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
        (info.nFileSizeHigh || info.nFileSizeLow)) {
        FILETIME local{};
        SYSTEMTIME t{};
        FileTimeToLocalFileTime(&info.ftLastWriteTime, &local);
        FileTimeToSystemTime(&local, &t);
        bool moved = false;
        wchar_t name[96];
        for (int n = 1; n <= 9 && !moved; ++n) {
            std::swprintf(name, 96, n > 1 ? L"d2r-slow-frames.%04u-%02u-%02u_%02u-%02u-%02u-%d.log" : L"d2r-slow-frames.%04u-%02u-%02u_%02u-%02u-%02u.log",
                          t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, n);
            if (MoveFileExW(current.c_str(), (folder + L"\\" + name).c_str(), 0)) moved = true;
            else if (GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_FILE_EXISTS) break;
        }
        if (moved) {
            std::string text = "the last slow-frame log is kept as ";
            for (const wchar_t* c = name; *c; ++c) text += char(*c);
            Append(note, text.c_str());
        } else Append(note, "the last slow-frame log could not be put aside; new lines are added to it");
    }
    struct Found { std::wstring path; uint64_t size, written; };
    std::vector<Found> found;
    WIN32_FIND_DATAW d{};
    const HANDLE find = FindFirstFileW((folder + L"\\d2r-slow-frames.*.log").c_str(), &d);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring n = d.cFileName;
            // Checked by hand too: Windows also matches the pattern against 8.3 short names.
            if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n.size() <= 20 || _wcsnicmp(n.c_str(), L"d2r-slow-frames.", 16) != 0 ||
                _wcsicmp(n.c_str() + n.size() - 4, L".log") != 0)
                continue;
            found.push_back({folder + L"\\" + n, (uint64_t(d.nFileSizeHigh) << 32) | d.nFileSizeLow, Ticks(d.ftLastWriteTime)});
        } while (FindNextFileW(find, &d));
        FindClose(find);
    }
    std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.written > b.written; });
    FILETIME nowFt{};
    GetSystemTimeAsFileTime(&nowFt);
    const uint64_t now = Ticks(nowFt), week = uint64_t(KeepDays) * 24 * 60 * 60 * 10000000ull;
    uint64_t total = 0;
    int removed = 0;
    for (size_t i = 0; i < found.size(); ++i) {
        const auto& f = found[i];
        if (i == 0) { total = f.size; continue; }   // the newest stays
        const bool old = now > f.written && now - f.written > week;
        if (old || f.size > KeepBytes || total > KeepBytes - f.size) { if (DeleteFileW(f.path.c_str())) ++removed; continue; }
        total += f.size;
    }
    if (removed) {
        char text[120];
        std::snprintf(text, sizeof text, "%d older slow-frame log%s removed (kept: %d days, 16 MB together)", removed,
                      removed == 1 ? "" : "s", KeepDays);
        Append(note, text);
    }
}

bool WriteLocked(const char* text, size_t size) {
    DWORD done = 0;
    if (!WriteFile(g_file, text, DWORD(size), &done, nullptr) || done != size) return false;
    g_written += done;
    return true;
}
}

bool Open(std::string& note) {
    AcquireSRWLockExclusive(&g_lock);
    if (!g_tried) {
        g_tried = true;
        const std::wstring folder = LogsFolder();
        if (folder.empty()) Append(note, "the logs folder was not found; slow frames go to this log");
        else {
            const std::wstring current = folder + L"\\d2r-slow-frames.log";
            Keep(folder, current, note);
            g_file = CreateFileW(current.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (g_file == INVALID_HANDLE_VALUE) {
                char text[120];
                std::snprintf(text, sizeof text, "d2r-slow-frames.log could not be opened (error %lu); slow frames go to this log",
                              GetLastError());
                Append(note, text);
            } else {
                LARGE_INTEGER size{};
                if (GetFileSizeEx(g_file, &size)) g_written = uint64_t(size.QuadPart);
            }
        }
    }
    const bool open = g_file != INVALID_HANDLE_VALUE;
    ReleaseSRWLockExclusive(&g_lock);
    return open;
}

bool IsOpen() {
    AcquireSRWLockShared(&g_lock);
    const bool open = g_file != INVALID_HANDLE_VALUE;
    ReleaseSRWLockShared(&g_lock);
    return open;
}

bool Write(const char* line) {
    AcquireSRWLockExclusive(&g_lock);
    bool ok = g_file != INVALID_HANDLE_VALUE;
    if (ok && !g_full) {
        SYSTEMTIME t{};
        GetLocalTime(&t);
        char text[600];
        int n = std::snprintf(text, sizeof text, "[%04u-%02u-%02u %02u:%02u:%02u.%03u] %s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour,
                              t.wMinute, t.wSecond, t.wMilliseconds, line ? line : "");
        if (n < 0) n = 0;
        if (n >= int(sizeof text)) { n = int(sizeof text) - 1; text[n - 2] = '\r'; text[n - 1] = '\n'; }
        if (g_written + uint64_t(n) > SessionBytes) {
            static const char full[] = "Slow-frame log full for this session (4 MB); no more lines until the next start\r\n";
            WriteLocked(full, sizeof full - 1);
            g_full = true;
        } else ok = WriteLocked(text, size_t(n));
    }
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}
}
