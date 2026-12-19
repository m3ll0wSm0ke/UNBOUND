// StoryCharacterTracker and the story part of NPCProtectionManager: characters the game keeps from being killed, through
// the game's own switch for it. The other lead is CompanionUnlock's. Script thread only.
#pragma once
#include "natives.h"
#include "log.h"
#include "state.h"
#include <map>
#include <vector>
#include <memory>
namespace unbound {
bool isLead(uint32_t character);
uint32_t characterOf(const Entity& ped);  // persistent character hash, 0 for ordinary people
void setKillable(const Entity& ped, uint32_t character, bool on);
class StoryFreedom {
public:
    StoryFreedom(Logger& log, std::unique_ptr<StateStore>& state) : log_(log), state_(state) {}
    void update(bool on, const std::vector<Entity>& copies);  // COPIES are never story characters;  // about once a second
    void restore(const char* why);
    void start();
    // CharacterRecoveryManager. In a mission, someone the player killed is brought back once a script of the game asks
    // for that character; in free roam the dead stay dead. Never touches missions or story progress.
    void recover(bool inMission);  // about once a second
    static void watched(uint64_t id, const uint64_t* args, int argc, const uint64_t* ret);
private:
    std::map<uint32_t, int> tries_;  // this mission's

    struct One { Entity ped; bool ours = false, dead = false, attacked = false; int hp = -1; };
    void note(uint32_t character, const Entity& ped, uint32_t flag);
    Logger& log_;
    std::unique_ptr<StateStore>& state_;
    std::map<uint32_t, One> near_;
};
}
