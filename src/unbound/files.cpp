#include "files.h"
namespace unbound {
ReadResult readFile(const std::wstring& path, std::string& out) {
    out.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? ReadResult::Missing : ReadResult::Error;
    }
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart <= 16 * 1024 * 1024;
    if (ok && size.QuadPart) {
        out.resize((size_t)size.QuadPart);
        DWORD got = 0;
        ok = ReadFile(h, &out[0], (DWORD)out.size(), &got, nullptr) && got == out.size();
    }
    CloseHandle(h);
    if (!ok) out.clear();
    return ok ? ReadResult::Ok : ReadResult::Error;
}
bool writeFileSafe(const std::wstring& path, const std::string& data, int backups) {
    const std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = WriteFile(h, data.data(), (DWORD)data.size(), &put, nullptr) && put == data.size() && FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) { DeleteFileW(tmp.c_str()); return false; }
    if (backups > 0 && GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
        for (int i = backups; i > 1; i--)
            MoveFileExW((path + L".bak" + std::to_wstring(i - 1)).c_str(), (path + L".bak" + std::to_wstring(i)).c_str(),
                        MOVEFILE_REPLACE_EXISTING);
        if (!CopyFileW(path.c_str(), (path + L".bak1").c_str(), FALSE)) { DeleteFileW(tmp.c_str()); return false; }
    }
    if (MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(tmp.c_str());
    return false;
}
uint32_t crc32(const std::string& data) {
    uint32_t c = 0xFFFFFFFFu;
    for (unsigned char b : data) {
        c ^= b;
        for (int i = 0; i < 8; i++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}
}
