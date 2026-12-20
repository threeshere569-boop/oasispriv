#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <mutex>

// Minimal thread-safe file logger with timestamps.
// Writes one line per call. Safe to call from multiple threads.
// Supports size-capped rotation: when the log exceeds max_size_bytes,
// it is renamed to <name>.1 and a fresh log is started.
// Every line is prefixed with [HH:MM:SS.mmm] [PID:TID].
class Logger {
public:
    // Open/create the log file next to the DLL. Accepts a wide path.
    // max_size_bytes: if > 0, rotate when the file exceeds this size.
    // Returns false on failure.
    static bool Open(const std::wstring& path, uint64_t max_size_bytes = 0);

    static void Close();

    // Write a formatted log line with a [HH:MM:SS.mmm] [PID:TID] timestamp.
    static void Log(const char* level, const char* fmt, ...);

    // Write a line with a relative timestamp (seconds.milliseconds since Open).
    static void LogRel(const char* level, double seconds, const char* fmt, ...);

    static void LogRaw(const std::string& line);

    static bool IsOpen();

    // Candidates log (oasis_candidates.log): name-only entries, no values.
    static bool OpenCandidatesLog(const std::wstring& path);
    static void LogCandidate(const std::string& entry);
    static bool IsCandidatesOpen();

    // Nameserver shape log (oasis_nameserver_shape.log): name+type only.
    static bool OpenNameserverLog(const std::wstring& path);
    static void LogNameserverEntry(const std::string& entry);
    static bool IsNameserverOpen();

    // Check current file size; rotate if over the cap.
    static void CheckRotate();

private:
    static FILE* s_file;
    static std::mutex s_mutex;
    static double s_startSeconds;
    static std::wstring s_path;
    static uint64_t s_maxSize;

    static FILE* s_candFile;
    static std::mutex s_candMutex;
    static std::wstring s_candPath;

    static FILE* s_nsFile;
    static std::mutex s_nsMutex;
    static std::wstring s_nsPath;

    static uint64_t file_size();
    static void rotate();

    // Format the PID/TID prefix: "[1234:5678] "
    static std::string pid_tid_prefix();
};
