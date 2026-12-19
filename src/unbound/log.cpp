#include <share.h>
#include "log.h"
#include <windows.h>
#include <cstdarg>
namespace unbound {
static constexpr long kMax = 4 * 1024 * 1024;
bool Logger::open(const std::wstring& dir) {
    const std::wstring p = dir + L"\\unbound.log";
    MoveFileExW(p.c_str(), (dir + L"\\unbound.prev.log").c_str(), MOVEFILE_REPLACE_EXISTING);
    f_ = _wfsopen(p.c_str(), L"w", _SH_DENYWR);
    bytes_ = 0;
    return f_ != nullptr;
}
void Logger::close() { if (f_) fclose(f_); f_ = nullptr; }
void Logger::write(const char* level, const char* text) {
    if (!f_ || bytes_ > kMax) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    bytes_ += fprintf(f_, "[%04d-%02d-%02d %02d:%02d:%02d.%03d] %s %s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
                      t.wMilliseconds, level, text);
    if (bytes_ > kMax) fprintf(f_, "log full: nothing more is written this run\n");
    fflush(f_);
}
void Logger::info(const char* fmt, ...) {
    char b[1024]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    write("INFO ", b);
}
void Logger::debug(const char* fmt, ...) {
    if (!debugOn) return;
    char b[1024]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    write("DEBUG", b);
}
}
