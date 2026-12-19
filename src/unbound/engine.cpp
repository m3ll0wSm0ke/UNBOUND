// EngineFreedom: the weapon, area and friend checks that live in the game's engine, below its scripts.
//
// Adapted from "Classic Mode" of BBC Mods (https://github.com/fxceless/bbc-mods, mods/classic-mode/src/lib.rs, commit
// 4a9d113), GPL-3.0-or-later. The addresses, the expected bytes, the meaning of the functions and the way most of them
// are answered are its work. Rewritten in C++ and changed for UNBOUND by m3ll0w, 2026-12-18:
//  - only in free roam; area rules only where the player really is in a restricted place;
//  - a person's protection is lifted only once the player goes for them, is remembered, and is given back;
//  - people the game marks as non-combatants (except known adults in calm places), vehicle theft and the jump and climb rules are left alone;
//  - the friend test is hooked once and told apart by caller, instead of by patching each call.
// This program is free software under the GNU General Public License, version 3 or later; see LICENSE.
//
// The hooks run on the game's threads: no natives, no allocation, no logging to disk there.
#include "engine.h"
#include <atomic>
#include <initializer_list>
#include <intrin.h>
#include <iterator>
#include <string>
namespace unbound {
namespace {
typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef uintptr_t Ptr;
u8* g_base;
enum : u32 { kZones = 1, kFiring = 2, kMelee = 4, kPartner = 8, kStory = 16, kMercy = 32, kAdultsToo = 64, kPeople = kPartner | kStory };
std::atomic<u32> g_on{0};
constexpr u32 kNoBody = ~0u;         // 0 is a real person: Lucia was 00000
std::atomic<u32> g_body{kNoBody};    // the double that died in the partner's place
// People whose model is known to be an adult's; stored as ~id, 0 is free. Filled by the script thread.
std::atomic<u32> g_adults[1024];
thread_local int t_ours;     // inside a call of our own: every hook passes through
thread_local int t_grading;  // inside the lock-on's threat test
struct Ours { Ours() { t_ours++; } ~Ours() { t_ours--; } };
struct Grading { Grading() { t_grading++; } ~Grading() { t_grading--; } };
u32 on() { return t_ours ? 0 : g_on.load(std::memory_order_relaxed); }
template <class T> T rd(Ptr a) { T v; memcpy(&v, (const void*)a, sizeof v); return v; }
template <class T> void wr(Ptr a, T v) { memcpy((void*)a, &v, sizeof v); }
bool take(Ptr a, u8 bit) { const u8 v = rd<u8>(a); if (!(v & bit)) return false; wr<u8>(a, (u8)(v & ~bit)); return true; }
template <class R, class... A> R at(u32 rva, A... a) { return reinterpret_cast<R (*)(A...)>(g_base + rva)(a...); }

// What happened, for the log: each text and key once.
struct Note { const char* text; u32 a, b; };
constexpr int kNotes = 256, kSeen = 4096, kMaxNotes = 1200;
SRWLOCK g_noteLock = SRWLOCK_INIT;
Note g_notes[kNotes];
int g_noteCount;
std::atomic<u32> g_seen[kSeen];
void note(const char* text, u32 a, u32 b = 0) {
    u32 k = (((u32)(Ptr)text * 0x9E3779B1u) ^ a) * 0x01000193u;
    k ^= k >> 15;
    k |= 1;
    for (u32 i = 0; i < 8; i++) {
        u32 none = 0;
        std::atomic<u32>& s = g_seen[(k + i) % kSeen];
        if (s.load(std::memory_order_relaxed) == k) return;
        if (s.compare_exchange_strong(none, k)) {
            AcquireSRWLockExclusive(&g_noteLock);
            if (g_noteCount < kNotes) g_notes[g_noteCount++] = {text, a, b};
            ReleaseSRWLockExclusive(&g_noteLock);
            return;
        }
        if (none == k) return;
    }
}

// ---- The game's own helpers ----
constexpr u32 kIsLocal = 0x4DA28F0, kIsLead = 0x0E8D610, kIsDead = 0x4E23920, kRelGroup = 0x4FC0450, kPlayerInfo = 0x4DA6540,
    kGroupOf = 0x5226DC0, kInGroup = 0x39A4D80, kSafeZone = 0x5069EB0, kPedFlags = 0x4EF6280, kHealth = 0x5049640,
    kProofs = 0x03DDB40, kUnlockReserves = 0x597FFA0, kFromHandle = 0x041E240, kUnpackPos = 0x4DC3790, kInputId = 0x0B1B050,
    kTargetingBlocked = 0x0D1B500, kPlayerPed = 0xAB56E38, kIsFriendly = 0x4FE0120, kAreaBit = 0x4F68BD0;
// CPed* of a script's ped reference, the one the ped natives use. Address and bytes as in Kerosene's notes.
constexpr u32 kPedOf = 0x526E340;
bool g_canResolve;
constexpr char kPedOfBytes[] = "\x56\x48\x83\xEC\x20\xE8\x86\x8F\x1C\xFB\x48\x85";
u32 idOf(Ptr e) { return rd<u32>(e + 0x9C); }
u32 shortId(Ptr e) { return idOf(e) & 0x1FFFF; }
bool isPed(Ptr e) { return e && rd<u8>(e + 0x30) == 3; }
bool isMe(Ptr e) { return e && at<u8>(kIsLocal, idOf(e)) != 0; }
bool isLeadPed(Ptr e) { return at<u8>(kIsLead, e) != 0; }
bool isBody(Ptr e) { const u32 b = g_body.load(std::memory_order_relaxed); return b != kNoBody && isPed(e) && idOf(e) == b; }
bool alive(Ptr e) { return at<u8>(kIsDead, idOf(e)) == 0; }
Ptr player() { return rd<Ptr>((Ptr)g_base + kPlayerPed); }
Ptr playerInfo() { const Ptr p = player(); return p ? at<Ptr>(kPlayerInfo, idOf(p)) : 0; }
Ptr targeting() { const Ptr i = playerInfo(); return i ? rd<Ptr>(i + 0x10B0) : 0; }
bool isAlly(Ptr e) {
    const Ptr rel = at<Ptr>(kRelGroup, e);
    if (rel && rd<u32>(rel + 0x10) == 0xA448EF1C) return true;  // rel_player_ally
    const Ptr me = player();
    const Ptr g = me ? at<Ptr>(kGroupOf, idOf(me)) : 0;
    return g && at<u8>(kInGroup, rd<Ptr>(g + 8), rd<u32>(g + 0x680), e) != 0;
}

// ---- Area rules: 96 bits ----
struct Bits { u32 w[3] = {}; };
constexpr Bits bits(std::initializer_list<int> l) { Bits b; for (int i : l) b.w[i >> 5] |= 1u << (i & 31); return b; }
constexpr Bits kCombat = bits({0x05, 0x07, 0x09, 0x0C, 0x0F, 0x10, 0x16, 0x17, 0x1B, 0x2F, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3F, 0x40, 0x41, 0x49, 0x4A, 0x51});
// A zone with one of these is a calm one (neighbourhood, club, safehouse): there every rule goes except kKeep's.
constexpr Bits kCalm = bits({0x05, 0x07, 0x09, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x16, 0x17, 0x18, 0x1B, 0x2F, 0x38, 0x39, 0x3A, 0x3B, 0x3E, 0x49, 0x51});
constexpr Bits kKeep = bits({0x11, 0x12, 0x13, 0x14, 0x15, 0x18, 0x53,                                      // vehicle theft
                             0x21, 0x22, 0x23, 0x25, 0x26, 0x2B, 0x2C, 0x2E, 0x30, 0x35, 0x47, 0x52, 0x55});  // jump and climb
constexpr Bits kFiringBits = bits({0x09, 0x0C, 0x37, 0x3F, 0x40, 0x41, 0x4A}), kMeleeBits = bits({0x10, 0x3B});
u32 lifted(u32 rules, int w, bool calm) {
    u32 m = calm ? ~kKeep.w[w] : kCombat.w[w];
    if (!(rules & kFiring)) m &= ~kFiringBits.w[w];
    if (!(rules & kMelee)) m &= ~kMeleeBits.w[w];
    return m;
}
bool liftedBit(u32 rules, u32 bit, bool calm) { return bit < 96 && (lifted(rules, (int)(bit >> 5), calm) >> (bit & 31) & 1); }
std::atomic<u64> g_zoneAt{0};
std::atomic<u32> g_raw[3];  // the area rules last seen on the player, for the report
void markZone() { g_zoneAt.store(GetTickCount64(), std::memory_order_relaxed); }
bool inZone() { return GetTickCount64() - g_zoneAt.load(std::memory_order_relaxed) < 2000; }

#define HOOK(R, Name, ...) R (*o##Name)(__VA_ARGS__); R h##Name(__VA_ARGS__)

// ---- Whom the player may go for ----
constexpr u32 kCannotFireAtPed = 0x27FE400;
HOOK(u32, CannotFireAtPed, Ptr me, Ptr t, u8 trait);
bool nonCombatant(Ptr t) {
    const Ptr me = player();
    if (!me) return true;
    Ours guard;
    const u32 r = oCannotFireAtPed ? oCannotFireAtPed(me, t, 1) : at<u32>(kCannotFireAtPed, me, t, (u8)1);
    return (r & 0xFF) == 0x19;
}
bool knownAdult(Ptr t) {
    const u32 v = ~idOf(t);
    for (u32 i = 0; i < 8; i++) if (g_adults[(v * 0x9E3779B1u >> 22) + i & 1023].load(std::memory_order_relaxed) == v) return true;
    return false;
}
// Someone whose protection the owner's settings lift.
bool open(Ptr t) {
    const u32 r = on();
    if (!r || !isPed(t) || t == player() || isMe(t)) return false;
    if (isBody(t)) return true;  // dead, and nobody's friend any more, also while the partner is protected
    if ((r & kAdultsToo) && inZone() && knownAdult(t)) return alive(t);  // marked as a non-combatant or not
    return (r & kPeople) && (r & (isLeadPed(t) ? kPartner : kStory)) && alive(t) && !nonCombatant(t);
}
// Also anyone ordinary in a restricted place.
bool may(Ptr t) {
    if (open(t)) return true;
    const u32 r = on();
    return (r & kZones) && (r & kFiring) && inZone() && isPed(t) && t != player() && !isMe(t) && !isLeadPed(t) && !isAlly(t) && !nonCombatant(t);
}
enum Aim { kNobody, kMay, kMayNot };
Aim aimed(Ptr tg) {
    Aim a = kNobody;
    for (u32 off : {0xF70u, 0xF80u, 0x4E0u}) {
        const Ptr t = tg ? rd<Ptr>(tg + off) : 0;
        if (!isPed(t)) continue;
        if (!may(t)) return kMayNot;
        a = kMay;
    }
    return a;
}
bool zoneFire() { const u32 r = on(); return (r & kZones) && (r & kFiring) && inZone(); }
bool freeToAim(Ptr tg) { const Aim a = aimed(tg); return a == kMay || (a == kNobody && zoneFire()); }

// ---- Protection lifted from one person, remembered, and given back ----
HOOK(void, SetInvincible, Ptr hd, u8 v);
HOOK(void, SetCompanionInvincible, Ptr hd, Ptr hc, u8 v);
constexpr u32 kSetCompanionInvincible = 0x4BBC750, kSetInvincible = 0x151A710;
constexpr u32 kProofBits = 0x0F3F, kCompanionProofs = 0x702;
// Person flags 463, 465 (bullets pass), 722 (damage dropped), 844 (no lock-on); the per-frame copy is 0x8C further on.
constexpr struct { u32 off; u8 bit; } kFlagBytes[] = {{0x49, 0x80}, {0x4A, 2}, {0x6A, 4}, {0x79, 0x10}};
constexpr int kFlagCount = (int)std::size(kFlagBytes);
struct Lift { Ptr ped = 0; u64 until = 0; u32 id = 0, p10 = 0, p14 = 0, source = 0, flags = 0; bool invincible = false, locked = false, lead = false, added = false, body = false, noDie = false; };
constexpr int kLifts = 32;
constexpr u64 kLiftMs = 10000;
SRWLOCK g_liftLock = SRWLOCK_INIT;
Lift g_lift[kLifts];
std::atomic<int> g_lifts{0};
Lift* findLift(Ptr ped, u32 id, bool add) {  // lock held
    Lift* spare = nullptr;
    for (Lift& l : g_lift) {
        if (l.ped == ped && l.id == id) return &l;
        if (!l.ped && !spare) spare = &l;
    }
    if (!add || !spare) return nullptr;
    *spare = Lift{};
    spare->ped = ped;
    spare->id = id;
    g_lifts++;
    return spare;
}
bool isLifted(Ptr ped) {
    if (!g_lifts.load(std::memory_order_relaxed) || !isPed(ped)) return false;
    AcquireSRWLockShared(&g_liftLock);
    const bool r = findLift(ped, idOf(ped), false) != nullptr;
    ReleaseSRWLockShared(&g_liftLock);
    return r;
}
// The game changes its mind about someone whose protection is lifted: remembered instead of done.
template <class F> bool wish(Ptr ped, F change) {
    if (!g_lifts.load(std::memory_order_relaxed) || !isPed(ped)) return false;
    AcquireSRWLockExclusive(&g_liftLock);
    Lift* l = findLift(ped, idOf(ped), false);
    if (l) change(*l);
    ReleaseSRWLockExclusive(&g_liftLock);
    return l != nullptr;
}
Ptr ownerOf(Ptr a) { return rd<Ptr>(a) & ~(Ptr)15; }
void setLock(Ptr hd, Ptr hc, u8 v) {
    if (oSetCompanionInvincible) oSetCompanionInvincible(hd, hc, v);
    else at<void>(kSetCompanionInvincible, hd, hc, v);
}
void lift(Ptr ped) {
    const u32 id = idOf(ped), name = id & 0x1FFFF;
    const u64 until = GetTickCount64() + kLiftMs;
    const bool body = isBody(ped), lead = !body && isLeadPed(ped), mercy = lead && (on() & kMercy);  // before the guard, which silences on()
    Ours guard;
    AcquireSRWLockExclusive(&g_liftLock);
    const int before = g_lifts;
    Lift* l = findLift(ped, id, true);
    const bool first = g_lifts != before, known = l != nullptr;
    if (l) { l->until = until; l->lead = lead; l->body = body; }
    ReleaseSRWLockExclusive(&g_liftLock);
    if (!known) return;  // more people than can be remembered: they keep their protection
    Lift f;
    if (const Ptr c = at<Ptr>(kProofs, id)) {
        f.p10 = rd<u32>(c + 0x10) & kProofBits;
        f.p14 = rd<u32>(c + 0x14) & kProofBits;
        f.source = rd<u32>(c + 0x18);
        if (f.p10) wr<u32>(c + 0x10, rd<u32>(c + 0x10) & ~kProofBits);
        if (f.p14) wr<u32>(c + 0x14, rd<u32>(c + 0x14) & ~kProofBits);
        if (f.source == 1 || f.source == 2) wr<u32>(c + 0x18, 0);
        else f.source = 0;
    }
    if (const Ptr p = at<Ptr>(kPedFlags, id))
        for (int i = 0; i < kFlagCount; i++) {
            if (take(p + kFlagBytes[i].off, kFlagBytes[i].bit)) f.flags |= 1u << i;
            take(p + kFlagBytes[i].off + 0x8C, kFlagBytes[i].bit);
        }
    const Ptr hc = at<Ptr>(kHealth, id), hd = hc ? rd<Ptr>(hc + 0x20) : 0;
    if (hd && body) wr<u8>(hd + 0x89, 0);  // nothing else about a dead one's health is touched
    else if (hd) {
        const int reserve = rd<int>(hd + 0xB4);
        const bool owned = rd<Ptr>(hd + 0xD20) != 0;
        f.invincible = rd<u8>(hd + 0x89) || rd<u8>(hd + 0x88);
        f.locked = owned && ((rd<u8>(hc + 0x17) & 2) || !rd<u8>(hd + 0x124));
        if (f.invincible) wr<u8>(hd + 0x89, 0);
        if (mercy) {  // everything else goes, "cannot die" stays, or is added
            // "Can die" (+124) being off proves nothing: the player has it off too, and Lucia had it off without the rest of
            // the lock when one shot killed her (seen in the running game, 2026-12-18). Only the companion mark counts.
            f.added = owned && !(rd<u8>(hc + 0x17) & 2);
            f.noDie = f.added && first && !rd<u8>(hd + 0x124);
            if (f.added) { note("person %05x: cannot-die put on", name); setLock(hd, hc, 1); wr<u8>(hd + 0x89, 0); }  // the lock also says "invincible"
            f.locked = false;
        }
        if (f.locked) {
            setLock(hd, hc, 0);
            take(hc + 0x17, 2);
            if (!rd<u8>(hd + 0x124)) wr<u8>(hd + 0x124, 1);  // "can die"
        }
        if (owned && !mercy && (f.invincible || f.locked || (first && reserve < 6))) at<void>(kUnlockReserves, hd);
        if (first) note("person %05x: the player goes for them, health reserve %u", name, (u32)reserve);
    }
    if (f.p10 | f.p14 | f.source) note("person %05x: damage proofs lifted, %x", name, f.p10 | f.p14 | f.source << 16);
    if (f.flags) note("person %05x: protecting flags lifted, %x", name, f.flags);
    if (f.invincible || f.locked) note("person %05x: cannot-die lifted, %x", name, (u32)f.invincible | (u32)f.locked << 1);
    AcquireSRWLockExclusive(&g_liftLock);
    if ((l = findLift(ped, id, true)) != nullptr) {
        l->until = until;
        l->lead = lead;
        l->body = body;
        l->p10 |= f.p10;
        l->p14 |= f.p14;
        l->flags |= f.flags;
        if (f.source) l->source = f.source;
        l->invincible |= f.invincible;
        l->locked |= f.locked;
        l->added |= f.added;
        l->noDie |= f.noDie;
    }
    ReleaseSRWLockExclusive(&g_liftLock);
}
void giveBack(const Lift& l) {
    u32 id = 0;
    u8 type = 0;
    if (!memRead((void*)(l.ped + 0x9C), &id, 4) || id != l.id || !memRead((void*)(l.ped + 0x30), &type, 1) || type != 3 || !alive(l.ped)) return;
    Ours guard;
    if (const Ptr c = at<Ptr>(kProofs, id)) {
        if (l.p10) wr<u32>(c + 0x10, rd<u32>(c + 0x10) | l.p10);
        if (l.p14) wr<u32>(c + 0x14, rd<u32>(c + 0x14) | l.p14);
        if (l.source && !rd<u32>(c + 0x18)) wr<u32>(c + 0x18, l.source);
    }
    if (const Ptr p = at<Ptr>(kPedFlags, id))
        for (int i = 0; i < kFlagCount; i++)
            if (l.flags >> i & 1) wr<u8>(p + kFlagBytes[i].off, (u8)(rd<u8>(p + kFlagBytes[i].off) | kFlagBytes[i].bit));
    const Ptr hc = at<Ptr>(kHealth, id), hd = hc ? rd<Ptr>(hc + 0x20) : 0;
    if (!hd) return;
    if (l.locked) setLock(hd, hc, 1);
    else if (l.added) {
        setLock(hd, hc, 0);
        if (l.noDie) wr<u8>(hd + 0x124, 0);
    }
    if (l.invincible) {
        if (oSetInvincible) oSetInvincible(hd, 1);
        else at<void>(kSetInvincible, hd, (u8)1);
    }
}
bool goFor(Ptr t) { if (!open(t)) return false; lift(t); return true; }

void hSetInvincible(Ptr hd, u8 v) {
    if (on() && hd && wish(ownerOf(hd + 0xD20), [&](Lift& l) { l.invincible = v != 0; })) v = 0;
    oSetInvincible(hd, v);
}
void hSetCompanionInvincible(Ptr hd, Ptr hc, u8 v) {
    if (on() && !(on() & kMercy) && hd && wish(ownerOf(hd + 0xD20), [&](Lift& l) { l.locked = v != 0; })) {
        Ours guard;
        oSetCompanionInvincible(hd, hc, 0);
        return;
    }
    oSetCompanionInvincible(hd, hc, v);
}
HOOK(void, SetCompanionProofs, Ptr c, u8 v) {
    if (on() && c && wish(ownerOf(c + 8), [&](Lift& l) { l.p10 = v ? l.p10 | kCompanionProofs : l.p10 & ~kCompanionProofs; })) v = 0;
    oSetCompanionProofs(c, v);
}
HOOK(void, SetProofBit, Ptr c, u32 bit, u8 v) {
    if (on() && c && bit < 32 && (kProofBits >> bit & 1) &&
        wish(ownerOf(c + 8), [&](Lift& l) { l.p10 = v ? l.p10 | 1u << bit : l.p10 & ~(1u << bit); })) v = 0;
    oSetProofBit(c, bit, v);
}
HOOK(void, ApplyHealthConfig, Ptr e, Ptr cfg, u8 reset) {
    oApplyHealthConfig(e, cfg, reset);
    if (on() && isLifted(e) && open(e)) lift(e);
}

// ---- Area rules ----
bool calmAt(Ptr pos, u32 id);
bool calmAt(Ptr pos);
HOOK(u8, AreaBit, Ptr pos, u32 id, u32 bit) {
    const u8 r = oAreaBit(pos, id, bit);
    const u32 rules = on();
    if (!r || !(rules & kZones) || !at<u8>(kIsLocal, id)) return r;
    if (!liftedBit(rules, bit, false) && !(liftedBit(rules, bit, true) && calmAt(pos, id))) { note("area rule %x kept", bit); return r; }
    markZone();
    note("area rule %x lifted", bit);
    return 0;
}
HOOK(u8, AreaSpot, Ptr pos, u32 bit) {
    const u8 r = oAreaSpot(pos, bit);
    const u32 rules = on();
    if (!r || !(rules & kZones) || !pos) return r;
    if (!liftedBit(rules, bit, false) && !(liftedBit(rules, bit, true) && calmAt(pos))) return r;
    const Ptr me = player();
    if (!me) return r;
    alignas(16) float mine[4] = {};
    alignas(16) u8 packed[16];
    memcpy(packed, (const void*)(me + 0x70), 16);
    at<void>(kUnpackPos, (const u8*)packed, (float*)mine);
    const float x = rd<float>(pos) - mine[0], y = rd<float>(pos + 4) - mine[1], z = rd<float>(pos + 8) - mine[2];
    if (x * x + y * y + z * z > 900.f) return r;
    note("area rule %x lifted at a spot near the player", bit);
    return 0;
}
bool calmAt(Ptr pos, u32 id) {
    for (u32 b : {0x09u, 0x11u, 0x05u}) if (oAreaBit(pos, id, b)) return true;
    return false;
}
bool calmAt(Ptr pos) {
    for (u32 b : {0x09u, 0x11u, 0x05u}) if (oAreaSpot(pos, b)) return true;
    return false;
}
HOOK(u8, AreaMask, Ptr pos, u32 id, const Bits* mask, Ptr item) {
    const u8 r = oAreaMask(pos, id, mask, item);
    const u32 rules = on();
    if (!r || !mask || !(rules & kZones) || !at<u8>(kIsLocal, id)) return r;
    const bool calm = oAreaBit && calmAt(pos, id);
    Bits left;
    for (int i = 0; i < 3; i++) left.w[i] = mask->w[i] & ~lifted(rules, i, calm);
    if (!memcmp(&left, mask, sizeof left)) return r;
    markZone();
    note("area mask lifted: %08x %08x", mask->w[0], mask->w[1]);
    return left.w[0] | left.w[1] | left.w[2] ? oAreaMask(pos, id, &left, item) : (u8)0;
}
// Per-frame weapon blocks on the player. The lasting ones are script flags: WeaponFreedom's.
void clearPlayer(u32 rules) {
    const Ptr me = player();
    if (!me) return;
    const u32 id = idOf(me);
    if (const Ptr f = at<Ptr>(kPedFlags, id)) {
        if (take(f + 0xE4, 0x10)) note("weapon equip block (flag 580) lifted", 0);
        if (take(f + 0xED, 4)) note("weapon use block (flag 650) lifted", 0);
        if ((rules & kMelee) && take(f + 0x9F, 2)) note("weapon use block (flag 25) lifted", 0);
    }
    if (const Ptr i = at<Ptr>(kPlayerInfo, id)) {
        if ((rules & kFiring) && take(i + 0x100A, 0x40)) note("firing block lifted", 0);
        const Ptr t = rd<Ptr>(i + 0x10A8);
        if (t && take(t + 0xCB3, 0xA0)) note("defensive stance lifted", 0);
    }
    const Ptr s = at<Ptr>(kSafeZone, id);
    const Ptr sub = s && !rd<u8>(s + 0xD7) ? rd<Ptr>(s + 0xB0) : 0;
    if (sub && rd<u8>(sub + 0x7E)) { wr<u8>(sub + 0x7E, 0); note("safe zone weapon ban lifted", 0); }
}
HOOK(u8, AreaCollect, Ptr ctx, Ptr volume) {
    const u8 r = oAreaCollect(ctx, volume);
    const Ptr m = ctx ? rd<Ptr>(ctx + 0x10) : 0;
    const u32 rules = on();
    if (!m) return r;
    const Bits raw = rd<Bits>(m);
    for (int i = 0; i < 3; i++) g_raw[i].store(raw.w[i], std::memory_order_relaxed);
    if (!(rules & kZones)) return r;
    Bits left;
    bool calm = false;
    for (int i = 0; i < 3; i++) calm |= (raw.w[i] & kCalm.w[i]) != 0;
    for (int i = 0; i < 3; i++) left.w[i] = raw.w[i] & ~lifted(rules, i, calm);
    if (memcmp(&left, &raw, sizeof raw)) {
        markZone();
        wr(m, left);
        note("area rules on the player: %08x %08x ..", raw.w[0], raw.w[1]);
        note(".. third word %08x, calm %u", raw.w[2], calm);
    }
    if (inZone()) clearPlayer(rules);
    return r;
}
HOOK(u64, NoCombatTag, u64 a, u64 b, u64 c, u64 d) {
    const u64 r = oNoCombatTag(a, b, c, d);
    if (!(r & 0xFF) || !(on() & kZones)) return r;
    markZone();
    note("the neighbourhood's weapon hold lifted", 0);
    return 0;
}
// Why the player can't use a weapon. Being dead, swimming, climbing and the like stay.
u32 reason(u32 r, u32 rules) {
    bool go = false;
    switch (r) {
    case 0x09: case 0x14: case 0x15: case 0x26: markZone(); go = true; break;  // hold, venue, zone, safe zone
    case 0x04: case 0x27: go = true; break;                                    // flags 25 and 650
    case 0x28: go = (rules & kFiring) && inZone(); break;                       // DISABLE_PLAYER_FIRING
    case 0x0A: case 0x2E: go = inZone(); break;                                 // held back for a moment
    }
    note(go ? "weapon block reason %x lifted" : "weapon block reason %x kept", r);
    return go ? 0 : r;
}
HOOK(u32, BlockReason, Ptr ped) {
    const u32 r = oBlockReason(ped), rules = on();
    return r && (rules & kZones) && isMe(ped) ? reason(r, rules) : r;
}
HOOK(u32, BlockInner, Ptr ped, u32* flags) {
    u32 r = oBlockInner(ped, flags);
    const u32 rules = on();
    if (!r || !(rules & kZones) || !isMe(ped)) return r;
    if (r == 0x0A && flags && inZone()) {  // answers before the physical checks: asked again with them
        u32 f = *flags | 1;
        r = oBlockInner(ped, &f);
        if (!r) return 0;
    }
    return reason(r, rules);
}
HOOK(u8, CanEquip, Ptr ped, Ptr item, Ptr params) {
    const u32 rules = on();
    if ((rules & kZones) && inZone() && isMe(ped)) clearPlayer(rules);
    return oCanEquip(ped, item, params);
}
HOOK(void, DisableFiring, u8 who, u8 off) {
    if (off && zoneFire()) { note("a script's firing block ignored", who); return; }
    oDisableFiring(who, off);
}
constexpr struct { u32 hash, rule; } kInputs[] = {
    {0x07CE1E61, kFiring}, {0xF84FA74F, kZones}, {0xB238FE0B, kZones}, {0x09ADD391, kZones}, {0xAC4BD4F1, kZones}, {0xE30CD707, kZones},
    {0x73846677, kFiring}, {0x733901F3, kFiring}, {0x50BA1A77, kFiring}, {0xD7CAFCEF, kZones}, {0xF4330038, kFiring}, {0xEE2804D0, kZones},
    {0x27AD4433, kFiring}, {0x889A626F, kZones}, {0x0C97BAC7, kZones}, {0x215BD5F2, kMelee}, {0x72C288E6, kMelee}, {0xB5EEEFB7, kMelee},
    {0x6070D032, kZones}, {0x8FFC75D6, kZones}};  // the last: INPUT_SPRINT
constexpr int kInputCount = (int)std::size(kInputs);
struct InputMap { Ptr map = 0; u32 id[kInputCount] = {}; };
InputMap g_maps[8];
int g_mapCount;
SRWLOCK g_mapLock = SRWLOCK_INIT;
bool keepInput(Ptr map, const void* id) {
    const u32 rules = on();
    if (!(rules & kZones) || !map || !id || !inZone()) return false;
    const u32 want = rd<u32>((Ptr)id) & 0xFFFFFF;
    if (!want) return false;
    AcquireSRWLockExclusive(&g_mapLock);
    const InputMap* m = nullptr;
    for (int i = 0; i < g_mapCount; i++) if (g_maps[i].map == map) m = &g_maps[i];
    if (!m && g_mapCount < (int)std::size(g_maps)) {
        InputMap& n = g_maps[g_mapCount++];
        n.map = map;
        for (int i = 0; i < kInputCount; i++) {
            u32 out[2] = {};
            at<void>(kInputId, map, (u32*)out, (u32)kInputs[i].hash);
            n.id[i] = out[0] & 0xFFFFFF;
        }
        m = &n;
    }
    bool keep = false;
    for (int i = 0; m && i < kInputCount; i++) keep |= m->id[i] == want && (rules & kInputs[i].rule);
    ReleaseSRWLockExclusive(&g_mapLock);
    if (keep) note("weapon input %x kept usable", want);
    return keep;
}
HOOK(void, InputOff, Ptr map, const void* id, u32 flag) { if (!keepInput(map, id)) oInputOff(map, id, flag); }
HOOK(void, InputsOff, Ptr map, const void* id, u32 flag) { if (!keepInput(map, id)) oInputsOff(map, id, flag); }

// ---- Holding the weapon up, the crosshair ----
bool raise(Ptr ped) {
    const u32 r = on();
    return r && isMe(ped) && (((r & kZones) && inZone()) || aimed(targeting()) == kMay);
}
HOOK(u8, Defensive, Ptr ped, u32 flags) {
    const u8 r = oDefensive(ped, flags);
    if (!r || !raise(ped)) return r;
    note("defensive answer lifted", 0);
    return 0;
}
u8 holdBack(u8 r, Ptr self, u32 which) {
    if (!r || !self || !raise(rd<Ptr>(self + 8))) return r;
    note("weapon held down, lifted (%u)", which);
    return 0;
}
HOOK(u8, HoldBack0, Ptr self) { return holdBack(oHoldBack0(self), self, 0); }
HOOK(u8, HoldBack1, Ptr self) { return holdBack(oHoldBack1(self), self, 1); }
HOOK(u8, HoldBack2, Ptr self) { return holdBack(oHoldBack2(self), self, 2); }
HOOK(u32, Reticle, Ptr hud, Ptr ped, Ptr weapon, u8* blocked) {
    const u32 r = oReticle(hud, ped, weapon, blocked);
    if (blocked && *blocked && raise(ped) && aimed(targeting()) != kMayNot) *blocked = 0;
    return r;
}

// ---- Whom the player can aim and shoot at ----
HOOK(u32, ZoneBlock, Ptr me, Ptr t) {
    const u32 r = oZoneBlock(me, t);
    if (!r || !on() || !isMe(me)) return r;
    if (on() & kZones) markZone();
    if (isPed(t) ? !may(t) : !zoneFire()) return r;
    note("no-violence zone answer %x lifted", r);
    return 0;
}
HOOK(u8, TargetInZone, Ptr me, Ptr t, Ptr pos) {
    const u8 r = oTargetInZone(me, t, pos);
    if (!r || !on() || !isMe(me)) return r;
    if (on() & kZones) markZone();
    if (isPed(t) ? !may(t) : !zoneFire()) return r;
    note("no-combat zone around the target lifted", 0);
    return 0;
}
u32 hCannotFireAtPed(Ptr me, Ptr t, u8 trait) {
    const u32 r = oCannotFireAtPed(me, t, trait);
    if (!(r & 0xFF) || !on() || !isMe(me) || ((r & 0xFF) == 0x19 && !open(t))) return r;
    if (!goFor(t) && !may(t)) return r;
    note("aim refusal %x lifted", r & 0xFF);
    return 0;
}
HOOK(u32, FireAtTarget, Ptr me, Ptr t, Ptr flags) {
    const u32 r = oFireAtTarget(me, t, flags);
    if (!on() || !t || !isMe(me)) return r;
    const bool ok = goFor(t) || (r && may(t));
    if (!r) return r;
    if (ok && isBody(t)) note("the partner's body: fire answer %x", r);
    if (!ok || !((r >= 5 && r <= 7) || r == 0x18 || r == 0x29 || r == 0x2A)) { note("fire refusal %x kept", r); return r; }
    note("fire refusal %x lifted", r);
    return 0;
}
HOOK(u32, AttackTarget, Ptr me, Ptr t, u32 a, u8 b, u8 c) {
    const u32 r = oAttackTarget(me, t, a, b, c);
    if (!on() || !t || !isMe(me)) return r;
    const bool ok = goFor(t) || (r && may(t));
    if (!r) return r;
    if (!ok || r < 0x19 || r > 0x1C) { note("attack refusal %x kept", r); return r; }
    note("attack refusal %x lifted", r);
    return 0;
}
HOOK(u8, FireAtEntity, Ptr me, Ptr weapon, Ptr t) {
    const u8 r = oFireAtEntity(me, weapon, t);
    if (!on() || !t || !isMe(me)) return r;
    if (!isPed(t)) return !r && rd<u8>(t + 0x30) != 2 && zoneFire() ? (u8)1 : r;
    const bool ok = goFor(t);
    if (r || !(ok || may(t))) return r;
    note("person %05x: may be shot at", shortId(t));
    return 1;
}
HOOK(u8, FireAtVehicle, Ptr me, Ptr v, Ptr weapon) {
    const u8 r = oFireAtVehicle(me, v, weapon);
    return !r && v && (on() & kPeople) == kPeople && isMe(me) ? (u8)1 : r;
}
HOOK(u32, UseCode, Ptr ped, u8 a, u8 b, Ptr sel) {
    const u32 r = oUseCode(ped, a, b, sel);
    if (r == 1 || !on() || !isMe(ped)) return r;
    if ((r == 0x19 || r == 0x1A || r == 0x1F || r == 0x21 || r == 0x23) && freeToAim(targeting())) {
        note("weapon use answer %x lifted", r);
        return 1;
    }
    note("weapon use answer %x kept", r);
    return r;
}
HOOK(void, UpdateLocks, Ptr tg, Ptr a, Ptr b) {
    if (!on() || !tg || tg != targeting()) { oUpdateLocks(tg, a, b); return; }
    const bool zone = zoneFire();
    if (zone) wr<u8>(tg + 0x15F0, 1);  // "already locked", so that it does not announce a new lock every frame
    oUpdateLocks(tg, a, b);
    if (zone) { wr<u8>(tg + 0x15F0, 0); wr<u8>(tg + 0x15F1, 0); }
    const u8 l2 = rd<u8>(tg + 0x15F2), l3 = rd<u8>(tg + 0x15F3);
    if ((l2 || l3) && freeToAim(tg)) {
        note("weapon safety lifted (%u, %u)", l2, l3);
        wr<u8>(tg + 0x15F2, 0);
        wr<u8>(tg + 0x15F3, 0);
    }
}
HOOK(Ptr, SafetyTarget, Ptr tg) {
    const Ptr t = oSafetyTarget(tg);
    if (!t || !tg || !on() || !isMe(rd<Ptr>(tg + 8))) return t;
    if (isPed(t) ? !goFor(t) && !may(t) : !zoneFire()) return t;
    note("weapon safety for %05x lifted", shortId(t));
    return 0;
}
HOOK(u8, LockOnFilter, Ptr t) {
    const u8 r = oLockOnFilter(t);
    if (r || isBody(t) || !open(t)) return r;
    note("person %05x: lock-on allowed", shortId(t));
    return 1;
}
HOOK(u8, GunTaskGate, Ptr task, Ptr ped) {
    const u8 r = oGunTaskGate(task, ped);
    const Ptr tg = r && on() && isMe(ped) ? targeting() : 0;
    if (!tg || rd<u8>(tg + 0x15F0)) return r;
    Ptr t = rd<Ptr>(tg + 0xF80);
    if (!t) t = rd<Ptr>(tg + 0x4E0);
    if (!goFor(t)) return r;
    note("person %05x: gun action allowed", shortId(t));
    return 0;
}
HOOK(u8, FireGate, Ptr ped) {
    const u8 r = oFireGate(ped);
    const Ptr tg = !r && on() && isMe(ped) ? targeting() : 0;
    const Ptr t = tg ? rd<Ptr>(tg + 0x4E0) : 0;
    if (!goFor(t)) return r;
    alignas(16) u8 pos[16];
    memcpy(pos, (const void*)(ped + 0x70), 16);
    // Its other two tests, through our own hooks on them.
    if (at<u8>(kAreaBit, (u8*)pos, idOf(ped), 5u) || at<u8>(kTargetingBlocked, ped)) return r;
    note("person %05x: firing allowed", shortId(t));
    return 1;
}
HOOK(u8, TargetingOff, Ptr ped, u32 slot) {
    const u8 r = oTargetingOff(ped, slot);
    if (!r || !on() || !isMe(ped)) return r;
    const Ptr tg = targeting();
    if (!tg || !freeToAim(tg)) return r;
    for (u32 o : {0x15F0u, 0x15F2u, 0x15F3u}) wr<u8>(tg + o, 0);
    note("targeting block lifted (%u)", slot);
    return 0;
}
HOOK(u8, FireBlocked, Ptr ctx, u32 test) {
    const u8 r = oFireBlocked(ctx, test);
    if (!r || !ctx || !on() || !isMe(rd<Ptr>(ctx))) return r;
    const Ptr t = rd<Ptr>(ctx + 0x68);
    if (((test >= 4 && test <= 7) || test == 0x0D) && (isPed(t) ? may(t) : freeToAim(targeting()))) {
        note("trigger test %x lifted", test);
        return 0;
    }
    if (t) note("trigger test %x kept", test);
    return r;
}
// The calls of the friend test that decide about the player's aim and bullets. The first has the arguments the other
// way round and counts only for the lock-on.
constexpr u32 kFriendCalls[] = {0x16B23B3, 0x04E952A, 0x1240FF1, 0x351F331, 0x0DD5E68, 0x43FFD80, 0x36EDCF4, 0x103D139, 0x103D32F, 0x28054E0, 0x2528432};
constexpr int kFriendCallCount = (int)std::size(kFriendCalls);
HOOK(u8, IsFriendly, Ptr a, Ptr b, u8 c, u8 d, u8 e, u8 f) {
    const u64 from = (u64)((u8*)_ReturnAddress() - g_base) - 5;  // every one of them is a 5-byte call
    const u8 r = oIsFriendly(a, b, c, d, e, f);
    if (!r || !a || !b || !on()) return r;
    int i = 0;
    while (kFriendCalls[i] != from) if (++i == kFriendCallCount) return r;
    if (!i && !t_grading) return r;
    const Ptr me = i ? a : b, t = i ? b : a;
    if (!isMe(me) || !open(t) || (!i && isBody(t))) return r;  // no lock-on to the dead
    note("person %05x: not a friend for aim check %u", shortId(t), (u32)i);
    return 0;
}
HOOK(u8, IsThreat, u8 consider, Ptr t, Ptr me) { Grading g; return oIsThreat(consider, t, me); }
void allowLockOn(Ptr t) {
    if (!(on() & kPeople) || !isPed(t)) return;
    const Ptr f = at<Ptr>(kPedFlags, idOf(t));
    if (f && ((rd<u8>(f + 0x79) | rd<u8>(f + 0x105)) & 0x10)) goFor(t);
}
HOOK(float, Score0, Ptr tg, Ptr t, Ptr rec) { allowLockOn(t); return oScore0(tg, t, rec); }
HOOK(float, Score1, Ptr tg, Ptr t, Ptr rec) { allowLockOn(t); return oScore1(tg, t, rec); }
HOOK(float, Score2, Ptr tg, Ptr t, Ptr rec) { allowLockOn(t); return oScore2(tg, t, rec); }

// ---- What the player's attacks do ----
HOOK(u8, IsImmune, Ptr e, Ptr event) {
    if (!on() || !isLifted(e) || !open(e)) return oIsImmune(e, event);
    lift(e);
    note("person %05x: not immune", shortId(e));
    return 0;
}
HOOK(u8, CanBeDamaged, Ptr e) {
    const u8 r = oCanBeDamaged(e);
    return !r && on() && isLifted(e) && open(e) ? (u8)1 : r;
}
HOOK(u8, IgnoreHit, Ptr t, Ptr me, u32 type, u8* skip) {
    const u8 r = oIgnoreHit(t, me, type, skip);
    if (!on() || !isMe(me) || !goFor(t)) return r;
    note("person %05x: hit by the player's bullet, ignored by the game = %u", shortId(t), r || (skip && *skip));
    if (skip) *skip = 0;
    return 0;
}
HOOK(u8, BulletCollides, Ptr e) {
    const u8 r = oBulletCollides(e);
    return !r && on() && isLifted(e) && open(e) ? (u8)1 : r;
}
HOOK(u8, BulletTest, Ptr t, Ptr shooter, Ptr info, float radius, Ptr pos, Ptr bound, Ptr mat, Ptr ammo) {
    if (on() && isPed(t) && isMe(shooter)) goFor(t);
    return oBulletTest(t, shooter, info, radius, pos, bound, mat, ammo);
}
HOOK(u8, BulletHurts, Ptr bullet, Ptr hit, u8 check) {
    const u8 r = oBulletHurts(bullet, hit, check);
    if (!on() || !bullet || !hit) return r;
    const Ptr t = at<Ptr>(kFromHandle, rd<u32>(hit + 0x10));
    if (!isPed(t) || !isMe(at<Ptr>(kFromHandle, rd<u32>(bullet + 0x2C))) || !goFor(t) || r || !(rd<float>(bullet + 0x210) > 0)) return r;
    note("person %05x: bullet damage allowed", shortId(t));
    return 1;
}
HOOK(u8, TakesDamage, Ptr e, Ptr by, Ptr id, u8 a, u8 b, Ptr c) {
    const u8 r = oTakesDamage(e, by, id, a, b, c);
    if (r || !on() || e == by || !isPed(e) || !(by ? isMe(by) : isLifted(e)) || !goFor(e)) return r;
    note("person %05x: damage allowed", shortId(e));
    return 1;
}
std::atomic<u32> g_partnerHits{0};
HOOK(void, DamageEvent, Ptr d, Ptr a, Ptr b) {
    Ptr t = 0;
    if (on() && d) {
        t = rd<Ptr>(d + 0x228);
        Ptr by = rd<Ptr>(d + 0x48);
        if (!by) by = rd<Ptr>(d + 0x40);
        if (!isPed(t) || !isMe(by) || !goFor(t)) t = 0;
        else {
            if (isLeadPed(t) && !isBody(t)) g_partnerHits++;
            note("person %05x: the player's damage arrives", shortId(t));
        }
    }
    oDamageEvent(d, a, b);
    if (t && isLifted(t) && open(t)) lift(t);  // it may have been set up again on the way
}

// ---- Gore on the partner's body ----
// The game takes no parts off some characters. Found 2026-12-18 in the running game: the routine that decides which parts a
// hit breaks (+26D7BA0) stops early for anyone with one of two markers, and the one that takes them off (+33A8E00) asks a last
// question. All three are answered for the dead double alone; everyone else gets the game's own answer.
bool bodyId(u32 id) { return on() && id != kNoBody && id == g_body.load(std::memory_order_relaxed); }
HOOK(u8, GoreMarkA, u32 id) {
    const u8 r = oGoreMarkA(id);
    if (!r || !bodyId(id)) return r;
    note("the partner's body: gore marker A lifted", 0);
    return 0;
}
HOOK(u8, GoreMarkB, u32 id) {
    const u8 r = oGoreMarkB(id);
    if (!r || !bodyId(id)) return r;
    note("the partner's body: gore marker B lifted", 0);
    return 0;
}
HOOK(u8, GoreAllowed, Ptr ped) {
    const u8 r = oGoreAllowed(ped);
    if (!on() || !isBody(ped)) return r;
    note("the partner's body: a part comes off, the game's own answer %x", r);
    return 1;
}

// ---- The list ----
struct Site { const char* name; u32 rva; const char* bytes; int size; void* hook; void** original; };
#define S(Name, rva, bytes) {#Name, rva, bytes, (int)sizeof(bytes) - 1, (void*)h##Name, (void**)&o##Name}
#define PUSH8 "\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53"
const Site g_sites[] = {
    S(CannotFireAtPed, kCannotFireAtPed, "\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x30"),
    S(SetInvincible, kSetInvincible, "\x38\x91\x89\x00\x00\x00"),
    S(SetCompanionInvincible, kSetCompanionInvincible, "\x56\x57\x53\x48\x83\xEC\x20"),
    S(SetCompanionProofs, 0x57638A0, "\x56\x53\x48\x83\xEC\x28\x89\xD3"),
    S(SetProofBit, 0x03DD960, "\x44\x8B\x51\x10\x41\x0F\xB6\xC0\x41\xB9\x01\x00\x00\x00"),
    S(ApplyHealthConfig, 0x151A630, "\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x30\x48\x89\xCF"),
    S(AreaBit, kAreaBit, "\x56\x57\x48\x83\xEC\x58"),
    S(AreaSpot, 0x5289370, "\x48\x83\xEC\x38\xC5\xF8\x28\x01\x48\x8D\x4C\x24\x20"),
    S(AreaMask, 0x05778D0, "\x41\x56\x56\x57\x53\x48\x81\xEC\xB8\x02\x00\x00"),
    S(AreaCollect, 0x40F3260, "\x56\x57\x48\x83\xEC\x28\x48\x89\xCE"),
    S(NoCombatTag, 0x012AC20, "\x48\x8B\x05\xB1\xFF\x86\x09"),
    S(BlockReason, 0x0632380, "\x56\x57\x48\x83\xEC\x28"),
    S(BlockInner, 0x379E800, "\x56\x57\x55\x53\x48\x83\xEC\x38"),
    S(CanEquip, 0x1466850, PUSH8 "\x48\x81\xEC\xD8\x00\x00\x00"),
    S(DisableFiring, 0x4512980, "\x53\x48\x83\xEC\x20\x89\xD3"),
    S(InputOff, 0x198C8A0, "\x41\x56\x56\x57\x53\x48\x83\xEC\x28"),
    S(InputsOff, 0x0E77590, "\x41\x56\x56\x57\x53\x48\x83\xEC\x28"),
    S(Defensive, 0x089F650, "\x56\x57\x48\x83\xEC\x28"),
    S(HoldBack0, 0x089F610, "\x53\x48\x83\xEC\x20"),
    S(HoldBack1, 0x089EA20, "\x56\x57\x53\x48\x83\xEC\x20"),
    S(HoldBack2, 0x40FB720, "\x56\x57\x53\x48\x83\xEC\x20"),
    S(Reticle, 0x27F23C0, PUSH8 "\x48\x81\xEC\x58\x04\x00\x00"),
    S(ZoneBlock, 0x08EC540, "\x41\x56\x56\x57\x55\x53\x48\x81\xEC\x80\x00\x00\x00"),
    S(TargetInZone, 0x0FB9530, "\x56\x57\x53\x48\x83\xEC\x30"),
    S(FireAtTarget, 0x37B5720, "\x56\x57\x48\x83\xEC\x28\x48\x89\xD6"),
    S(AttackTarget, 0x379E6E0, "\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x30\x49\x89\xD6"),
    S(FireAtEntity, 0x0D1C240, PUSH8 "\x48\x81\xEC\x98\x00\x00\x00"),
    S(FireAtVehicle, 0x0D1CC80, "\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x20\x48\x89\xCF"),
    S(UseCode, 0x17B34A0, "\x41\x57\x41\x56\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x50"),
    S(UpdateLocks, 0x103CD40, PUSH8 "\x48\x81\xEC\x18\x02\x00\x00"),
    S(SafetyTarget, 0x103B570, "\x56\x57\x48\x83\xEC\x28\x48\x89\xCE"),
    S(LockOnFilter, 0x2813110, "\x56\x57\x48\x83\xEC\x38"),
    S(GunTaskGate, 0x36F9A80, "\x41\x56\x56\x57\x53\x48\x83\xEC\x38"),
    S(FireGate, 0x0D1B470, "\x56\x48\x83\xEC\x40\xC5\xF8\x28\x41\x70"),
    S(TargetingOff, 0x0D1BB00, "\x41\x57\x41\x56\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x20"),
    S(FireBlocked, 0x03497A0, "\x41\x57\x41\x56\x56\x57\x53\x48\x81\xEC\x60\x01\x00\x00"),
    S(IsThreat, 0x27FEA40, "\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x38"),
    S(Score0, 0x27FE580, PUSH8 "\x48\x81\xEC\xA8\x00\x00\x00"),
    S(Score1, 0x2802490, PUSH8 "\x48\x81\xEC\xA8\x00\x00\x00"),
    S(Score2, 0x28016A0, PUSH8 "\x48\x81\xEC\xA8\x00\x00\x00"),
    S(IsImmune, 0x4626D50, "\x41\x57\x41\x56\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x40"),
    S(CanBeDamaged, 0x195AC80, "\x56\x57\x48\x83\xEC\x38\x48\x89\xCE"),
    S(IgnoreHit, 0x1F86400, PUSH8 "\x48\x83\xEC\x38"),
    S(BulletCollides, 0x1BA2310, "\x56\x48\x83\xEC\x20\x40\xB6\x01"),
    S(BulletTest, 0x25668C0, PUSH8 "\x48\x83\xEC\x68"),
    S(BulletHurts, 0x5893C80, "\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x28"),
    S(TakesDamage, 0x0540B00, "\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x38"),
    S(DamageEvent, 0x14046B0, PUSH8 "\x48\x81\xEC\x68\x05\x00\x00"),
    S(GoreMarkA, 0x4E52860, "\x89\xC8\x25\x00\x00\x3E\x00\x3D\x00\x00\x06\x00"),
    S(GoreMarkB, 0x4E725B0, "\x89\xC8\x25\x00\x00\x3E\x00\x3D\x00\x00\x06\x00"),
    S(GoreAllowed, 0x33A9680, "\x56\x48\x83\xEC\x20\x48\x89\xCE"),
};
}  // namespace

bool EngineFreedom::start(HMODULE module) {
    size_t size = 0;
    g_base = (u8*)getGameImage(&size);
    if (!g_base || size < kPlayerPed + 8) { log_.info("engine: the game image was not found; script level only"); return false; }
    // The whole list first. One function can be taken by another mod, but a list that does not fit is another game build,
    // and then the helpers above are not where they are called either.
    const int n = (int)std::size(g_sites);
    int fit = 0, calls = 0, in = 0;
    u8 have[64] = {};
    for (const Site& s : g_sites) {
        if (memRead(g_base + s.rva, have, (size_t)s.size) && !memcmp(have, s.bytes, (size_t)s.size)) fit++;
        else log_.info("engine: %s at +%x is not as expected (%02x %02x %02x %02x)", s.name, s.rva, have[0], have[1], have[2], have[3]);
    }
    for (u32 c : kFriendCalls) {
        const int rel = (int)(kIsFriendly - (c + 5));
        if (memRead(g_base + c, have, 5) && have[0] == 0xE8 && !memcmp(have + 1, &rel, 4)) calls++;
    }
    log_.info("engine: %d of %d functions and %d of %d calls are as expected", fit, n, calls, kFriendCallCount);
    if (fit * 10 < n * 9 || calls < kFriendCallCount - 1) { log_.info("engine: left alone; script level only"); return false; }
    for (const Site& s : g_sites) {
        if (hookInstall(module, g_base + s.rva, s.hook, s.original, s.bytes, s.size)) in++;
        else log_.info("engine: no hook on %s", s.name);
    }
    // No bytes are known for this one; the calls above prove it is the right function.
    if (memRead(g_base + kIsFriendly, have, 12) && hookInstall(module, g_base + kIsFriendly, (void*)hIsFriendly, (void**)&oIsFriendly, have, 12)) in++;
    else log_.info("engine: no hook on the friend test");
    g_canResolve = memRead(g_base + kPedOf, have, sizeof kPedOfBytes - 1) && !memcmp(have, kPedOfBytes, sizeof kPedOfBytes - 1);
    if (!g_canResolve) log_.info("engine: a ped cannot be looked up: the partner's body cannot be shot at");
    log_.info("engine: %d of %d hooks in, switched off until free roam", in, n + 1);
    return active_ = in > 0;
}
void EngineFreedom::set(const EngineRules& r) {
    if (!active_) return;
    u32 v = (r.partner ? kPartner : 0u) | (r.story ? kStory : 0u) | (r.mercy ? kMercy : 0u) | (r.people && r.zones ? kAdultsToo : 0u);
    if (r.zones) v |= kZones | (r.firing ? kFiring : 0u) | (r.melee ? kMelee : 0u);
    const u32 old = g_on.exchange(v);
    if (old != v) log_.info("engine: rules %02x -> %02x", old, v);
}
bool EngineFreedom::inPlace() { return (g_on & kZones) && inZone(); }
bool EngineFreedom::meet(const Entity& ped, const Entity& me, bool adult) {
    if (!g_canResolve || at<Ptr>(kPedOf, &me) != player() || !player()) return false;
    const Ptr p = at<Ptr>(kPedOf, &ped);
    if (!isPed(p) || p == player()) return false;
    if (adult && !knownAdult(p)) {
        const u32 v = ~idOf(p), home = v * 0x9E3779B1u >> 22;
        u32 i = 0;
        while (i < 8 && g_adults[home + i & 1023]) i++;
        g_adults[home + i % 8 & 1023] = v;  // all taken: the first makes way
    }
    return nonCombatant(p);
}
void EngineFreedom::body(const Entity& ped, const Entity& me) {
    if (!active_ || !g_canResolve || ped == body_) return;
    g_body = kNoBody;
    if (!ped.valid()) { body_ = ped; return; }
    const Ptr mine = at<Ptr>(kPedOf, &me);
    if (!mine || mine != player()) return;  // the player is changing: tried again next frame
    const Ptr p = at<Ptr>(kPedOf, &ped);
    if (!isPed(p) || p == mine) return;
    body_ = ped;
    g_body = idOf(p);
    log_.info("engine: person %05x is the partner's body: open to the player; gore markers %d %d", shortId(p),
              oGoreMarkA ? oGoreMarkA(idOf(p)) : -1, oGoreMarkB ? oGoreMarkB(idOf(p)) : -1);
}
unsigned EngineFreedom::partnerHits() { return g_partnerHits; }
void EngineFreedom::drain() {
    static Note n[kNotes];
    AcquireSRWLockExclusive(&g_noteLock);
    const int count = g_noteCount;
    for (int i = 0; i < count; i++) n[i] = g_notes[i];
    g_noteCount = 0;
    ReleaseSRWLockExclusive(&g_noteLock);
    for (int i = 0; i < count && lines_ < kMaxNotes; i++, lines_++) log_.info((std::string("engine: ") + n[i].text).c_str(), n[i].a, n[i].b);
}
void EngineFreedom::tick(unsigned long long now) {
    if (!active_) return;
    drain();
    const u32 r = g_on;
    Lift back[kLifts];
    int n = 0;
    AcquireSRWLockExclusive(&g_liftLock);
    for (Lift& l : g_lift)
        if (l.ped && (!(l.body ? r : r & (l.lead ? (u32)kPartner : kStory | kAdultsToo)) || now > l.until)) {
            back[n++] = l;
            l = Lift{};
            g_lifts--;
        }
    ReleaseSRWLockExclusive(&g_liftLock);
    for (int i = 0; i < n; i++) {
        giveBack(back[i]);
        if (lines_ < kMaxNotes) { lines_++; log_.info("engine: person %05x: protection given back", back[i].id & 0x1FFFF); }
    }
}
void EngineFreedom::restore(const char* why) {
    if (!active_) return;
    set({});
    tick(0);
    log_.info("engine: everything put back: %s", why);
}
void EngineFreedom::report() {
    if (!active_) { log_.info("engine: not active, script level only"); return; }
    const Ptr me = player(), tg = targeting();
    log_.info("engine: REPORT rules %02x, restricted place = %d, area rules last seen %08x %08x %08x", g_on.load(), inZone(), g_raw[0].load(),
              g_raw[1].load(), g_raw[2].load());
    if (!me) return;
    Ours guard;
    u32 flags = 0;
    log_.info("engine: the game's own answer: block reason %x, inner %x; targeting locks %u %u %u %u", oBlockReason ? oBlockReason(me) : 0xFFu,
              oBlockInner ? oBlockInner(me, &flags) : 0xFFu, tg ? rd<u8>(tg + 0x15F0) : 9, tg ? rd<u8>(tg + 0x15F1) : 9,
              tg ? rd<u8>(tg + 0x15F2) : 9, tg ? rd<u8>(tg + 0x15F3) : 9);
}
}
