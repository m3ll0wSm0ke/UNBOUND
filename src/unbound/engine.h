// EngineFreedom: the weapon, area and friend checks that live in the game's engine, below its scripts.
// Adapted from Classic Mode of BBC Mods; see engine.cpp. GPL-3.0-or-later.
#pragma once
#include "natives.h"
#include "log.h"
namespace unbound {
struct EngineRules { bool zones = false, firing = false, melee = false, partner = false, story = false, mercy = false; };  // mercy: the partner can be hurt, not killed
class EngineFreedom {
public:
    explicit EngineFreedom(Logger& log) : log_(log) {}
    // Puts the hooks in, all switched off. Nothing is changed when the game's code is not the code this was made for.
    bool start(HMODULE module);
    bool active() const { return active_; }
    void set(const EngineRules& rules);  // takes effect at once, on every thread; firing and melee need zones
    void tick(unsigned long long now);   // script thread: writes the log, gives protection back
    void restore(const char* why);       // off, and everything put back
    void report();
    // Every frame: the dead double of the partner, or nothing. The player may go on shooting at it. ME: the player.
    void body(const Entity& ped, const Entity& me);
    static unsigned partnerHits();  // the player's hits that reached the partner
private:
    void drain();
    Logger& log_;
    bool active_ = false, canResolve_ = false;
    Entity body_;
    unsigned lines_ = 0;
};
}
