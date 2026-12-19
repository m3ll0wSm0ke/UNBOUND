#include "companion.h"
#include <map>
#include <tuple>
namespace unbound {
static constexpr uint32_t kLeads[2] = {0x072B3FF4, 0xD058819F};  // player_jason, player_lucia
// The group most ordinary people had in the recordings (session 2); the player's relationship with it read 0, as with
// any stranger. An ally's (rel_player_ally) reads 2.
static constexpr uint32_t kStrangers = 0x02836DAD;
// Flag names: the game's ePedScriptConfigFlags for this build, from ragetools/vi-natives. "unnamed" ones were on for
// companions and off for 16 strangers (session 2).
enum Kind { Group, Home, Flag, PlayerFlag, Proofs, Member, NoTarget, NoInteract };
static constexpr struct { Kind kind; int flag; uint32_t target; int mode; const char* name; } kItems[] = {
    {Flag, 222, 0, kStandard, "NeverLeavesGroup"},  // before Member
    {Member, 0, 0, kStandard, "player's ped group"},
    {Group, 0, kStrangers, kStandard, "relationship group"},
    {Home, 0, kStrangers, kStandard, "default relationship group"},
    {PlayerFlag, 33, 1, kStandard, "player CanAttackFriendly"},
    {Flag, 219, 1, kStandard, "AllowPlayerLockOnIfFriendly"},
    {Flag, 464, 1, kStandard, "CanBeAttackedByFriendlyPed"},
    {Flag, 237, 0, kStandard, "ForceInteractionLockonOnTargetPed"},
    {Flag, 241, 1, kStandard, "DisableInteractionLockonOnTargetPed"},
    {Flag, 221, 0, kStandard, "DisableAimLockOntoThisPed"},
    {Flag, 131, 0, kStandard, "DisableGrappleByPlayer"},
    {PlayerFlag, 25, 0, kStandard, "player DisableMelee"},
    {PlayerFlag, 724, 0, kStandard, "player DisablePlayerLockon"},
    {Proofs, 0, 0, kStandard, "damage proofs"},
    {NoTarget, 0, 0, kStandard, "blocked for the player's targeting"},
    {NoInteract, 0, 1, kMaximum, "blocked for the player's interaction"},  // lock-on on a friend means talk
    {Flag, 121, 0, kMaximum, "EnableCompanionAISupport"},
    {Flag, 133, 0, kMaximum, "unnamed 133"}, {Flag, 15, 0, kMaximum, "unnamed 15"}, {Flag, 179, 0, kMaximum, "unnamed 179"},
    {Flag, 508, 0, kMaximum, "unnamed 508"}, {Flag, 509, 0, kMaximum, "unnamed 509"}, {Flag, 782, 0, kMaximum, "unnamed 782"},
    {PlayerFlag, 837, 0, kMaximum, "player unnamed 837"}, {PlayerFlag, 927, 0, kMaximum, "player unnamed 927"},
};
static_assert(sizeof kItems / sizeof kItems[0] == CompanionUnlock::kCount, "one value for each item");

// Set by scripts, with no function to read them back: the game's own calls are remembered instead.
static constexpr uint64_t kSetTalkMode = 0xF3E7324A20472DA9ull;   // (ped, 0..5): lock-on means interact; 2 on allies
static constexpr uint64_t kAllowLockon = 0xEA1AD9F269938B4Eull;   // SET_ALLOW_LOCKON_TO_PED_IF_FRIENDLY(ped, on)
static constexpr uint64_t kSetAlly = 0x6FFAB5DFE61D6A06ull;       // "player ally" (ped, on): low confidence
static constexpr uint64_t kSetTarget = 0x66E4AFB22913D6D9ull, kClearTarget = 0xE938BD84E5FBA373ull;  // (ped, bit 0..63)
static constexpr uint64_t kSetMelee = 0x934298353F8068EEull, kClearMelee = 0x5117488EEC420EA9ull;    // (ped, bit 0..63)
static constexpr uint64_t kIsFriendly = 0x3FC6097E26843D85ull;    // the game's own friend test (ped, ped, 1, 1)
// _SET_PLAYER_TARGETABILITY_OF_ENTITY(ped, 0..2): scripts set 0 on recruited people; anything above 2 becomes 3, taken
// to be the normal value. Only changed on someone the game was seen to set it on, so that it can be put back.
static constexpr uint64_t kTargetability = 0xE62D59D72E80E65Eull;
// Two lists of the player's, (player, ped[, on]): whom the player can't target, whom the player can't interact with.
static constexpr uint64_t kGetNoTarget = 0x17E941E849DD4541ull, kSetNoTarget = 0x4FBF328F0E1881D9ull;
static constexpr uint64_t kGetNoInteract = 0xD77E69A98E3441C5ull, kSetNoInteract = 0xB75562FC1AFDD722ull;
static constexpr uint64_t kWatched[] = {kTargetability, kSetTalkMode, kAllowLockon, kSetAlly, kSetTarget, kClearTarget, kSetMelee, kClearMelee};

typedef std::tuple<uint64_t, uint64_t, uint64_t, uint32_t> Key;  // ped, function, bit
static SRWLOCK g_lock = SRWLOCK_INIT;
static std::map<Key, uint32_t> g_game;
void CompanionUnlock::watched(uint64_t id, const uint64_t* args, int argc, const uint64_t*) {
    if (argc < 3) return;
    uint32_t v = (uint32_t)args[2], bit = 0;
    if (id == kAllowLockon || id == kSetAlly) v &= 0xFF;
    if (id == kSetTarget || id == kSetMelee) { bit = v; v = 1; }
    else if (id == kClearTarget || id == kClearMelee) { bit = v; v = 0; id = id == kClearTarget ? kSetTarget : kSetMelee; }
    AcquireSRWLockExclusive(&g_lock);
    const Key k(args[0], args[1], id, bit);
    const auto it = g_game.find(k);
    if (it != g_game.end()) it->second = v;
    else if (g_game.size() < 20000) g_game.emplace(k, v);
    ReleaseSRWLockExclusive(&g_lock);
}
static uint32_t gameSet(const Entity& p, uint64_t id, uint32_t bit = 0) {
    AcquireSRWLockShared(&g_lock);
    const auto it = g_game.find(Key(p.a, p.b, id, bit));
    const uint32_t v = it == g_game.end() ? 0 : it->second;
    ReleaseSRWLockShared(&g_lock);
    return v;
}
static bool wasSet(const Entity& p, uint64_t id) {
    AcquireSRWLockShared(&g_lock);
    const bool r = g_game.count(Key(p.a, p.b, id, 0)) != 0;
    ReleaseSRWLockShared(&g_lock);
    return r;
}
static void call(uint64_t id, const Entity& p, int v) { if (nativeExists(id)) vh::invoke<void>(id, p, v); }
static bool yes(BOOL b) { return (b & 0xFF) != 0; }

void CompanionUnlock::start() {
    for (uint64_t id : kWatched) {
        const bool ok = nativeWatch(id, watched) != FALSE;
        log_.info("watching %016llx: %s", id, ok ? "yes" : "no");
    }
}
uint32_t CompanionUnlock::read(int i) const {
    switch (kItems[i].kind) {
    case Group: return PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped_);
    case Home: return PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(ped_);
    case Proofs: return ENTITY::GET_ENTITY_PROOFS(ped_);
    case Member: {
        const Entity g = PED::GET_PED_GROUP_INDEX(ped_);
        return g.valid() && yes(PED::IS_PED_GROUP_MEMBER(ped_, g, FALSE));
    }
    case NoTarget:
    case NoInteract: {
        const uint64_t id = kItems[i].kind == NoTarget ? kGetNoTarget : kGetNoInteract;
        // Missing in this build: reads as already right, so nothing is written.
        return nativeExists(id) ? yes(vh::invoke<BOOL>(id, PLAYER::GET_PLAYER_INDEX(), ped_)) : kItems[i].target;
    }
    default: return yes(PED::GET_PED_CONFIG_FLAG(kItems[i].kind == Flag ? ped_ : me_, kItems[i].flag));
    }
}
void CompanionUnlock::write(int i, uint32_t v) {
    switch (kItems[i].kind) {
    case Group: PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped_, v); break;
    case Home: PED::SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(ped_, v); break;
    case Proofs: ENTITY::SET_ENTITY_PROOFS(ped_, (int)v, FALSE); break;  // as the game's own calls
    case Member:
        if (!v) { group_ = PED::GET_PED_GROUP_INDEX(ped_); PED::REMOVE_PED_FROM_GROUP(ped_); }
        else if (group_.valid()) PED::SET_PED_AS_GROUP_MEMBER(ped_, group_);
        break;
    case NoTarget:
    case NoInteract: {
        const uint64_t id = kItems[i].kind == NoTarget ? kSetNoTarget : kSetNoInteract;
        if (nativeExists(id)) vh::invoke<void>(id, PLAYER::GET_PLAYER_INDEX(), ped_, (BOOL)(v != 0));
        break;
    }
    default: PED::SET_PED_CONFIG_FLAG(kItems[i].kind == Flag ? ped_ : me_, kItems[i].flag, v != 0);
    }
}
// MODE kOff: what the game's scripts last set.
void CompanionUnlock::applyUnreadable(int mode) {
    const bool on = mode > kOff;
    if (wasSet(ped_, kTargetability)) call(kTargetability, ped_, on ? 3 : (int)gameSet(ped_, kTargetability));
    call(kSetTalkMode, ped_, on ? 0 : (int)gameSet(ped_, kSetTalkMode));
    call(kAllowLockon, ped_, on ? 1 : (int)gameSet(ped_, kAllowLockon));
    call(kSetAlly, ped_, on ? 0 : (int)gameSet(ped_, kSetAlly));
    for (int bit = 0; bit < 64; bit++) {
        const bool target = gameSet(ped_, kSetTarget, bit) != 0, melee = gameSet(ped_, kSetMelee, bit) != 0;
        if (!on) {
            if (target) call(kSetTarget, ped_, bit);
            if (melee) call(kSetMelee, ped_, bit);
        } else {
            if (target || mode == kMaximum) call(kClearTarget, ped_, bit);
            if (melee || mode == kMaximum) call(kClearMelee, ped_, bit);
        }
    }
}
void CompanionUnlock::state(const char* when) const {
    log_.info("state %s: game calls us friends=%d, relationship=%u/%u, canDamage=%d, health=%d", when,
              nativeExists(kIsFriendly) ? yes(vh::invoke<BOOL>(kIsFriendly, me_, ped_, TRUE, TRUE)) : -1,
              PED::GET_RELATIONSHIP_BETWEEN_PEDS(me_, ped_), PED::GET_RELATIONSHIP_BETWEEN_PEDS(ped_, me_),
              yes(ENTITY::GET_ENTITY_CAN_BE_DAMAGED(ped_)), ENTITY::GET_ENTITY_HEALTH(ped_));
}
Entity CompanionUnlock::findCompanion() const {
    const Entity me = PLAYER::PLAYER_PED_ID();
    if (!me.valid() || !yes(ENTITY::DOES_ENTITY_EXIST(me))) return {};
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me, FALSE);
    for (uint32_t hash : kLeads) {
        const Entity pc = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(hash);
        if (!pc.valid() || !yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(pc))) continue;
        const Entity p = PERSCHAR::_GET_PERSCHAR_PED_INDEX(pc);
        if (!p.valid() || p == me || !yes(ENTITY::DOES_ENTITY_EXIST(p))) continue;
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        const float x = c.x - at.x, y = c.y - at.y, z = c.z - at.z;
        if (x * x + y * y + z * z < 60.f * 60.f) return p;
    }
    return {};
}
void CompanionUnlock::restore(const char* why) {
    if (ped_.valid()) {
        const bool ped = yes(ENTITY::DOES_ENTITY_EXIST(ped_)), me = yes(ENTITY::DOES_ENTITY_EXIST(me_));
        for (int i = kCount - 1; i >= 0; i--) {  // backwards: the group first, then "never leaves" it
            if (!v_[i].ours || !(kItems[i].kind == PlayerFlag ? me : ped)) continue;
            // Changed by the game since: its value stands.
            if (read(i) == v_[i].wanted && v_[i].original != v_[i].wanted) write(i, v_[i].original);
        }
        if (ped) applyUnreadable(kOff);
        if (ped && me) state("put back");
        log_.info("companion unlock ended: %s", why);
    }
    ped_ = me_ = group_ = Entity{};
    for (auto& v : v_) v = Value{};
    for (bool& b : seen_) b = false;
    mode_ = 0;
    hp_ = -1;
    fights_ = shots_ = 0;
}
void CompanionUnlock::update(int mode) {
    const Entity now = mode > kOff ? findCompanion() : Entity{};
    const Entity me = PLAYER::PLAYER_PED_ID();
    if (ped_.valid() && (now != ped_ || me != me_ || mode != mode_))
        restore(mode == kOff ? "switched off" : mode != mode_ ? "mode changed" : "companion changed or left");
    if (!now.valid()) return;
    const bool first = !ped_.valid();
    if (first) {
        ped_ = now;
        me_ = me;
        mode_ = mode;
        log_.info("companion %016llx:%016llx found, mode %d", ped_.a, ped_.b, mode);
        state("before");
    }
    const int hp = ENTITY::GET_ENTITY_HEALTH(ped_);
    if (hp != hp_) log_.info("companion: health %d -> %d, dead=%d", hp_, hp, yes(ENTITY::IS_ENTITY_DEAD(ped_)));
    hp_ = hp;
    for (int i = 0; i < kCount; i++) {
        if (mode < kItems[i].mode) continue;
        Value& v = v_[i];
        const uint32_t cur = read(i), target = kItems[i].target;
        if (v.ours && cur == target) continue;
        if (v.ours && ++fights_ <= 20) log_.info("companion: %s reads %08x again", kItems[i].name, cur);
        if (!v.ours) v = Value{true, cur, target};  // what it was before UNBOUND, kept however often it is set again
        if (cur != target) {
            write(i, target);
            if (fights_ <= 20) log_.info("companion: %s %08x -> %08x, reads %08x", kItems[i].name, cur, target, read(i));
        }
    }
    applyUnreadable(mode);
    if (first) state("after");
}
void CompanionUnlock::observe() {
    if (!ped_.valid() || !yes(ENTITY::DOES_ENTITY_EXIST(ped_)) || !yes(ENTITY::DOES_ENTITY_EXIST(me_))) return;
    static const char* const kWhat[5] = {"aiming freely", "aiming at the companion", "in melee combat",
                                         "melee target is the companion", "companion was damaged by the player"};
    const int player = PLAYER::GET_PLAYER_INDEX();
    const bool is[5] = {yes(PLAYER::IS_PLAYER_FREE_AIMING(player)), yes(PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY(player, ped_)),
                        yes(PED::IS_PED_IN_MELEE_COMBAT(me_)), PED::GET_MELEE_TARGET_FOR_PED(me_) == ped_,
                        yes(ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(ped_, me_, TRUE, TRUE))};
    for (int i = 0; i < 5; i++) {
        if (is[i] != seen_[i]) log_.info("attack: %s = %d", kWhat[i], is[i]);
        seen_[i] = is[i];
    }
    if (yes(PED::IS_PED_SHOOTING(me_)) && ++shots_ <= 200)
        log_.info("attack: player shooting (frame %u), aiming at the companion = %d", shots_, is[1]);
}
void CompanionUnlock::hurt() {
    if (!ped_.valid() || !yes(ENTITY::DOES_ENTITY_EXIST(ped_))) {
        log_.info("hurt: no companion");
        showNotification("UNBOUND: no companion found. Choose Standard or Maximum first");
        return;
    }
    const int before = ENTITY::GET_ENTITY_HEALTH(ped_);
    PED::APPLY_DAMAGE_TO_PED(ped_, 10, 0, me_, FALSE, 0);
    const int after = ENTITY::GET_ENTITY_HEALTH(ped_);
    log_.info("hurt: health %d -> %d", before, after);
    showNotification(after < before ? "UNBOUND: your companion lost health" : "UNBOUND: no health lost yet");
}
}
