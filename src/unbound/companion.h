// NPCProtectionManager, first part: the other lead (Jason or Lucia) while they walk with the player. Every value is
// remembered before it is changed and put back when the unlock ends. Script thread only, except watched().
#pragma once
#include "natives.h"
#include "log.h"
namespace unbound {
enum Mode { kOff, kStandard, kMaximum };
class CompanionUnlock {
public:
    explicit CompanionUnlock(Logger& log) : log_(log) {}
    void start();  // once, before a save is loaded: remembers what the game's scripts set that nothing can read back
    // STANDARD uses what is known by name. MAXIMUM adds the unnamed flags companions have, and every action block.
    void update(int mode);
    void restore(const char* why);
    void observe();  // every frame: logs what the player's attacks on the companion do
    void hurt();     // takes 10 health, as if the player did it: shows whether damage works at all
    static void watched(uint64_t id, const uint64_t* args, int argc, const uint64_t* ret);
    static constexpr int kCount = 25;
private:
    struct Value { bool ours = false; uint32_t original = 0, wanted = 0; };
    uint32_t read(int i) const;
    void write(int i, uint32_t v);
    void applyUnreadable(int mode);
    void state(const char* when) const;
    Entity findCompanion() const;
    Logger& log_;
    Entity ped_, me_;
    Entity group_;  // the ped group the companion was taken out of
    Value v_[kCount];
    int mode_ = 0, hp_ = -1;
    bool seen_[5] = {};
    unsigned fights_ = 0, shots_ = 0;
};
}
