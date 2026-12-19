// PlaceFreedom: what is still missing in calm places (clubs, bars, shops, neighbourhoods) once the weapons work there.
// The player can run, the people there notice an attack, and adults can be hurt. Goes by the rules the game puts on the
// place, not by a list of places. Off in missions; everything is put back on leaving. Script thread only, except the hook.
#pragma once
#include "natives.h"
#include "log.h"
#include <map>
#include <utility>
#include <vector>
namespace unbound {
struct PlaceRules { bool move = false, people = false, story = false; };  // story: protected characters too
class PlaceFreedom {
public:
    explicit PlaceFreedom(Logger& log) : log_(log) {}
    void start(HMODULE module);  // only when the engine level runs: the same proof that the address fits
    void update(const PlaceRules& rules, const std::vector<Entity>& copies, unsigned long long now);  // every frame
    void restore(const char* why);
private:
    struct Person { bool hurt = false, told = false, woken = false, unblocked = false, sent = false; unsigned long long hurtAt = 0, wokenAt = 0; };
    void move(bool on);
    void look(const PlaceRules& rules, const std::vector<Entity>& copies, unsigned long long now);
    void calm(const char* why);
    void describe(const char* what, const Entity& ped);
    Logger& log_;
    Entity me_;
    std::map<std::pair<uint64_t, uint64_t>, Person> people_;
    std::map<uint64_t, bool> models_;  // marked people whose model is written down already
    bool moving_ = false;
    unsigned long long next_ = 0, hereAt_ = 0, troubleAt_ = 0;
    unsigned lines_ = 0;
};
}
