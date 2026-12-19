// NPCInspector: one chosen person. Reads what protects them and does simple things to them; everything lasting is undone.
#pragma once
#include "natives.h"
#include "log.h"
#include <vector>
namespace unbound {
enum class Act { SelectAimed, SelectNearest, Inspect, Freeze, Unfreeze, Killable, Flee, AttackMe, HandsUp, Calm, Clone, RemoveClones };
class Inspector {
public:
    explicit Inspector(Logger& log) : log_(log) {}
    void track(unsigned long long now);  // every frame: whom the player aims at
    void run(Act a, unsigned long long now, bool freeRoam);  // from the plugin's own script: Clone waits for the game
    void restore();
    const std::vector<Entity>& clones() const { return clones_; }
private:
    bool isClone(const Entity& e) const;
    void inspect();
    void remove(Entity e);
    Logger& log_;
    Entity sel_, aimed_;
    unsigned long long aimedAt_ = 0;
    struct Changed { Entity ped; uint32_t character; };
    std::vector<Changed> killable_;
    std::vector<Entity> frozen_, held_, clones_;
};
}
