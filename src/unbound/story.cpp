#include "story.h"
#include "nearby.h"
#include <algorithm>
#include <atomic>
#include <ctime>
namespace unbound {
// _SET_PERSCHAR_CAN_BE_KILLED(character hash, on): a flag on the character's record, and the invincibility of their ped.
static constexpr uint64_t kCanBeKilled = 0x74F8B4CEE63F4C87ull;
// What scripts call to get hold of a character: by hash (the first two), or by the character's own reference.
static constexpr uint64_t kGet = 0xCFF4391AEED220A9ull, kCreate = 0x9A7C26AEB0891C98ull;
static constexpr uint64_t kForce = 0x88668B8DF3523C56ull, kForceAsync = 0x6938061DC7C7076Cull;
static constexpr int kAsks = 256, kMaxTries = 3;
struct Ask { uint32_t hash; Entity pc; };
static SRWLOCK g_lock = SRWLOCK_INIT;
static Ask g_asks[kAsks];
static int g_count;
static std::atomic<bool> g_listen{false};
static constexpr float kRange = 60.f;
static bool yes(BOOL b) { return (b & 0xFF) != 0; }
static bool exists(const Entity& e) { return e.valid() && yes(ENTITY::DOES_ENTITY_EXIST(e)); }
bool isLead(uint32_t c) { return c == 0x072B3FF4 || c == 0xD058819F; }
uint32_t characterOf(const Entity& ped) {
    const Entity pc = PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(ped);
    if (!pc.valid() || !yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(pc))) return 0;
    return (uint32_t)PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(pc);
}
void setKillable(const Entity& ped, uint32_t character, bool on) {
    if (character && nativeExists(kCanBeKilled)) vh::invoke<void>(kCanBeKilled, character, on ? TRUE : FALSE);
    if (yes(ENTITY::GET_ENTITY_CAN_BE_DAMAGED(ped)) != on) ENTITY::SET_ENTITY_CAN_BE_DAMAGED(ped, on ? TRUE : FALSE);
}
void StoryFreedom::note(uint32_t character, const Entity& ped, uint32_t flag) {
    CharacterRecord* r = state_ ? state_->touch(character) : nullptr;
    if (!r) return;
    r->model = ENTITY::GET_ENTITY_MODEL(ped);
    r->flags |= flag;
    if (flag == kKilled) r->deaths++;
    r->changedUtc = (uint64_t)time(nullptr);
    if (!state_->save()) log_.info("story: the state file could not be saved");
}
void StoryFreedom::watched(uint64_t id, const uint64_t* args, int argc, const uint64_t*) {
    if (!g_listen || argc < 1) return;
    Ask a{};
    if (id == kGet || id == kCreate) a.hash = (uint32_t)args[0];
    else if (argc > 1) { a.pc.a = args[0]; a.pc.b = args[1]; }
    AcquireSRWLockExclusive(&g_lock);
    bool have = g_count >= kAsks;
    for (int i = 0; i < g_count && !have; i++) have = g_asks[i].hash == a.hash && g_asks[i].pc == a.pc;
    if (!have) g_asks[g_count++] = a;
    ReleaseSRWLockExclusive(&g_lock);
}
void StoryFreedom::start() {
    for (uint64_t id : {kGet, kCreate, kForce, kForceAsync}) log_.info("story: watching %016llx: %s", id, nativeWatch(id, watched) ? "yes" : "no");
}
void StoryFreedom::recover(bool inMission) {
    if (!inMission) {
        g_listen = false;
        tries_.clear();
        AcquireSRWLockExclusive(&g_lock);
        g_count = 0;
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }
    g_listen = true;
    static Ask asks[kAsks];
    AcquireSRWLockExclusive(&g_lock);
    const int n = g_count;
    for (int i = 0; i < n; i++) asks[i] = g_asks[i];
    g_count = 0;
    ReleaseSRWLockExclusive(&g_lock);
    for (int i = 0; i < n; i++) {
        uint32_t c = asks[i].hash;
        if (!c && yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(asks[i].pc))) c = (uint32_t)PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(asks[i].pc);
        const CharacterRecord* r = state_ ? state_->find(c) : nullptr;
        if (!r || !(r->flags & kKilled)) continue;  // only whom the player killed
        const Entity pc = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(c);
        if (!pc.valid() || !yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(pc)) || !yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_DEAD(pc))) continue;
        if (tries_[c] >= kMaxTries) continue;
        tries_[c]++;
        const bool said = yes(PERSCHAR::_REVIVE_PERSCHAR(pc)), dead = yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_DEAD(pc));
        log_.info("recovery: the mission asked for %08x, killed earlier: revive said %d, still dead %d (try %d)", c, said, dead, tries_[c]);
        // The body, if any, is left to the game: spawning one here could make a second.
        CharacterRecord* w = state_->touch(c);
        w->flags |= dead ? kRecoveryFailed : kRestored;
        if (!dead) { w->flags &= ~(uint32_t)(kKilled | kRecoveryFailed); w->restorations++; }
        w->changedUtc = (uint64_t)time(nullptr);
        state_->save();
    }
}
void StoryFreedom::restore(const char* why) {
    for (auto& [c, o] : near_)
        if (o.ours && exists(o.ped) && !yes(ENTITY::IS_ENTITY_DEAD(o.ped))) {
            setKillable(o.ped, c, false);
            log_.info("story: %08x protected again: %s", c, why);
        }
    near_.clear();
}
void StoryFreedom::update(bool on, const std::vector<Entity>& copies) {
    if (!on) { if (!near_.empty()) restore("off, mission or loading"); return; }
    const Entity me = PLAYER::PLAYER_PED_ID();
    if (!exists(me)) return;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me, FALSE);
    std::vector<Entity> peds = nearbyPeople(me);
    for (uint32_t lead : {0x072B3FF4u, 0xD058819Fu}) {  // whether or not the game's list has them
        const Entity pc = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(lead);
        const Entity p = pc.valid() && yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(pc)) ? PERSCHAR::_GET_PERSCHAR_PED_INDEX(pc) : Entity{};
        if (p.valid() && std::find(peds.begin(), peds.end(), p) == peds.end()) peds.push_back(p);
    }
    std::map<uint32_t, One> seen;
    for (const Entity& p : peds) {
        if (p == me || !exists(p) || std::find(copies.begin(), copies.end(), p) != copies.end()) continue;
        const Vector3 v = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        const float x = v.x - at.x, y = v.y - at.y, z = v.z - at.z;
        if (x * x + y * y + z * z > kRange * kRange) continue;
        const uint32_t c = characterOf(p);
        if (!c) continue;
        One o;
        const auto old = near_.find(c);
        if (old != near_.end() && old->second.ped == p) { o = old->second; near_.erase(old); }
        const int hp = ENTITY::GET_ENTITY_HEALTH(p);
        const bool dead = yes(ENTITY::IS_ENTITY_DEAD(p)), can = yes(ENTITY::GET_ENTITY_CAN_BE_DAMAGED(p));
        if (!o.ped.valid()) {
            o.ped = p;
            o.dead = dead;  // dead before we looked: not this player's doing
            log_.info("story: %08x near, model %08x, health %d, canDamage %d, proofs %x, dead %d", c, ENTITY::GET_ENTITY_MODEL(p), hp, can,
                      ENTITY::GET_ENTITY_PROOFS(p), dead);
        } else if (hp != o.hp) log_.info("story: %08x health %d -> %d, dead %d", c, o.hp, hp, dead);
        o.hp = hp;
        if (!can && !dead && !isLead(c)) {
            setKillable(p, c, true);
            o.ours = true;
            log_.info("story: %08x unprotected, canDamage reads %d", c, yes(ENTITY::GET_ENTITY_CAN_BE_DAMAGED(p)));
        }
        const bool byMe = yes(ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, me, TRUE, TRUE));
        if (byMe && !o.attacked) { o.attacked = true; note(c, p, kAttacked); }
        if (dead && !o.dead) {
            o.dead = true;
            log_.info("story: %08x died, by the player = %d", c, byMe);
            if (byMe) note(c, p, kKilled);
        }
        seen[c] = o;
    }
    restore("left the area");  // whoever is still in near_
    near_ = std::move(seen);
}
}
