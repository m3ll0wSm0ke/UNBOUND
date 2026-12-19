#include "inspector.h"
#include "nearby.h"
#include "story.h"
#include <algorithm>
#include <cmath>
namespace unbound {
static constexpr size_t kMaxClones = 16;
static bool yes(BOOL b) { return (b & 0xFF) != 0; }
static bool exists(const Entity& e) { return e.valid() && yes(ENTITY::DOES_ENTITY_EXIST(e)); }
static void addOnce(std::vector<Entity>& v, const Entity& e) { if (std::find(v.begin(), v.end(), e) == v.end()) v.push_back(e); }
static void drop(std::vector<Entity>& v, const Entity& e) { v.erase(std::remove(v.begin(), v.end(), e), v.end()); }
bool Inspector::isClone(const Entity& e) const { return std::find(clones_.begin(), clones_.end(), e) != clones_.end(); }
void Inspector::track(unsigned long long now) {
    Entity e;
    if (!yes(PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&e))) || !exists(e)) return;
    if (!yes(ENTITY::IS_ENTITY_A_PED(e)) || e == PLAYER::PLAYER_PED_ID()) return;
    aimed_ = e;
    aimedAt_ = now;
}
void Inspector::inspect() {
    const uint32_t c = characterOf(sel_);
    const char* kind = isClone(sel_) ? "UNBOUND's copy" : isLead(c) ? "lead" : c ? "story character" : "ordinary person";
    const int hp = ENTITY::GET_ENTITY_HEALTH(sel_);
    const bool can = yes(ENTITY::GET_ENTITY_CAN_BE_DAMAGED(sel_)), dead = yes(ENTITY::IS_ENTITY_DEAD(sel_));
    const Entity me = PLAYER::PLAYER_PED_ID();
    log_.info("inspect: %s, character %08x, model %016llx, health %d/%d, canDamage %d, proofs %x, group %08x, relationship %u, dead %d",
              kind, c, vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, sel_), hp, ENTITY::GET_ENTITY_MAX_HEALTH(sel_, FALSE), can,
              ENTITY::GET_ENTITY_PROOFS(sel_), PED::GET_PED_RELATIONSHIP_GROUP_HASH(sel_), PED::GET_RELATIONSHIP_BETWEEN_PEDS(me, sel_), dead);
    std::string on;
    for (int f = 0; f < 1116; f++) if (yes(PED::GET_PED_CONFIG_FLAG(sel_, f))) on += " " + std::to_string(f);
    log_.info("inspect: flags on:%s", on.c_str());
    char text[160];
    snprintf(text, sizeof text, "%s: health %d, %s", kind, hp, dead ? "dead" : can ? "can be hurt" : "PROTECTED by the game");
    showNotification(text);
}
// Only ever UNBOUND's own copies.
void Inspector::remove(Entity e) {
    if (!isClone(e) || !exists(e)) return;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
    Entity ref = e;  // the function takes a reference's address and clears it
    PED::DELETE_PED(reinterpret_cast<Any>(&ref));
    log_.info("inspector: copy removed, still there = %d", exists(e));
}
void Inspector::run(Act a, unsigned long long now, bool freeRoam) {
    const Entity me = PLAYER::PLAYER_PED_ID();
    if (!exists(me)) return;
    if (a == Act::RemoveClones) {
        for (const Entity& e : clones_) remove(e);
        clones_.clear();
        return;
    }
    if (a == Act::SelectAimed) {
        if (!exists(aimed_) || now - aimedAt_ > 20000) return showNotification("UNBOUND: aim at someone first");
        sel_ = aimed_;
        return inspect();
    }
    if (a == Act::SelectNearest) {
        const std::vector<Entity> peds = nearbyPeople(me);
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me, FALSE);
        float best = 50.f * 50.f;
        Entity found;
        for (size_t i = 0; i < peds.size(); i++) {
            if (peds[i] == me || !exists(peds[i])) continue;
            const Vector3 v = ENTITY::GET_ENTITY_COORDS(peds[i], FALSE);
            const float d = (v.x - at.x) * (v.x - at.x) + (v.y - at.y) * (v.y - at.y) + (v.z - at.z) * (v.z - at.z);
            if (d < best) { best = d; found = peds[i]; }
        }
        if (!found.valid()) return showNotification("UNBOUND: nobody near");
        sel_ = found;
        return inspect();
    }
    if (!exists(sel_)) { sel_ = Entity{}; return showNotification("UNBOUND: choose someone first"); }
    if (a == Act::Inspect) return inspect();
    if (!freeRoam) return showNotification("UNBOUND: not during a mission");
    log_.info("inspector: action %d on character %08x", (int)a, characterOf(sel_));
    const auto hold = [&] { PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(sel_, TRUE); addOnce(held_, sel_); };
    switch (a) {
    case Act::Freeze: ENTITY::FREEZE_ENTITY_POSITION(sel_, TRUE); addOnce(frozen_, sel_); break;
    case Act::Unfreeze: ENTITY::FREEZE_ENTITY_POSITION(sel_, FALSE); drop(frozen_, sel_); break;
    case Act::Killable: {
        const uint32_t c = characterOf(sel_);
        if (!yes(ENTITY::GET_ENTITY_CAN_BE_DAMAGED(sel_))) {
            setKillable(sel_, c, true);
            killable_.push_back({sel_, c});
        }
        inspect();
        break;
    }
    case Act::Flee: hold(); TASK::TASK_FLEE_PED(sel_, me, 0, 0); break;
    case Act::AttackMe: hold(); TASK::TASK_COMBAT_PED(sel_, me, 0, 0, 0, 0); break;
    case Act::HandsUp: hold(); TASK::TASK_HANDS_UP(sel_, 10000, me, -1, 0); break;
    case Act::Calm:
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(sel_, FALSE);
        TASK::CLEAR_PED_TASKS(sel_, FALSE, FALSE);
        drop(held_, sel_);
        break;
    case Act::Clone: {
        if (clones_.size() >= kMaxClones) return showNotification("UNBOUND: remove some copies first");
        Vector3 at = ENTITY::GET_ENTITY_COORDS(sel_, FALSE);
        const float h = ENTITY::GET_ENTITY_HEADING(sel_), r = h * 3.14159265f / 180.f;
        at.x += std::cos(r) * 1.5f;
        at.y += std::sin(r) * 1.5f;
        const uint64_t model = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, sel_);
        const uint32_t outfit = outfitSave(sel_);
        Ped copy;
        const BOOL ok = outfit ? spawnPedOutfit(model, at, h, outfit, &copy) : spawnPed(model, at, h, &copy);
        if (outfit) outfitRelease(outfit);
        if (copy.valid()) clones_.push_back(copy);  // also when only the outfit failed
        // A copy must never be taken for the story's own character.
        log_.info("inspector: copy made = %d, outfit %08x, its character reads %08x", ok, outfit, copy.valid() ? characterOf(copy) : 0);
        if (!copy.valid()) showNotification("UNBOUND: the game refused the copy");
        break;
    }
    default: break;
    }
}
void Inspector::restore() {
    for (const Entity& e : frozen_) if (exists(e)) ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
    for (const Entity& e : held_) if (exists(e)) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, FALSE);
    for (const Changed& c : killable_) if (exists(c.ped) && !yes(ENTITY::IS_ENTITY_DEAD(c.ped))) setKillable(c.ped, c.character, false);
    for (const Entity& e : clones_) remove(e);
    frozen_.clear(); held_.clear(); killable_.clear(); clones_.clear();
    sel_ = aimed_ = Entity{};
}
}
