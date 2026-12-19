#include "../unbound/companion.h"
#include <cstdio>
#include <map>
#include <set>
#include <vector>
using namespace unbound;
struct Ped_ { uint32_t group, home, proofs; std::set<int> flags, target, melee; bool member; int talk, lockon, ally; int targetable = 3; bool noTarget = false, noTalk = false; };
static std::map<uint64_t, Ped_> g_peds;
static uint64_t g_me = 1, g_id, g_ret[16];
static std::vector<uint64_t> g_args;
static NativeWatcher g_watch;
static bool g_near = true;
static const Entity kGroup = [] { Entity e; e.a = 77; e.b = 7; return e; }();
VH_API void nativeInit(uint64_t id) { g_id = id; g_args.clear(); }
VH_API void nativePush64(uint64_t c) { g_args.push_back(c); }
VH_API BOOL nativeExists(uint64_t) { return TRUE; }
VH_API BOOL nativeWatch(uint64_t, NativeWatcher w) { g_watch = w; return TRUE; }
VH_API void showNotification(const char*) {}
static void flag(std::set<int>& s, int f, bool on) { if (on) s.insert(f); else s.erase(f); }
static void rf(float x) { uint32_t u; memcpy(&u, &x, 4); g_ret[0] = u; }
VH_API uint64_t* nativeCall() {
    memset(g_ret, 0, sizeof g_ret);
    const uint64_t a = g_args.empty() ? 0 : g_args[0];
    const auto it = g_peds.find(a);
    Ped_* p = it == g_peds.end() ? nullptr : &it->second;
    const uint32_t v = g_args.size() > 2 ? (uint32_t)g_args[2] : 0;
    const bool on = g_args.size() > 3 && (g_args[3] & 0xFF);
    auto ent = [](uint64_t x) { g_ret[0] = x; g_ret[1] = x ? 5 : 0; };
    switch (g_id) {
    case 0x6471F11FF69D8A77ull: ent(g_me); break;                       // PLAYER_PED_ID
    case 0xD1F0E9882BD42914ull: g_ret[0] = p != nullptr; break;          // DOES_ENTITY_EXIST
    case 0x6C660BB25792A0F9ull: rf(a == g_me || g_near ? 0.f : 500.f); break;  // GET_ENTITY_COORDS
    case 0xCFF4391AEED220A9ull: ent((uint32_t)a == 0x072B3FF4 ? 101 : 102); break;  // persistent character
    case 0x6ECCAA0C7FF20C03ull: g_ret[0] = 1; break;                     // valid
    case 0x9351E011CE38F58Eull: ent(a - 100); break;                     // its ped
    case 0x9D26A0FB82422FB7ull: g_ret[0] = p->group; break;
    case 0xE84E1C71BD022F0Full: g_ret[0] = p->home; break;
    case 0x7D62226D37F58B53ull: p->group = v; break;
    case 0xAE786617524C0DF9ull: p->home = v; break;
    case 0x05EF7715930F2528ull: g_ret[0] = p->proofs; break;
    case 0x9076F4470511F663ull: p->proofs = v; break;
    case 0x376D4AEC811ACEE7ull: g_ret[0] = p->flags.count((int)v); break;
    case 0x40BE3B9CE6EC01B3ull: flag(p->flags, (int)v, on); break;
    case 0x4B18598A0E9D1ECCull: if (p->member) { g_ret[0] = kGroup.a; g_ret[1] = kGroup.b; } break;
    case 0xCB98EE6E644FE1C7ull: g_ret[0] = p->member; break;
    case 0x04EB943D128BFF80ull: if (!p->flags.count(222)) p->member = false; break;
    case 0x9A24CE4A60CB7F01ull: p->member = g_args[2] == kGroup.a; break;
    case 0xF3E7324A20472DA9ull: p->talk = (int)v; break;
    case 0xEA1AD9F269938B4Eull: p->lockon = (int)v; break;
    case 0x6FFAB5DFE61D6A06ull: p->ally = (int)v; break;
    case 0x66E4AFB22913D6D9ull: flag(p->target, (int)v, true); break;
    case 0xE938BD84E5FBA373ull: flag(p->target, (int)v, false); break;
    case 0x934298353F8068EEull: flag(p->melee, (int)v, true); break;
    case 0x5117488EEC420EA9ull: flag(p->melee, (int)v, false); break;
    case 0xE62D59D72E80E65Eull: p->targetable = (int)v > 2 ? 3 : (int)v; break;
    case 0x17E941E849DD4541ull: g_ret[0] = g_peds.at(g_args[1]).noTarget; break;   // (player, ped)
    case 0xD77E69A98E3441C5ull: g_ret[0] = g_peds.at(g_args[1]).noTalk; break;
    case 0x4FBF328F0E1881D9ull: g_peds.at(g_args[1]).noTarget = (g_args[3] & 0xFF) != 0; break;
    case 0xB75562FC1AFDD722ull: g_peds.at(g_args[1]).noTalk = (g_args[3] & 0xFF) != 0; break;
    default: break;
    }
    return g_ret;
}
static void game(uint64_t id, uint64_t ped, uint64_t v) {  // a call by a game script: done, and seen by the watcher
    nativeInit(id); nativePush64(ped); nativePush64(5); nativePush64(v); nativePush64(1); nativeCall();
    const uint64_t args[4] = {ped, 5, v, 1};
    g_watch(id, args, 4, nullptr);
}
static bool same(const Ped_& x, const Ped_& y) {
    return x.group == y.group && x.home == y.home && x.proofs == y.proofs && x.flags == y.flags && x.target == y.target &&
           x.melee == y.melee && x.member == y.member && x.talk == y.talk && x.lockon == y.lockon && x.ally == y.ally &&
           x.targetable == y.targetable && x.noTarget == y.noTarget && x.noTalk == y.noTalk;
}
static int g_fail, g_run;
#define CHECK(x) do { g_run++; if (!(x)) { g_fail++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
int main() {
    const Ped_ player{0x6F0783F5, 0x6F0783F5, 0, {4, 120, 750, 837, 927}, {}, {}, false, 0, 0, 0};
    const Ped_ ally{0xA448EF1C, 0xA448EF1C, 2, {1, 4, 15, 120, 121, 133, 179, 211, 222, 508, 509, 782}, {}, {}, true, 0, 0, 0};
    g_peds[1] = player;
    g_peds[2] = ally;
    g_peds[2].noTarget = true;
    Logger log;
    CompanionUnlock u(log);
    u.start();
    game(0xF3E7324A20472DA9ull, 2, 0x7700000002ull);  // junk in the upper half, as in the recordings
    game(0x6FFAB5DFE61D6A06ull, 2, 1);
    game(0xE62D59D72E80E65Eull, 2, 0);
    game(0x66E4AFB22913D6D9ull, 2, 3);
    game(0x934298353F8068EEull, 2, 9);
    game(0x934298353F8068EEull, 2, 10);
    game(0x5117488EEC420EA9ull, 2, 10);
    const Ped_ me0 = g_peds[1], her0 = g_peds[2];
    for (int mode : {kStandard, kMaximum}) {
        for (int i = 0; i < 5; i++) u.update(mode);
        const Ped_& h = g_peds[2];
        CHECK(h.group == 0x02836DAD && h.home == 0x02836DAD && !h.member && h.proofs == 0);
        CHECK(h.talk == 0 && h.lockon == 1 && h.ally == 0 && h.target.empty() && h.melee.empty());
        CHECK(h.flags.count(219) && h.flags.count(464) && h.flags.count(241) && !h.flags.count(222));
        CHECK(h.targetable == 3 && !h.noTarget && h.noTalk == (mode == kMaximum));
        CHECK(h.flags.count(211));  // can still drown or not as the game had it
        CHECK(g_peds[1].flags.count(33));
        CHECK(h.flags.count(133) == (mode == kStandard ? 1u : 0u));
        CHECK(g_peds[1].flags.count(837) == (mode == kStandard ? 1u : 0u));
        u.update(kOff);
        CHECK(same(g_peds[1], me0)); CHECK(same(g_peds[2], her0));
    }
    u.update(kStandard); u.update(kMaximum); u.update(kStandard); u.update(kOff);  // straight from one to the other
    CHECK(same(g_peds[1], me0)); CHECK(same(g_peds[2], her0));
    u.update(kStandard); g_near = false; u.update(kStandard);  // walks away
    CHECK(same(g_peds[2], her0)); CHECK(same(g_peds[1], me0)); g_near = true;
    u.update(kStandard); game(0x7D62226D37F58B53ull, 2, 0x1234); u.update(kOff);  // the game chose another group: it stands
    CHECK(g_peds[2].group == 0x1234); g_peds[2] = her0;
    u.update(kStandard); g_peds[2].flags.insert(222); u.update(kStandard);  // the game sets one again: cleared again
    CHECK(!g_peds[2].flags.count(222)); u.update(kOff); CHECK(same(g_peds[2], her0));
    u.update(kMaximum); g_me = 2; u.update(kMaximum);  // switched character: the old pair is put back, the new one unlocked
    CHECK(g_peds[2].flags.count(33) && g_peds[1].group == 0x02836DAD); u.update(kOff);
    CHECK(same(g_peds[1], me0)); CHECK(same(g_peds[2], her0)); g_me = 1;
    u.update(kMaximum); g_peds.erase(2); u.update(kMaximum);  // removed by the game
    CHECK(same(g_peds[1], me0)); u.update(kOff);
    printf("companion: %d checks, %d failed\n", g_run, g_fail);
    return g_fail ? 1 : 0;
}
