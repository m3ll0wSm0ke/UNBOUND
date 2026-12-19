// Weapon zones, story characters and the inspector against a small simulated game. Argument: the scratch folder.
#include "../unbound/inspector.h"
#include "../unbound/story.h"
#include "../unbound/weapons.h"
#include <cstdio>
#include <map>
#include <memory>
#include <set>
using namespace unbound;
static uint64_t g_revived;
struct P { float x = 0; uint32_t character = 0; bool can = true, off = false, frozen = false, held = false, byMe = false; int hp = 200; std::set<int> flags; };
static std::map<uint64_t, P> g_p;
static uint64_t g_me = 1, g_id, g_ret[16], g_aim;
static std::vector<uint64_t> g_a;
static std::map<uint64_t, NativeWatcher> g_w;
static bool g_cut;
static int g_enables, g_notes;
static uint64_t g_next = 50;
VH_API void nativeInit(uint64_t id) { g_id = id; g_a.clear(); }
VH_API void nativePush64(uint64_t c) { g_a.push_back(c); }
VH_API BOOL nativeExists(uint64_t) { return TRUE; }
VH_API BOOL nativeWatch(uint64_t id, NativeWatcher w) { g_w[id] = w; return TRUE; }
VH_API void showNotification(const char*) { g_notes++; }
VH_API BOOL memRead(const void* a, void* out, size_t n) { memcpy(out, a, n); return TRUE; }
static uint64_t g_list[5 + 2 * 64];  // a script array: count at 2, people from 5
VH_API uint32_t outfitSave(Ped) { return 9; }
VH_API void outfitRelease(uint32_t) {}
VH_API BOOL spawnPed(uint64_t, Vector3, float, Ped* o) { o->a = g_next++; o->b = 5; g_p[o->a] = P{}; return TRUE; }
VH_API BOOL spawnPedOutfit(uint64_t m, Vector3 v, float h, uint32_t, Ped* o) { return spawnPed(m, v, h, o); }
VH_API uint64_t* nativeCall() {
    memset(g_ret, 0, sizeof g_ret);
    const uint64_t a = g_a.empty() ? 0 : g_a[0];
    const auto it = g_p.find(a);
    P* p = it == g_p.end() ? nullptr : &it->second;
    const bool on = g_a.size() > 2 && (g_a[2] & 0xFF), on3 = g_a.size() > 3 && (g_a[3] & 0xFF);
    auto ent = [](uint64_t x) { g_ret[0] = x; g_ret[1] = x ? 5 : 0; };
    switch (g_id) {
    case 0x6471F11FF69D8A77ull: ent(g_me); break;
    case 0x8173B594DC070A03ull: {  // the nearest people, without the other lead
        int n = 0;
        for (auto& [id, q] : g_p) if (id != a && n < 64 && q.character != 0xD058819F) { g_list[5 + 2 * n] = id; g_list[6 + 2 * n++] = 5; }
        g_list[2] = (uint64_t)n;
        *(uint64_t**)g_a[2] = g_list;
        break;
    }
    case 0x9351E011CE38F58Eull: ent(a - 1000); break;
    case 0xD1F0E9882BD42914ull: g_ret[0] = p != nullptr; break;
    case 0x6C660BB25792A0F9ull: { uint32_t u; memcpy(&u, &p->x, 4); g_ret[0] = u; break; }
    case 0x1DCC2C16FEAFF6BFull: g_ret[0] = p->off; break;
    case 0x91C88489A4B3C205ull: p->off = true; break;
    case 0xF3EC1BE581569450ull: p->off = false; g_enables++; break;
    case 0x5729033625EDA6F2ull: g_ret[0] = g_cut; break;
    case 0x376D4AEC811ACEE7ull: g_ret[0] = p->flags.count((int)g_a[2]); break;
    case 0x40BE3B9CE6EC01B3ull: if (on3) p->flags.insert((int)g_a[2]); else p->flags.erase((int)g_a[2]); break;
    case 0xC2AFEF69CD5E1C47ull: ent(p->character ? a + 1000 : 0); break;
    case 0xCFF4391AEED220A9ull: for (auto& [id, q] : g_p) if (q.character == (uint32_t)a) ent(id + 1000); break;
    case 0x59F8BD2814674C73ull: g_ret[0] = g_p.at(a - 1000).hp <= 0; break;
    case 0x687EADEAB6573D32ull: g_p.at(a - 1000).hp = 200; g_revived++; g_ret[0] = 1; break;
    case 0x6ECCAA0C7FF20C03ull: g_ret[0] = 1; break;
    case 0xE14D40F7F7B2B95Dull: g_ret[0] = g_p.at(a - 1000).character; break;
    case 0x74F8B4CEE63F4C87ull: for (auto& [id, q] : g_p) if (q.character == (uint32_t)a) q.can = (g_a[1] & 0xFF) != 0; break;
    case 0x46F179E0F2F92ADDull: p->can = on; break;
    case 0x0D0FFA028A20618Cull: g_ret[0] = p->can; break;
    case 0x18AFB44582A4E077ull: g_ret[0] = p->hp <= 0; break;
    case 0xD225B15A307E896Eull: g_ret[0] = p != nullptr; break;
    case 0x294E68AB82610485ull: p->frozen = on; break;
    case 0x9268240B607556B2ull: p->held = on; break;
    case 0xF47CF152597E83EEull: if (g_aim) { ((uint64_t*)g_a[1])[0] = g_aim; ((uint64_t*)g_a[1])[1] = 5; g_ret[0] = 1; } break;
    case 0x066C9A3A33F10EBFull: g_p.erase(((uint64_t*)a)[0]); break;
    default:
        if (g_id == 0x158C3F087DC97878ull) g_ret[0] = (uint32_t)p->hp;
        else if (g_id == 0xEEBC537984918413ull) g_ret[0] = p->byMe;
    }
    return g_ret;
}
static void game(uint64_t id, uint64_t ped, uint64_t x = 0, uint64_t y = 0) {
    nativeInit(id); nativePush64(ped); nativePush64(5); nativePush64(x); nativePush64(y); nativeCall();
    const uint64_t args[4] = {ped, 5, x, y};
    g_w.at(id)(id, args, 4, nullptr);
}
static int g_fail, g_run;
#define CHECK(x) do { g_run++; if (!(x)) { g_fail++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static constexpr uint64_t kOff = 0x91C88489A4B3C205ull, kFlag = 0x40BE3B9CE6EC01B3ull;
static void weapons() {
    Logger log;
    WeaponFreedom w(log);
    g_p[1] = P{}; g_p[2] = P{};
    const WeaponRules all{true, true, true, true}, none{};
    unsigned long long t = 1000;
    w.start(); w.update(all, true, t);
    CHECK(g_enables == 0);  // an unrestricted place: nothing is touched
    game(kOff, 1, 1); w.update(all, true, t += 1); CHECK(!g_p[1].off);  // at once, not at the next poll
    game(kOff, 2, 1); w.update(all, true, t += 300); CHECK(g_p[2].off);  // someone else's weapons are theirs
    game(kOff, 1, 1); w.update(none, true, t += 300); CHECK(g_p[1].off);
    w.update(all, false, t += 300); CHECK(g_p[1].off);  // a mission keeps its restriction
    g_cut = true; w.update(all, true, t += 300); CHECK(g_p[1].off);
    g_cut = false; w.update(all, true, t += 300); CHECK(!g_p[1].off);
    for (int f : {197, 737, 25, 50}) game(kFlag, 1, f, 1);
    w.update({true, false, true, false}, true, t += 300);
    CHECK(!g_p[1].flags.count(197) && g_p[1].flags.count(737) && !g_p[1].flags.count(25) && g_p[1].flags.count(50));
    w.update({true, false, false, false}, true, t += 300); CHECK(g_p[1].flags.count(25) && !g_p[1].flags.count(197));
    w.update(all, true, t += 300); game(kFlag, 1, 737, 0);  // the game lets go of one itself
    w.update(all, false, t += 300);
    CHECK(g_p[1].flags.count(197) && g_p[1].flags.count(25) && !g_p[1].flags.count(737));
    g_p[1].flags.clear(); g_enables = 0;
    for (int i = 0; i < 600; i++) { game(kOff, 1, 1); w.update(all, true, t += 16); }  // 9.6 s of a script insisting every frame
    CHECK(g_enables >= 20 && g_enables <= 45);
    t += 6000; game(kOff, 1, 1); w.update(all, true, t); CHECK(!g_p[1].off);  // and it still works afterwards
    g_p[1].flags.insert(25); w.update(all, true, t += 300); g_p.erase(1); g_me = 2; w.update(all, true, t += 300);  // the old one is gone
    CHECK(!g_p[2].off); g_me = 1;
}
static void story(const std::wstring& dir) {
    Logger log;
    const std::wstring file = dir + L"\\story.dat";
    auto s = std::make_unique<StateStore>(file); s->load();
    StoryFreedom f(log, s);
    g_p.clear(); g_p[1] = P{};
    P guarded; guarded.x = 10; guarded.character = 0xAB; guarded.can = false;
    P open = guarded; open.character = 0xAC; open.can = true;
    P lead = guarded; lead.character = 0xD058819F;
    P far_ = guarded; far_.character = 0xAD; far_.x = 900;
    P plain = guarded; plain.character = 0;
    g_p[2] = guarded; g_p[3] = open; g_p[4] = lead; g_p[5] = far_; g_p[6] = plain;
    f.update(false, {}); CHECK(!g_p[2].can);
    f.update(true, {}); CHECK(g_p[2].can && g_p[3].can && !g_p[4].can && !g_p[5].can && !g_p[6].can);
    f.update(false, {}); CHECK(!g_p[2].can && g_p[3].can);
    f.update(true, {}); g_p[2].x = 900; f.update(true, {}); CHECK(!g_p[2].can);  // walks away: protected again
    g_p[2].x = 10; f.update(true, {}); g_p[2].byMe = true; g_p[2].hp = 0; f.update(true, {}); f.update(true, {});
    const CharacterRecord* r = s->find(0xAB);
    CHECK(r && r->deaths == 1 && r->flags == (kAttacked | kKilled)); CHECK(!s->find(0xAC));
    g_p[3].hp = 0; f.update(true, {}); CHECK(!s->find(0xAC));  // killed by someone else
    StateStore again(file); CHECK(again.load() == LoadResult::Loaded && again.find(0xAB));
    f.update(false, {}); CHECK(g_p[2].can);  // the dead are left alone
    f.start();
    const uint64_t ask[2] = {0xAB, 5}, other[2] = {0xAC, 5}, ref[2] = {1002, 5};
    auto say = [&](uint64_t id, const uint64_t* a) { g_w.at(id)(id, a, 2, nullptr); };
    say(0xCFF4391AEED220A9ull, ask); f.recover(false); CHECK(!g_revived);  // free roam: stays dead
    f.recover(true); CHECK(!g_revived);  // a mission that does not ask
    say(0xCFF4391AEED220A9ull, other); f.recover(true); CHECK(!g_revived);  // dead, but not by the player
    say(0x88668B8DF3523C56ull, ref); f.recover(true); CHECK(g_revived == 1 && g_p[2].hp == 200);
    r = s->find(0xAB); CHECK(r->flags == (kAttacked | kRestored) && r->restorations == 1 && r->deaths == 1);
    say(0xCFF4391AEED220A9ull, ask); f.recover(true); CHECK(g_revived == 1);
    g_p[7] = guarded; g_p[7].character = 0xAE; Entity copy; copy.a = 7; copy.b = 5;
    f.update(true, {copy}); CHECK(!g_p[7].can);
}
static void inspector() {
    Logger log;
    Inspector n(log);
    g_p.clear(); g_p[1] = P{}; g_p[2] = P{}; g_p[2].x = 5; g_p[3] = P{}; g_p[3].x = 20; g_p[3].character = 0xAB; g_p[3].can = false;
    n.run(Act::Freeze, 1, true); CHECK(g_notes == 1 && !g_p[2].frozen);  // nobody chosen
    n.run(Act::SelectNearest, 1, true); n.run(Act::Freeze, 1, true); CHECK(g_p[2].frozen);
    g_aim = 3; n.track(100); g_aim = 0; n.run(Act::SelectAimed, 200, true);
    n.run(Act::Killable, 200, false); CHECK(!g_p[3].can);  // not in a mission
    n.run(Act::Killable, 200, true); n.run(Act::Flee, 200, true); CHECK(g_p[3].can && g_p[3].held);
    n.run(Act::Clone, 200, true); CHECK(n.clones().size() == 1 && g_p.size() == 4);
    n.run(Act::RemoveClones, 200, true); CHECK(n.clones().empty() && g_p.size() == 3);
    for (int i = 0; i < 20; i++) n.run(Act::Clone, 200, true);
    CHECK(n.clones().size() == 16);
    n.restore(); CHECK(g_p.size() == 3 && !g_p[2].frozen && !g_p[3].held && !g_p[3].can);
    n.run(Act::SelectAimed, 90000, true); n.run(Act::Freeze, 90000, true); CHECK(!g_p[3].frozen);  // aimed too long ago
}
int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 2;
    weapons(); story(argv[1]); inspector();
    printf("freedom: %d checks, %d failed\n", g_run, g_fail);
    return g_fail ? 1 : 0;
}
