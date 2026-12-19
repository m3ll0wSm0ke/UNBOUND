#include "weapons.h"
#include <atomic>
namespace unbound {
// Names from ragetools/vi-natives (b930); graded "medium" there, not yet confirmed in game by us.
static constexpr uint64_t kDisable = 0x91C88489A4B3C205ull;     // _DISABLE_WEAPON_SELECTION_FOR_PED(ped, instant, ?)
static constexpr uint64_t kEnable = 0xF3EC1BE581569450ull;      // _ENABLE_WEAPON_SELECTION_FOR_PED(ped, 0)
static constexpr uint64_t kIsDisabled = 0x1DCC2C16FEAFF6BFull;  // _IS_WEAPON_SELECTION_DISABLED_FOR_PED(ped, weapon 0)
static constexpr uint64_t kHide = 0x21C39C1303337791ull;        // _HIDE_PED_WEAPONS(ped, ?, now): puts away, does not block
static constexpr uint64_t kConceal = 0x4EE5B0CDE747CC22ull;     // the same, another way
static constexpr uint64_t kNoFiring = 0x2A060376D68F6D60ull;    // DISABLE_PLAYER_FIRING(player, on): asked for each frame
static constexpr uint64_t kSetFlag = 0x40BE3B9CE6EC01B3ull;     // SET_PED_CONFIG_FLAG(ped, flag, on)
static constexpr uint64_t kCutscene = 0x5729033625EDA6F2ull;    // _IS_CUTSCENE_PLAYING()
static constexpr struct { uint64_t id; const char* name; } kWatched[] = {
    {kDisable, "weapon selection OFF"}, {kEnable, "weapon selection ON"}, {kHide, "weapons put away"},
    {kConceal, "weapon concealed"}, {kNoFiring, "firing disabled"}, {kSetFlag, "player flag"}};
static constexpr struct { int flag; const char* name; bool WeaponRules::*rule; } kBlocks[WeaponFreedom::kFlags] = {
    {197, "BlockWeaponSwitching", &WeaponRules::zones},
    {737, "BlockWeaponFire", &WeaponRules::firing},
    {25, "DisableMelee", &WeaponRules::melee},
    {580, "unnamed 580, weapon equip block", &WeaponRules::zones},  // meaning of these two: BBC Mods, Classic Mode
    {650, "unnamed 650, weapon use block", &WeaponRules::zones}};

static constexpr uint64_t kControl = 0xBF3072E0CFFAE89Eull;  // IS_PLAYER_CONTROL_ON(player)
struct Call { int what; uint32_t a, b; };
static constexpr int kRing = 64;
static SRWLOCK g_lock = SRWLOCK_INIT;
static Call g_ring[kRing];
static int g_count;                              // calls in the ring; more than it holds are dropped
static std::atomic<unsigned> g_noFiring{0};
static std::atomic<uint64_t> g_meA{0}, g_meB{0};
static std::atomic<int> g_game[WeaponFreedom::kFlags];  // what the game last asked of each flag since it was cleared: -1 nothing
static std::atomic<bool> g_changed{false};

void WeaponFreedom::watched(uint64_t id, const uint64_t* args, int argc, const uint64_t*) {
    if (id == kNoFiring) { if (argc > 1 && (args[1] & 0xFF)) g_noFiring++; return; }
    if (argc < 3 || args[0] != g_meA || args[1] != g_meB) return;
    Call c{0, (uint32_t)args[2], argc > 3 ? (uint32_t)args[3] : 0};
    while (kWatched[c.what].id != id) if (++c.what == (int)std::size(kWatched)) return;
    if (id == kSetFlag) {
        int i = 0;
        while (kBlocks[i].flag != (int)c.a) if (++i == kFlags) return;
        c.b &= 0xFF;
        g_game[i] = c.b != 0;
    }
    AcquireSRWLockExclusive(&g_lock);
    if (g_count < kRing) g_ring[g_count++] = c;
    ReleaseSRWLockExclusive(&g_lock);
    g_changed = true;
}
static bool yes(BOOL b) { return (b & 0xFF) != 0; }
static bool selectionOff(const Entity& me) { return nativeExists(kIsDisabled) && yes(vh::invoke<BOOL>(kIsDisabled, me, 0)); }
static uint32_t weaponOf(const Entity& me) {
    uint64_t w[2] = {};
    WEAPON::GET_CURRENT_PED_WEAPON(me, reinterpret_cast<Any>(w), 0, FALSE);
    return (uint32_t)w[0];
}
void WeaponFreedom::start() {
    for (auto& g : g_game) g = -1;
    for (const auto& w : kWatched) log_.info("watching %s: %s", w.name, nativeWatch(w.id, watched) ? "yes" : "no");
    for (uint64_t id : {kDisable, kEnable, kIsDisabled, kCutscene}) if (!nativeExists(id)) log_.info("weapons: %016llx is missing", id);
}
void WeaponFreedom::place(const char* what) {
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(me_, FALSE);
    log_.info("weapons: %s at %.1f %.1f %.1f, interior %d, weapon %08x", what, p.x, p.y, p.z,
              INTERIOR::GET_INTERIOR_FROM_ENTITY(me_), weaponOf(me_));
}
void WeaponFreedom::drain(bool log) {
    Call c[kRing];
    AcquireSRWLockExclusive(&g_lock);
    const int n = g_count;
    memcpy(c, g_ring, sizeof(Call) * n);
    g_count = 0;
    ReleaseSRWLockExclusive(&g_lock);
    for (int i = 0; i < n && log && lines_ < 2000; i++, lines_++)
        log_.info("weapons: the game: %s (%u, %u)", kWatched[c[i].what].name, c[i].a, c[i].b);
}
// Flags go back only where the game has not changed its mind since. The selection block is not put back: a script that
// left the zone meanwhile may have skipped its own "on" call, and the player would be left without weapons for good.
void WeaponFreedom::restore(const char* why) {
    bool any = false;
    for (int i = 0; i < kFlags; i++) {
        if (ours_[i] && g_game[i] != 0 && me_.valid() && yes(ENTITY::DOES_ENTITY_EXIST(me_))) {
            PED::SET_PED_CONFIG_FLAG(me_, kBlocks[i].flag, TRUE);
            any = true;
        }
        ours_[i] = false;
    }
    if (any) log_.info("weapons: flags put back: %s", why);
}
void WeaponFreedom::update(const WeaponRules& rules, bool allowed, unsigned long long now) {
    if (!g_changed.exchange(false) && now < next_) return;
    next_ = now + 250;
    const Entity me = PLAYER::PLAYER_PED_ID();
    if (!me.valid() || !yes(ENTITY::DOES_ENTITY_EXIST(me))) return;
    if (me != me_) {
        restore("another character");
        me_ = me;
        g_meA = me.a;
        g_meB = me.b;
        for (auto& g : g_game) g = -1;
        weapon_ = weaponOf(me);
    }
    drain(rules.log);
    if (rules.log) {
        const uint32_t w = weaponOf(me);
        if (w != weapon_ && lines_ < 2000) { lines_++; log_.info("weapons: in hand %08x -> %08x", weapon_, w); }
        weapon_ = w;
    }
    if (!allowed) { restore("mission or loading"); return; }
    for (int i = 0; i < kFlags; i++) {
        const bool want = rules.*kBlocks[i].rule;
        if (!want && ours_[i]) {
            if (g_game[i] != 0) PED::SET_PED_CONFIG_FLAG(me, kBlocks[i].flag, TRUE);
            ours_[i] = false;
        }
    }
    if (nativeExists(kCutscene) && yes(vh::invoke<BOOL>(kCutscene))) return;
    if (now < pauseUntil_) return;
    if (now - windowAt_ > 10000) { windowAt_ = now; inWindow_ = 0; }
    bool did = false;
    if (rules.zones && nativeExists(kEnable) && selectionOff(me)) {
        if (rules.log || !lifted_) place("selection is off");
        vh::invoke<void>(kEnable, me, FALSE);
        lifted_++;
        did = true;
        if (rules.log || lifted_ == 1) log_.info("weapons: selection lifted (%u), still off = %d", lifted_, selectionOff(me));
    }
    for (int i = 0; i < kFlags; i++) {
        if (!(rules.*kBlocks[i].rule) || !yes(PED::GET_PED_CONFIG_FLAG(me, kBlocks[i].flag))) continue;
        g_game[i] = -1;
        PED::SET_PED_CONFIG_FLAG(me, kBlocks[i].flag, FALSE);
        ours_[i] = did = true;
        if (rules.log) place(kBlocks[i].name);
    }
    if (did && ++inWindow_ >= 20) {  // a script that insists: stop arguing for a while
        pauseUntil_ = now + 5000;
        inWindow_ = 0;
        place("a script keeps blocking; pausing 5 s");
    }
}
void WeaponFreedom::report() {
    if (!me_.valid() || !yes(ENTITY::DOES_ENTITY_EXIST(me_))) return;
    place("REPORT");
    const int player = PLAYER::GET_PLAYER_INDEX();
    log_.info("weapons: selection off = %d, control on = %d, free aiming = %d, cutscene = %d, firing disabled calls = %u, lifted = %u",
              selectionOff(me_), nativeExists(kControl) && yes(vh::invoke<BOOL>(kControl, player)), yes(PLAYER::IS_PLAYER_FREE_AIMING(player)),
              nativeExists(kCutscene) && yes(vh::invoke<BOOL>(kCutscene)), g_noFiring.load(), lifted_);
    std::string on;
    for (int f = 0; f < 1116; f++) if (yes(PED::GET_PED_CONFIG_FLAG(me_, f))) on += " " + std::to_string(f);
    log_.info("weapons: player flags on:%s", on.c_str());
}
}
