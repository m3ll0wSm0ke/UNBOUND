// DiagnosticLogger: UNBOUND\logs\unbound.log, the last run's kept as unbound.prev.log, capped in size. Script thread only.
#pragma once
#include <cstdio>
#include <string>
namespace unbound {
class Logger {
public:
    ~Logger() { close(); }
    bool open(const std::wstring& dir);
    void close();
    void info(const char* fmt, ...);
    void debug(const char* fmt, ...);  // only with debug logging on
    bool debugOn = false;
private:
    void write(const char* level, const char* text);
    FILE* f_ = nullptr;
    long bytes_ = 0;
};
}
