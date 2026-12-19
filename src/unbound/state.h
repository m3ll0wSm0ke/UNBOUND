// PersistenceManager: what UNBOUND remembers about characters, in its own versioned file. Never touches a game save.
#pragma once
#include <cstdint>
#include <map>
#include <string>
namespace unbound {
enum RecordFlags : uint32_t { kAttacked = 1, kKilled = 2, kRobbed = 4, kRestored = 8, kRecoveryFailed = 16 };
struct CharacterRecord {
    uint32_t model = 0, flags = 0, deaths = 0, restorations = 0;
    uint64_t changedUtc = 0;  // seconds since 1970
};
enum class LoadResult { Empty, Loaded, RecoveredFromBackup, Corrupt, NewerVersion, ReadError };
class StateStore {
public:
    static constexpr int kVersion = 1;
    static constexpr size_t kMaxRecords = 4096;
    explicit StateStore(std::wstring path) : path_(std::move(path)) {}
    LoadResult load();
    // FALSE, nothing written, when the disk refuses, or when the file there must not be replaced (a newer version's, or
    // one that could not be read).
    bool save();
    CharacterRecord* touch(uint32_t character);  // makes the record when new; null for 0 or when full
    const CharacterRecord* find(uint32_t character) const;
    void clear() { records_.clear(); }
    size_t size() const { return records_.size(); }
    bool writable() const { return writable_; }
    static std::string encode(const std::map<uint32_t, CharacterRecord>& r);
    static LoadResult decode(const std::string& text, std::map<uint32_t, CharacterRecord>& r);
private:
    std::wstring path_;
    std::map<uint32_t, CharacterRecord> records_;  // by character hash: entity references do not survive a reload
    bool writable_ = false;  // only after load()
};
}
