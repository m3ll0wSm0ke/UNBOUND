// PartnerCover: the game's scripts end the game ("WASTED") when the other lead dies, also when the player killed them in
// free roam. While this is on, a script that asks whether the other lead is dead hears "no". The player's own death, the
// engine, other plugins and missions always get the true answer. Script thread only, except the hooks.
#pragma once
#include "natives.h"
#include "log.h"
namespace unbound {
class PartnerCover {
public:
    explicit PartnerCover(Logger& log) : log_(log) {}
    void start(HMODULE module);
    void frame(bool on);     // every frame: at once off when the player becomes the one covered
    void tick(bool on);      // a few times a second: whom to cover, and the log
    void leave(bool revive);  // free roam ends. REVIVE: a dead partner is brought back first, since a mission may need them
    void restore(const char* why);
    const Entity& partner() const { return ped_; }
    uint32_t character() const { return lead_; }
    static void noSwap(bool on);  // the swap hears that the partner is busy
    static bool swapAsked();      // a swap began all the same
    static void watched(uint64_t id, const uint64_t* args, int argc, const uint64_t* ret);
private:
    Logger& log_;
    Entity ped_, pc_;
    uint32_t lead_ = 0;
    bool ready_ = false;
    unsigned lines_ = 0;
};
}
