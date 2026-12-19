#include "state.h"
#include "files.h"
#include <cstdio>
#include <sstream>
namespace unbound {
static constexpr int kBackups = 3;
std::string StateStore::encode(const std::map<uint32_t, CharacterRecord>& r) {
    std::string s = "UNBOUND-STATE " + std::to_string(kVersion) + "\n";
    char line[128];
    for (const auto& [id, c] : r) {
        snprintf(line, sizeof line, "C %08x %08x %08x %u %u %llu\n", id, c.model, c.flags, c.deaths, c.restorations,
                 (unsigned long long)c.changedUtc);
        s += line;
    }
    snprintf(line, sizeof line, "END %zu %08x\n", r.size(), crc32(s));
    return s + line;
}
LoadResult StateStore::decode(const std::string& text, std::map<uint32_t, CharacterRecord>& r) {
    r.clear();
    int version = 0;
    if (sscanf_s(text.c_str(), "UNBOUND-STATE %d", &version) != 1 || version < 1) return LoadResult::Corrupt;
    if (version > kVersion) return LoadResult::NewerVersion;
    const size_t end = text.rfind("\nEND ");
    if (end == std::string::npos) return LoadResult::Corrupt;
    const std::string body = text.substr(0, end + 1);
    size_t count = 0;
    unsigned crc = 0;
    if (sscanf_s(text.c_str() + end + 1, "END %zu %x", &count, &crc) != 2 || crc != crc32(body)) return LoadResult::Corrupt;
    std::istringstream in(body);
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        unsigned id = 0;
        CharacterRecord c;
        unsigned long long t = 0;
        if (sscanf_s(line.c_str(), "C %x %x %x %u %u %llu", &id, &c.model, &c.flags, &c.deaths, &c.restorations, &t) != 6 || !id ||
            r.size() >= kMaxRecords) { r.clear(); return LoadResult::Corrupt; }
        c.changedUtc = t;
        r[id] = c;
    }
    if (r.size() == count) return LoadResult::Loaded;
    r.clear();
    return LoadResult::Corrupt;
}
LoadResult StateStore::load() {
    records_.clear();
    writable_ = false;
    std::string text;
    const ReadResult main = readFile(path_, text);
    if (main == ReadResult::Error) return LoadResult::ReadError;
    if (main == ReadResult::Ok) {
        const LoadResult d = decode(text, records_);
        if (d == LoadResult::NewerVersion) return d;
        if (d == LoadResult::Loaded) { writable_ = true; return d; }
        // Keep the damaged file for a look, and out of the backups' rotation.
        if (!MoveFileExW(path_.c_str(), (path_ + L".corrupt").c_str(), MOVEFILE_REPLACE_EXISTING)) return LoadResult::ReadError;
    }
    bool anyBackup = false;
    for (int i = 1; i <= kBackups; i++) {
        const ReadResult b = readFile(path_ + L".bak" + std::to_wstring(i), text);
        if (b == ReadResult::Missing) continue;
        anyBackup = true;
        if (b == ReadResult::Ok && decode(text, records_) == LoadResult::Loaded) {
            writable_ = true;
            return LoadResult::RecoveredFromBackup;
        }
    }
    records_.clear();
    writable_ = true;
    return main == ReadResult::Missing && !anyBackup ? LoadResult::Empty : LoadResult::Corrupt;
}
bool StateStore::save() { return writable_ && writeFileSafe(path_, encode(records_), kBackups); }
CharacterRecord* StateStore::touch(uint32_t id) {
    const auto it = records_.find(id);
    if (it != records_.end()) return &it->second;
    return !id || records_.size() >= kMaxRecords ? nullptr : &records_[id];
}
const CharacterRecord* StateStore::find(uint32_t id) const {
    const auto it = records_.find(id);
    return it == records_.end() ? nullptr : &it->second;
}
}
