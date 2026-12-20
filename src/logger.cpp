#include "oasis/logger.h"
#include <windows.h>
#include <time.h>
#include <stdarg.h>
#include <string>
#include <sstream>
#include <sys/stat.h>

FILE* Logger::s_file = nullptr;
std::mutex Logger::s_mutex;
double Logger::s_startSeconds = 0.0;
std::wstring Logger::s_path;
uint64_t Logger::s_maxSize = 0;

FILE* Logger::s_candFile = nullptr;
std::mutex Logger::s_candMutex;
std::wstring Logger::s_candPath;

FILE* Logger::s_nsFile = nullptr;
std::mutex Logger::s_nsMutex;
std::wstring Logger::s_nsPath;

static double now_seconds() {
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)freq.QuadPart;
}

static std::string timestamp_now() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[64];
    snprintf(buf, sizeof(buf), "[%02d:%02d:%02d.%03d]",
             st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return std::string(buf);
}

std::string Logger::pid_tid_prefix() {
    DWORD pid = GetCurrentProcessId();
    DWORD tid = GetCurrentThreadId();
    char buf[64];
    snprintf(buf, sizeof(buf), "[%lu:%lu] ", (unsigned long)pid, (unsigned long)tid);
    return std::string(buf);
}

uint64_t Logger::file_size() {
    if (!s_file) return 0;
    struct _stat st;
    if (_wstat(s_path.c_str(), &st) == 0)
        return (uint64_t)st.st_size;
    return 0;
}

void Logger::rotate() {
    if (!s_file) return;
    fflush(s_file);
    fclose(s_file);
    s_file = nullptr;

    std::wstring rotated = s_path + L".1";
    MoveFileExW(s_path.c_str(), rotated.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    errno_t err = _wfopen_s(&s_file, s_path.c_str(), L"a");
    if (err == 0 && s_file) {
        setvbuf(s_file, nullptr, _IONBF, 0);
    }
}

void Logger::CheckRotate() {
    if (s_maxSize == 0 || !s_file) return;
    if (file_size() >= s_maxSize) {
        rotate();
    }
}

bool Logger::Open(const std::wstring& path, uint64_t max_size_bytes) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_file) return true;
    s_path = path;
    s_maxSize = max_size_bytes;
    s_startSeconds = now_seconds();
    errno_t err = _wfopen_s(&s_file, path.c_str(), L"a");
    if (err != 0 || !s_file) {
        s_file = nullptr;
        return false;
    }
    setvbuf(s_file, nullptr, _IONBF, 0);
    return true;
}

void Logger::Close() {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_file) {
        fflush(s_file);
        fclose(s_file);
        s_file = nullptr;
    }
}

bool Logger::IsOpen() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_file != nullptr;
}

void Logger::Log(const char* level, const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_file) return;
    CheckRotate();
    if (!s_file) return;

    fprintf(s_file, "%s [%s] %s", timestamp_now().c_str(), level, pid_tid_prefix().c_str());

    va_list args;
    va_start(args, fmt);
    char msg[4096];
    int n = vsnprintf_s(msg, sizeof(msg), fmt, args);
    va_end(args);
    if (n < 0) n = 0;
    if (n >= (int)sizeof(msg)) n = (int)sizeof(msg) - 1;
    msg[n] = '\0';

    double rel = now_seconds() - s_startSeconds;
    fprintf(s_file, "%s (t=+%.3fs)\n", msg, rel);
    fflush(s_file);
}

void Logger::LogRel(const char* level, double seconds, const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_file) return;
    CheckRotate();
    if (!s_file) return;

    fprintf(s_file, "%s [%s] %s", timestamp_now().c_str(), level, pid_tid_prefix().c_str());

    va_list args;
    va_start(args, fmt);
    char msg[4096];
    int n = vsnprintf_s(msg, sizeof(msg), fmt, args);
    va_end(args);
    if (n < 0) n = 0;
    if (n >= (int)sizeof(msg)) n = (int)sizeof(msg) - 1;
    msg[n] = '\0';

    fprintf(s_file, "%s (t=+%.3fs)\n", msg, seconds);
    fflush(s_file);
}

void Logger::LogRaw(const std::string& line) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_file) return;
    CheckRotate();
    if (!s_file) return;

    fprintf(s_file, "%s\n", line.c_str());
    fflush(s_file);
}

// ---- Candidates log ----

bool Logger::OpenCandidatesLog(const std::wstring& path) {
    std::lock_guard<std::mutex> lock(s_candMutex);
    if (s_candFile) return true;
    s_candPath = path;
    errno_t err = _wfopen_s(&s_candFile, path.c_str(), L"a");
    if (err != 0 || !s_candFile) {
        s_candFile = nullptr;
        return false;
    }
    setvbuf(s_candFile, nullptr, _IONBF, 0);
    return true;
}

void Logger::LogCandidate(const std::string& entry) {
    std::lock_guard<std::mutex> lock(s_candMutex);
    if (!s_candFile) return;
    fprintf(s_candFile, "%s\n", entry.c_str());
    fflush(s_candFile);
}

bool Logger::IsCandidatesOpen() {
    std::lock_guard<std::mutex> lock(s_candMutex);
    return s_candFile != nullptr;
}

// ---- Nameserver shape log ----

bool Logger::OpenNameserverLog(const std::wstring& path) {
    std::lock_guard<std::mutex> lock(s_nsMutex);
    if (s_nsFile) return true;
    s_nsPath = path;
    errno_t err = _wfopen_s(&s_nsFile, path.c_str(), L"a");
    if (err != 0 || !s_nsFile) {
        s_nsFile = nullptr;
        return false;
    }
    setvbuf(s_nsFile, nullptr, _IONBF, 0);
    return true;
}

void Logger::LogNameserverEntry(const std::string& entry) {
    std::lock_guard<std::mutex> lock(s_nsMutex);
    if (!s_nsFile) return;
    fprintf(s_nsFile, "%s\n", entry.c_str());
    fflush(s_nsFile);
}

bool Logger::IsNameserverOpen() {
    std::lock_guard<std::mutex> lock(s_nsMutex);
    return s_nsFile != nullptr;
}
