#include "places.h"
#include "adults.h"
#include "engine.h"
#include "nearby.h"
#include "story.h"
#include <algorithm>
#include <atomic>
#include <iterator>
namespace unbound {
namespace {
struct Context { uint64_t *args, *ret; int32_t argc, retc; };  // what a native's handler is given (ViceHook, core.h)
typedef void (*Handler)(Context*);
constexpr uint32_t kCapRva = 0x4BD9930;                  // SET_PED_MAX_MOVE_BLEND_RATIO in build 1.0.2.1 (ViceHook's table)
constexpr uint64_t kSetCap = 0xBD882D146BFE0D2Dull;
constexpr uint64_t kClearCap = 0x213B0A1D34B279B2ull;    // _CLEAR_PED_MAX_MOVE_BLEND_RATIO: the cap lasts until this
constexpr uint64_t kModel = 0x6DEF2C9A2589560Cull, kIgnores = 0x0FCD5772D974C514ull;  // _GET_BLOCKING_OF_NON_TEMPORARY_EVENTS
constexpr float kSprint = 3.f, kRange = 30.f;            // 1 walk, 2 run, 3 sprint
constexpr unsigned long long kTrouble = 8000, kLeft = 5000;
Handler g_setCap;
std::atomic<bool> g_move{false};
std::atomic<uint64_t> g_meA{0}, g_meB{0};
std::atomic<float> g_cap{0};     // what the game's scripts want for the player; 0: no cap
std::atomic<uint32_t> g_refused{0};
std::atomic<bool> g_again{false};  // no hook: the cap went through and must be lifted afterwards
thread_local bool t_own;
bool yes(BOOL b) { return (b & 0xFF) != 0; }
bool exists(const Entity& e) { return e.valid() && yes(ENTITY::DOES_ENTITY_EXIST(e)); }
bool mine(const uint64_t* a) { return a[0] == g_meA && a[1] == g_meB; }
void onSetCap(Context* c) {
    if (!t_own && c && c->args && c->argc >= 3 && mine(c->args)) {
        float v;
        memcpy(&v, &c->args[2], sizeof v);
        g_cap = v < kSprint ? v : 0.f;
        if (v < kSprint && g_move && EngineFreedom::inPlace()) { g_refused++; return; }
    }
    g_setCap(c);
}
void onCapSet(uint64_t, const uint64_t* args, int argc, const uint64_t*) {
    if (t_own || argc < 3 || !mine(args)) return;
    float v;
    memcpy(&v, &args[2], sizeof v);
    g_cap = v < kSprint ? v : 0.f;
    g_again = true;
}
void onClearCap(uint64_t, const uint64_t* args, int argc, const uint64_t*) { if (!t_own && argc >= 2 && mine(args)) g_cap = 0.f; }
bool isAdult(uint64_t model) { return std::binary_search(std::begin(kAdults), std::end(kAdults), model); }
}  // namespace
void PlaceFreedom::start(HMODULE module) {
    size_t size = 0;
    uint8_t* const base = (uint8_t*)getGameImage(&size);
    uint8_t have[12];
    const bool in = base && kCapRva + sizeof have < size && memRead(base + kCapRva, have, sizeof have) &&
                    hookInstall(module, base + kCapRva, (void*)onSetCap, (void**)&g_setCap, have, sizeof have);
    const bool seen = !in && nativeWatch(kSetCap, onCapSet);
    log_.info("places: walking cap can be refused %d, or lifted afterwards %d, its end is seen %d", in, seen, nativeWatch(kClearCap, onClearCap) != 0);
}
void PlaceFreedom::move(bool on) {
    g_move = on;
    if (on == moving_) return;
    moving_ = on;
    if (!exists(me_)) return;
    t_own = true;
    const float cap = g_cap;
    if (on) {
        if (nativeExists(kClearCap)) vh::invoke<void>(kClearCap, me_);
        else PED::SET_PED_MAX_MOVE_BLEND_RATIO(me_, kSprint);
    } else if (cap > 0.f) PED::SET_PED_MAX_MOVE_BLEND_RATIO(me_, cap);
    t_own = false;
    if (lines_ < 600) { lines_++; log_.info("places: walking cap %s, the scripts want %.1f, refused %u times", on ? "lifted" : "given back", cap, g_refused.exchange(0)); }
}
void PlaceFreedom::describe(const char* what, const Entity& p) {
    if (lines_ >= 600) return;
    lines_++;
    log_.info("places: %s: model %016llx, character %08x, health %d, dead %d, canDamage %d, proofs %x, ignores events %d, flees %d", what,
              vh::invoke<uint64_t>(kModel, p), characterOf(p), ENTITY::GET_ENTITY_HEALTH(p), yes(ENTITY::IS_ENTITY_DEAD(p)),
              yes(ENTITY::GET_ENTITY_CAN_BE_DAMAGED(p)), ENTITY::GET_ENTITY_PROOFS(p), yes(vh::invoke<BOOL>(kIgnores, p)), yes(PED::IS_PED_FLEEING(p)));
}
void PlaceFreedom::look(const PlaceRules& rules, const std::vector<Entity>& copies, unsigned long long now) {
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me_, FALSE);
    std::vector<std::pair<Entity, Person*>> around;
    for (const Entity& p : nearbyPeople(me_)) {
        if (p == me_ || !exists(p) || !yes(PED::IS_PED_HUMAN(p)) || std::find(copies.begin(), copies.end(), p) != copies.end()) continue;
        const Vector3 v = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        const float x = v.x - at.x, y = v.y - at.y, z = v.z - at.z;
        if (x * x + y * y + z * z > kRange * kRange) continue;
        const auto [it, fresh] = people_.try_emplace({p.a, p.b});
        Person& o = it->second;
        const bool hurt = yes(ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, me_, TRUE, TRUE));
        if (fresh) {
            const uint32_t c = characterOf(p);
            if (isLead(c)) { people_.erase(it); continue; }
            const uint64_t model = vh::invoke<uint64_t>(kModel, p);
            const bool adult = isAdult(model);
            // Only people known to be adults lose the game's "non-combatant" mark. Nobody else, whatever the settings say.
            const bool marked = EngineFreedom::meet(p, me_, adult && (!c || rules.story));
            if (marked && models_.emplace(model, adult).second) log_.info("places: marked by the game, %s: model %016llx, character %08x", adult ? "an adult" : "left protected", model, c);
            o.hurt = hurt && now - troubleAt_ > kTrouble;  // hurt before we looked
        }
        if (yes(ENTITY::IS_ENTITY_DEAD(p))) {
            if (hurt && !o.told) { o.told = true; describe("killed", p); }
            continue;
        }
        if (hurt && !o.hurt) {
            o.hurt = true;
            o.hurtAt = troubleAt_ = now;
            describe("hurt by the player", p);
        } else if (o.hurtAt && !o.told && now - o.hurtAt >= 3000) { o.told = true; describe("3 seconds later", p); }
        around.push_back({p, &o});
    }
    if (!troubleAt_ || now - troubleAt_ > kTrouble) return;
    int woken = 0, sent = 0;
    for (auto& [p, o] : around) {
        if (!o->woken) {  // they may notice now; the game's own reaction comes first
            o->woken = true;
            o->wokenAt = now;
            if (yes(vh::invoke<BOOL>(kIgnores, p))) {
                PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
                o->unblocked = true;
                woken++;
            }
        } else if (!o->sent && now - o->wokenAt >= 1000) {
            o->sent = true;
            if (yes(PED::IS_PED_FLEEING(p)) || yes(PED::IS_PED_IN_COMBAT(p, me_))) continue;
            TASK::TASK_FLEE_PED(p, me_, 0, 0);
            sent++;
        }
    }
    if ((woken || sent) && lines_ < 600) { lines_++; log_.info("places: trouble: %zu near, %d ignored events until now, %d sent away", around.size(), woken, sent); }
}
void PlaceFreedom::calm(const char* why) {
    int n = 0;
    for (const auto& [id, o] : people_) {
        Entity p;
        p.a = id.first; p.b = id.second;
        if (!o.unblocked || !exists(p) || yes(ENTITY::IS_ENTITY_DEAD(p))) continue;
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
        n++;
    }
    if (n) log_.info("places: %d people ignore events again: %s", n, why);
    people_.clear();
    troubleAt_ = 0;
}
void PlaceFreedom::restore(const char* why) {
    move(false);
    if (!people_.empty()) calm(why);
}
void PlaceFreedom::update(const PlaceRules& rules, const std::vector<Entity>& copies, unsigned long long now) {
    const Entity me = PLAYER::PLAYER_PED_ID();
    if (!(me == me_)) {
        restore("another character");
        me_ = me;
        g_cap = 0.f;
        g_meA = me.a; g_meB = me.b;
    }
    if (!exists(me)) return;
    if (EngineFreedom::inPlace()) hereAt_ = now;
    const bool here = hereAt_ && now - hereAt_ <= kLeft;
    move(rules.move && here);
    if (g_again.exchange(false) && moving_ && g_cap > 0.f) {
        t_own = true;
        if (nativeExists(kClearCap)) vh::invoke<void>(kClearCap, me_);
        else PED::SET_PED_MAX_MOVE_BLEND_RATIO(me_, kSprint);
        t_own = false;
        g_refused++;
    }
    if (!rules.people || !here) { if (!people_.empty()) calm(here ? "switched off" : "left the place"); return; }
    if (yes(PED::IS_PED_SHOOTING(me))) troubleAt_ = now;  // asked every frame: it is true for an instant
    if (now < next_) return;
    next_ = now + 250;
    look(rules, copies, now);
}
}
