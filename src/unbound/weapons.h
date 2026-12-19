// WeaponZoneFreedom: gives the player's weapons back where the game's scripts take them away. Reacts to the scripts' own
// calls and changes nothing else: reactions, witnesses and police are left as they are. Script thread only, except watched().
#pragma once
#include "natives.h"
#include "log.h"
namespace unbound {
struct WeaponRules { bool zones = false, firing = false, melee = false, log = false; };
class WeaponFreedom {
public:
    explicit WeaponFreedom(Logger& log) : log_(log) {}
    void start();
    // Every frame; cheap unless a script just changed something. ALLOWED: free roam, not a mission or loading.
    void update(const WeaponRules& rules, bool allowed, unsigned long long now);
    void restore(const char* why);
    void report();  // writes down everything known about why weapons may be blocked here
    static void watched(uint64_t id, const uint64_t* args, int argc, const uint64_t* ret);
    static constexpr int kFlags = 5;
private:
    void drain(bool log);
    void place(const char* what);
    Logger& log_;
    Entity me_;
    bool ours_[kFlags] = {};
    unsigned long long next_ = 0, pauseUntil_ = 0, windowAt_ = 0;
    unsigned inWindow_ = 0, lifted_ = 0, lines_ = 0;
    uint32_t weapon_ = 0;
};
}
