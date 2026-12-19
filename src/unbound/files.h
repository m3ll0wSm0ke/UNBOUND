// Safe file access shared by the config and the state store. No game or ViceHook code.
#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
namespace unbound {
enum class ReadResult { Ok, Missing, Error };
ReadResult readFile(const std::wstring& path, std::string& out);
// Writes PATH.tmp, flushes it to disk, then swaps it in. With BACKUPS > 0 the old file is kept as PATH.bak1..bakN.
// On failure the file at PATH is still the old one.
bool writeFileSafe(const std::wstring& path, const std::string& data, int backups);
uint32_t crc32(const std::string& data);
}
