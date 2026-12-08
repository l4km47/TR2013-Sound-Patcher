#include "common.h"
#include <cstdio>
#include <cstdarg>
#include <mutex>
#include <share.h>

static FILE* g_log = nullptr;
static std::mutex g_logMutex;

void LogInit(const std::wstring& path) {
    // _SH_DENYNO so the log can be read while the game is running
    g_log = _wfsopen(path.c_str(), L"w", _SH_DENYNO);
}

void Log(const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (!g_log) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_log, "%02d:%02d:%02d.%03d  ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}
