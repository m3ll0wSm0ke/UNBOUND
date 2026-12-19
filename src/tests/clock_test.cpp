// StoryClock and PartnerCover against a made-up game: script heaps with two stories in them, and native handlers.
#include "../unbound/clock.h"
#include "../unbound/cover.h"
#include "../unbound/hospital.h"
#include <cstdio>
#include <map>
#include <set>
#include <vector>
using namespace unbound;
typedef uint64_t u64;
static int g_fail, g_run;
#define CHECK(x) do { g_run++; if (!(x)) { g_fail++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static constexpr size_t kSize = 0xB000000;
static uint8_t* g_img;
static bool g_dead, g_slow;
static int g_slowAsked, g_revived;
static int g_hp = 180, g_state = 1, g_notes, g_pads; static bool g_visible = true, g_solid = true, g_frozen, g_seen = true;
static bool g_refuse = true, g_far, g_car, g_naked; static int g_made, g_deleted, g_outfits;
static struct { int hp; bool visible, solid, frozen, headOff, limbOff; } g_double;  // the double is person 9
VH_API BOOL spawnPed(uint64_t, Vector3, float, Ped* out) {
    if (g_refuse) return FALSE;
    g_made++; g_double = {180, true, true, false, true, true}; out->a = 9; out->b = 5;
    return TRUE;
}
VH_API BOOL spawnVehicle(uint64_t, Vector3, float, Vehicle*) { return FALSE; }
VH_API BOOL spawnObject(uint64_t, Vector3, Object*) { return FALSE; }
static int g_bone, g_shots, g_shotBone, g_handed; static bool g_takes = true, g_switching; static u64 g_down;  // DOWN: the input held
VH_API uint32_t outfitSave(Ped) { g_outfits++; return 77; }
VH_API void outfitRelease(uint32_t) { g_outfits--; }
VH_API BOOL outfitApply(Ped, uint32_t) { CHECK(!g_double.visible && g_double.frozen); return !g_naked; }
VH_API void showNotification(const char* s) { g_notes++; printf("  shown: %s\n", s); }
static bool g_off[10][3], g_talks[10]; static int g_cuts;  // speech, scripted, pain; by person
static u64 g_me = 1, g_id, g_ret[8];
static std::vector<u64> g_a;
static std::map<u64, void*> g_hooks;
VH_API void* getGameImage(size_t* s) { *s = kSize; return g_img; }
VH_API BOOL memRead(const void* a, void* out, size_t n) {
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(a, &m, sizeof m) || m.State != MEM_COMMIT) return FALSE;
    memcpy(out, a, n);
    return TRUE;
}
VH_API BOOL getFlowState(VhFlow* f) { g_slowAsked++; if (!g_slow) return FALSE; f->ticking = TRUE; return TRUE; }
VH_API BOOL nativeWatch(u64, NativeWatcher) { return TRUE; }
VH_API BOOL nativeExists(u64) { return TRUE; }
struct Context { u64 *args, *ret; int32_t argc, retc; };
static void truth(Context* c) { c->ret[0] = g_dead && (c->args[0] == 2 || c->args[0] == 1002 || c->args[0] == 1); }
static void pad(Context* c) { c->ret[0] = (uint32_t)c->args[1] == (uint32_t)g_down; }
static void health(Context* c) { c->ret[0] = g_dead ? 6 : 1; }
VH_API int hookInstall(HMODULE, void* t, void* d, void** o, const void*, int) {
    const u64 rva = (u64)((uint8_t*)t - g_img);
    g_hooks[rva] = d;
    *o = rva == 0x4BCCC30 ? (void*)health : rva == 0x4BCF600 || rva == 0x4BCF540 || rva == 0x4BCF5A0 || rva == 0x4BCA980 ? (void*)pad : (void*)truth;
    return (int)g_hooks.size();
}
VH_API void nativeInit(u64 id) { g_id = id; g_a.clear(); }
VH_API void nativePush64(u64 c) { g_a.push_back(c); }
VH_API u64* nativeCall() {
    memset(g_ret, 0, sizeof g_ret);
    const u64 a = g_a.empty() ? 0 : g_a[0];
    auto ent = [](u64 x) { g_ret[0] = x; g_ret[1] = x ? 5 : 0; };
    const bool set = g_a.size() > 2 && (g_a[2] & 0xFF);
    switch (a < 10 ? g_id : 0) {
    case 0xAADF1C2C629B28BFull: g_off[a][0] = set; return g_ret;
    case 0x1CEEAF1D4D21C514ull: g_off[a][1] = set; return g_ret;
    case 0x6BF04F17565BE3E1ull: g_off[a][2] = set; return g_ret;
    case 0x95D3C0006CD3D2F6ull: g_ret[0] = g_off[a][0]; return g_ret;
    case 0xD7F9C3F341479E19ull: g_ret[0] = g_off[a][1]; return g_ret;
    case 0xC02AB9DC172DC0E7ull: g_ret[0] = g_off[a][2]; return g_ret;
    case 0xA05C61368D6F8DCAull: g_ret[0] = g_talks[a]; return g_ret;
    case 0x907E26F2862D0F19ull: g_talks[a] = false; g_cuts++; return g_ret;
    }
    if (a == 9) switch (g_id) {
    case 0x742054EA53D89812ull: CHECK(!g_double.headOff && !g_double.limbOff && g_double.visible && g_a[3] == g_me); g_double.hp = (int)g_a[2]; return g_ret;
    case 0x294E68AB82610485ull: g_double.frozen = (g_a[2] & 0xFF) != 0; return g_ret;
    case 0xF6BAC47309907DF6ull: CHECK(g_double.frozen); g_double.solid = (g_a[2] & 0xFF) != 0; return g_ret;
    case 0x37B27ED0E86B4B03ull: g_double.visible = (g_a[2] & 0xFF) != 0; return g_ret;
    case 0x40BE3B9CE6EC01B3ull: (g_a[2] == 245 ? g_double.headOff : g_double.limbOff) = (g_a[3] & 0xFF) != 0; return g_ret;
    case 0x18AFB44582A4E077ull: g_ret[0] = g_double.hp <= 0; return g_ret;
    case 0x6C660BB25792A0F9ull: { const float x = g_far ? 100.f : 0.f; memcpy(g_ret, &x, 4); return g_ret; }
    }
    switch (g_id) {
    case 0x6C660BB25792A0F9ull: { const float x = 5.f; memcpy((char*)g_ret + 8, &x, 4); break; }
    case 0x465FE2ABC5781BB4ull: *(u64*)g_a[2] = 0x1234; break;
    case 0x42615B6328A69F09ull: CHECK(a == 2); *(u64*)g_a[2] = (u64)g_bone; g_ret[0] = g_bone != 0; break;
    case 0xBF1794B1E83F8039ull: CHECK(a == 9); g_shotBone = (int)g_a[2]; break;
    case 0x389F90D37989AB34ull: CHECK(g_double.hp == 0 && g_double.visible); g_shots++; break;
    case 0xAD6886E212DF34E0ull: g_ret[0] = g_switching; break;
    case 0x20D007B80AB8D37Full: break;
    case 0x0AB768C90340657Cull: g_handed++; if (g_takes) g_me = g_a[1]; break;
    case 0xE2DA35F466854298ull: g_ret[0] = g_car; break;
    case 0x066C9A3A33F10EBFull: g_deleted++; break;
    case 0x6471F11FF69D8A77ull: ent(g_me); break;
    case 0xCFF4391AEED220A9ull: ent(a == 0x072B3FF4 ? 1001 : 1002); break;  // Jason is 1, Lucia 2
    case 0x9351E011CE38F58Eull: ent(a - 1000); break;
    case 0x687EADEAB6573D32ull: g_revived++; g_dead = false; g_ret[0] = 1; break;
    case 0x158C3F087DC97878ull: g_ret[0] = (u64)g_hp; break;
    case 0x7B4746AD264EF619ull: g_ret[0] = (u64)g_state; break;
    case 0x2BFDD4D201674F42ull: g_ret[0] = g_state >= 3; break;
    case 0xCE9DC6B2D62696E0ull: g_state = 3; g_ret[0] = 1; break;
    case 0x645D354421E46E97ull: g_state = 1; break;
    case 0x92E8F3C3EA28A89Full: g_ret[0] = 180; break;
    case 0x742054EA53D89812ull: g_hp = (int)g_a[2]; break;
    case 0xF863094301664992ull: g_pads++; break;
    case 0x294E68AB82610485ull: g_frozen = (g_a[2] & 0xFF) != 0; break;
    case 0xF6BAC47309907DF6ull: CHECK(g_frozen); g_solid = (g_a[2] & 0xFF) != 0; break;
    case 0x37B27ED0E86B4B03ull: g_visible = (g_a[2] & 0xFF) != 0; break;
    case 0x272487E09EC3EA2Aull: g_ret[0] = g_seen; break;
    case 0x18AFB44582A4E077ull: case 0x59F8BD2814674C73ull: g_ret[0] = g_dead; break;
    default: g_ret[0] = 1;  // exists, valid
    }
    return g_ret;
}
template <class T> static T& v(u64 a) { return *(T*)a; }
static u64 make(u64 at, u64 types, int nodes, uint8_t ticking) {  // a runner, its state, provider and node list
    v<u64>(at) = (types + 0x88ull * 15749) | 0x4100000000000000ull;  // the top byte is the clean-up's
    v<u64>(at + 8) = at + 0x100;
    v<uint8_t>(at + 0x20) = ticking;
    v<u64>(at + 0x100) = types + 0x88ull * 19552;
    v<u64>(at + 0x110) = at + 0x200;
    v<u64>(at + 0x118) = at + 0x300;
    v<u64>(at + 0x200) = types + 0x88ull * 14843;
    v<int>(at + 0x318) = nodes;
    return at;
}
static Story until(StoryClock& c, unsigned long long& t, Story want) {
    Story s = c.read(t += 100);
    for (int i = 0; i < 400 && s != want; i++) { Sleep(10); s = c.read(t += 100); }
    return s;
}
// Called as a script would: from inside the game image.
static u64 ask(u64 rva, u64 who) {
    u64 args[2] = {who, 5}, ret[2] = {};
    Context c{args, ret, 2, 1};
    uint8_t* stub = g_img + 0x1000;  // sub rsp,28h; call rdx; add rsp,28h; ret
    ((void (*)(Context*, void*))stub)(&c, g_hooks.at(rva));
    return ret[0];
}
int main() {
    g_img = (uint8_t*)VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    VirtualAlloc(g_img + 0x1000, 0x1000, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    memcpy(g_img + 0x1000, "\x48\x83\xEC\x28\xFF\xD2\x48\x83\xC4\x28\xC3", 11);
    for (u64 r : {0x3C0DDB0, 0x4BD0030, 0x4BD0580, 0x4BD0200, 0x4BD1E10, 0x4BCCC30, 0x3CD4730, 0x4503560, 0x4502DA0, 0x4BCF600, 0x4BCF540, 0x4BCF5A0, 0x4BCA980}) VirtualAlloc(g_img + r, 64, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    uint8_t* code = g_img + 0x7CD4B0;
    VirtualAlloc(code, 64, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    memcpy(code, "\x48\x8B\x05\0\0\0\0\x48\x89\x1E\x48\x8D\x88\xFF\xFF\x1F\x00\x48\x39\xD8\x0F\x96\xC0\x48\x39\xD9\x0F\x93\xC1\x20\xC1\x80\xF9\x01\x75\0\x48\x2B\x35\0\0\0\0", 43);
    const int young = 0xABCE178 - (0x7CD4B0 + 7), old = 0xABCE1E8 - (0x7CD4B0 + 43);
    memcpy(code + 3, &young, 4); memcpy(code + 39, &old, 4);
    VirtualAlloc(g_img + 0xABCE000, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    const u64 heap = (u64)VirtualAlloc(nullptr, 64u << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    v<u64>((u64)g_img + 0xABCE1E8) = heap;
    const u64 prog = (u64)VirtualAlloc((void*)0x550000000ull, 0x400000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE), types = prog + 0x1000;
    CHECK(prog == 0x550000000ull);
    if (!prog) return 1;
    v<u64>(prog + 0x30) = types;
    Logger log;
    unsigned long long t = 1000;
    {
        StoryClock c(log);
        c.start();
        CHECK(c.read(t += 100) == Story::Unknown);  // nothing loaded yet
        v<uint32_t>(prog + 0x10) = 0x08D17348;
        make(heap + 0x900000, types, 3, 1);
        const u64 main = make(heap + 0x2900010, types, 40, 0);
        c.lookAgain();
        Sleep(50);
        CHECK(until(c, t, Story::Held) == Story::Held);  // the story with the most nodes, not the first one
        v<uint8_t>(main + 0x20) = 1; CHECK(c.read(t += 100) == Story::Free);  // at once
        v<uint8_t>(main + 0x20) = 0; CHECK(c.read(t += 10) == Story::Free && c.read(t += 100) == Story::Held);
        v<uint8_t>(main + 0x20) = 1; c.read(t += 100);
        memset((void*)main, 0, 0x400); make(heap + 0x3100000, types, 41, 1);  // moved by the clean-up
        CHECK(c.read(t += 100) == Story::Free && until(c, t, Story::Free) == Story::Free);
        v<uint8_t>(heap + 0x3100020) = 0; CHECK(until(c, t, Story::Held) == Story::Held);
        CHECK(g_slowAsked == 0);
        const ULONGLONG before = GetTickCount64();
        for (int i = 0; i < 10000; i++) c.read(t += 100);
        const ULONGLONG ms = GetTickCount64() - before;
        printf("clock: 10000 answers in %llu ms\n", ms);
        CHECK(ms < 5000);  // under half a millisecond, ten times a second
        c.stop();
    }
    {
        memset((void*)(heap + 0x3100000), 0, 0x400);
        code[0] = 0;  // another build: the slow way, rarely
        StoryClock c(log);
        g_slow = true;
        c.start();
        for (int i = 0; i < 600; i++) c.read(t += 100);  // a minute
        CHECK(c.read(t) == Story::Free && g_slowAsked == 1);
    }
    PartnerCover p(log);
    p.start(nullptr);
    CHECK(g_hooks.size() == 13);
    const u64 dead = 0x3C0DDB0, pc = 0x4BD1E10, state = 0x4BCCC30;
    p.tick(true); g_dead = true;
    CHECK(!ask(dead, 2) && !ask(pc, 1002) && !ask(state, 2) && ask(dead, 1));  // Lucia's death is hidden, Jason's never
    u64 args[2] = {2, 5}, ret[2] = {}; Context c{args, ret, 2, 1};
    ((void (*)(Context*))g_hooks.at(dead))(&c); CHECK(ret[0] == 1);  // a plugin, outside the image: the truth
    g_me = 2; p.frame(true); CHECK(ask(dead, 2));  // the player is Lucia now: at once
    p.tick(true); CHECK(ask(dead, 2) && !ask(dead, 1)); g_me = 1; p.frame(true); p.tick(true); CHECK(!ask(dead, 2) && ask(dead, 1));
    p.frame(false); CHECK(ask(dead, 2)); p.tick(false); CHECK(ask(dead, 2));
    p.tick(true); p.leave(false); CHECK(ask(dead, 2) && !g_revived);
    p.tick(true); p.leave(true); CHECK(g_revived == 1 && !g_dead);
    p.tick(true); p.leave(true); CHECK(g_revived == 1);  // alive: left alone
    // The hospital.
    Entity lucia; lucia.a = 2; lucia.b = 5;
    PartnerHospital h(log);
    h.sendAmbulance(false);  // first without
    unsigned long long n = 1000000;
    auto silent = [&](int who) { return g_off[who][0] && g_off[who][1] && g_off[who][2] && !g_talks[who]; };
    auto speaks = [&] { return !g_off[2][0] && !g_off[2][1] && !g_off[2][2]; };
    auto back = [&] { return !h.away() && speaks() && g_visible && g_solid && !g_frozen && g_state == 1 && g_hp == 180; };
    h.tick(true, lucia, 0xD058819F, 4, 3, n);
    g_hp = 40; h.tick(true, lucia, 0xD058819F, 4, 3, n += 250); CHECK(!h.away());  // hurt by someone else: not ours
    g_hp = 180; h.tick(true, lucia, 0xD058819F, 4, 3, n += 250);
    g_hp = 120; h.tick(true, lucia, 0xD058819F, 6, 3, n += 250); CHECK(!h.away()); h.frame(); CHECK(!g_pads);
    g_hp = 45; h.tick(true, lucia, 0xD058819F, 8, 3, n += 250); CHECK(h.away() && g_state == 3 && g_notes == 1 && silent(2));
    h.frame(); CHECK(g_pads == 2);
    h.tick(true, lucia, 0xD058819F, 8, 3, n += 9000); CHECK(g_visible);  // the player is looking
    g_seen = false; h.tick(true, lucia, 0xD058819F, 8, 3, n += 250); CHECK(!g_visible && !g_solid && g_frozen && g_notes == 2);
    h.tick(true, lucia, 0xD058819F, 8, 3, n += 165000); CHECK(h.away());
    h.tick(true, lucia, 0xD058819F, 8, 3, n += 6000); CHECK(back() && g_notes == 3);
    h.tick(true, lucia, 0xD058819F, 8, 3, n += 250); h.tick(true, lucia, 0xD058819F, 8, 3, n += 250); CHECK(!h.away());  // well again
    h.tick(true, lucia, 0xD058819F, 14, 3, n += 250); CHECK(h.away());  // six hits and no health lost: the lock held it all
    h.tick(true, lucia, 0xD058819F, 14, 3, n += 26000); CHECK(!g_visible);
    h.leave("a mission"); CHECK(back());
    h.tick(true, lucia, 0xD058819F, 14, 3, n += 250); g_hp = 10; h.tick(true, lucia, 0xD058819F, 15, 3, n += 250); CHECK(h.away());
    // The player becomes the partner after all: control goes back, and the stay goes on.
    Entity jason; jason.a = 1; jason.b = 5;
    g_me = 2; g_switching = true; h.frame(); h.tick(true, jason, 0x072B3FF4, 15, 3, n += 250); h.tick(true, jason, 0x072B3FF4, 15, 3, n += 1000); CHECK(h.away() && !g_handed);
    g_switching = false; h.tick(true, jason, 0x072B3FF4, 15, 3, n += 250); CHECK(g_handed == 1 && g_me == 1 && h.away());
    h.tick(true, lucia, 0xD058819F, 15, 3, n += 250); CHECK(h.away() && g_handed == 1);
    g_me = 2; g_takes = false; for (int i = 0; i < 40; i++) h.tick(h.away(), jason, 0x072B3FF4, 15, 3, n += 500);
    CHECK(g_handed == 5 && back()); g_me = 1; g_takes = true;  // the game will not: the stay ends, nobody is stuck
    auto hurt = [&](unsigned k) { h.tick(true, lucia, 0xD058819F, k - 1, 3, n += 250); h.tick(true, lucia, 0xD058819F, k - 1, 3, n += 250); g_hp = 10; h.tick(true, lucia, 0xD058819F, k, 3, n += 250); CHECK(h.away()); };
    hurt(16); h.swapBegan(n); h.tick(true, lucia, 0xD058819F, 16, 3, n += 13000); CHECK(h.away());  // came to nothing
    h.swapBegan(n); g_switching = true; h.tick(true, lucia, 0xD058819F, 16, 3, n += 11000); CHECK(h.away());
    h.tick(true, lucia, 0xD058819F, 16, 3, n += 2000); CHECK(back()); g_switching = false;  // stuck: give way
    // With a double: it dies, and the lead is whole and out of sight.
    h.sendAmbulance(true);
    g_hp = 180; g_state = 1; h.tick(true, lucia, 0xD058819F, 16, 3, n += 250); h.tick(true, lucia, 0xD058819F, 16, 3, n += 250); g_hp = 10; h.tick(true, lucia, 0xD058819F, 17, 3, n += 250);
    h.tick(true, lucia, 0xD058819F, 17, 3, n += 26000); CHECK(h.away() && g_visible);  // knocked out: they wait for the ambulance
    h.tick(true, lucia, 0xD058819F, 17, 3, n += 9000); CHECK(h.away() && !g_visible); h.leave("x"); CHECK(back());  // none comes
    g_refuse = false; g_hp = 180; g_state = 1; g_seen = true; g_notes = 0;
    h.tick(true, lucia, 0xD058819F, 20, 3, n += 60000); CHECK(!g_made);
    h.tick(true, lucia, 0xD058819F, 21, 3, n += 250); CHECK(g_made == 1 && !g_double.visible && !g_double.solid && g_double.frozen && !h.away());
    h.tick(true, lucia, 0xD058819F, 21, 3, n += 61000); CHECK(g_deleted == 1 && !h.away());  // let be
    g_hp = 100; h.tick(true, lucia, 0xD058819F, 22, 3, n += 250); CHECK(g_made == 2);
    CHECK(speaks() && !h.body().valid()); g_talks[2] = true;  // hurt, not down: they may scream
    g_hp = 45; h.tick(true, lucia, 0xD058819F, 23, 3, n += 250);
    CHECK(silent(2) && silent(9) && g_cuts == 1 && h.body().a == 9);
    g_talks[2] = g_talks[9] = true; h.tick(true, lucia, 0xD058819F, 23, 3, n += 250); CHECK(silent(2) && silent(9) && g_cuts == 3);
    CHECK(h.away() && g_made == 2 && g_double.hp == 0 && g_double.visible && g_double.solid && !g_double.frozen);
    CHECK(!g_visible && !g_solid && g_frozen && g_hp == 180 && g_state == 1 && g_notes == 1);
    h.tick(true, lucia, 0xD058819F, 23, 3, n += 30000); CHECK(g_deleted == 1 && g_state == 1);  // the body stays in view
    g_seen = false; h.tick(true, lucia, 0xD058819F, 23, 3, n += 250); CHECK(g_deleted == 1);     // and close by
    g_far = true; h.tick(true, lucia, 0xD058819F, 23, 3, n += 250); CHECK(g_deleted == 2 && h.away() && !h.body().valid() && silent(2));
    h.tick(true, lucia, 0xD058819F, 23, 3, n += 150000); CHECK(back() && g_deleted == 2);
    h.tick(true, lucia, 0xD058819F, 23, 3, n += 250); g_hp = 5; h.tick(true, lucia, 0xD058819F, 24, 3, n += 250);  // one shot
    CHECK(h.away() && g_made == 3 && g_double.hp == 0);
    h.leave("a mission"); CHECK(back() && g_deleted == 3);
    h.tick(true, lucia, 0xD058819F, 24, 3, n += 250); h.tick(true, lucia, 0xD058819F, 25, 3, n += 250); CHECK(g_made == 4);
    h.leave("a mission"); CHECK(g_deleted == 4);  // also a double that was never needed
    g_car = true; h.tick(true, lucia, 0xD058819F, 25, 3, n += 60000); g_hp = 5; h.tick(true, lucia, 0xD058819F, 26, 3, n += 250);
    CHECK(h.away() && g_made == 4 && g_state == 3); h.leave("x"); g_car = false;  // in a vehicle: knocked out
    g_naked = true; h.tick(true, lucia, 0xD058819F, 26, 3, n += 60000); g_hp = 5; h.tick(true, lucia, 0xD058819F, 27, 3, n += 250);
    CHECK(h.away() && g_made == 5 && g_deleted == 5 && g_state == 3); h.leave("x"); CHECK(back() && !g_outfits);
    g_off[2][1] = true; h.tick(true, lucia, 0xD058819F, 27, 3, n += 60000); g_hp = 5; h.tick(true, lucia, 0xD058819F, 28, 3, n += 250);
    CHECK(h.away() && silent(2)); h.leave("x"); CHECK(!g_off[2][0] && g_off[2][1] && !g_off[2][2]);  // what the game had off stays off
    // Shots: an arm first, then the head, which kills at once. The body takes both.
    g_naked = false; g_off[2][1] = false; g_hp = 180;
    h.tick(true, lucia, 0xD058819F, 28, 3, n += 60000); h.tick(true, lucia, 0xD058819F, 28, 3, n += 250);
    g_bone = 40269; g_hp = 150; h.tick(true, lucia, 0xD058819F, 29, 3, n += 250); CHECK(!h.away());
    g_bone = 0x34C53E77; g_hp = 120; h.tick(true, lucia, 0xD058819F, 30, 3, n += 250); CHECK(h.away() && g_double.hp == 0 && !g_shots);
    for (int i = 0; i < 4; i++) h.frame(); CHECK(g_shots == 1 && g_shotBone == 40269);
    for (int i = 0; i < 9; i++) h.frame(); CHECK(g_shots == 2 && g_shotBone == 0x34C53E77);
    std::vector<Entity> ours; h.ours(ours); CHECK(ours.size() == 1 && ours[0].a == 9);
    h.leave("x"); g_bone = 0;
    // The swap buttons.
    auto button = [&](u64 rva) { u64 a[2] = {0, g_down}, r[2] = {}; Context k{a, r, 2, 1}; ((void (*)(Context*, void*))(g_img + 0x1000))(&k, g_hooks.at(rva)); return r[0]; };
    for (u64 rva : {0x4BCF600, 0x4BCF540, 0x4BCF5A0, 0x4BCA980}) {
        g_down = 0x799A5B50; CHECK(button(rva) == 1);
        PartnerCover::noSwap(true); CHECK(!button(rva)); g_down = 0xA081CCED; CHECK(!button(rva));
        g_down = 0x8FFC75D6; CHECK(button(rva) == 1); PartnerCover::noSwap(false);
    }
    p.tick(true); g_dead = true; CHECK(ask(0x4503560, 2) == 1); CHECK(!ask(0x4502DA0, 0xD058819F) && !PartnerCover::swapAsked());
    PartnerCover::noSwap(true); CHECK(ask(0x4502DA0, 0xD058819F) == 1 && !ask(0x4502DA0, 0x072B3FF4) && !PartnerCover::swapAsked());
    CHECK(ask(0x4503560, 1) && !PartnerCover::swapAsked());
    CHECK(ask(0x4503560, 2) == 1 && PartnerCover::swapAsked() && !PartnerCover::swapAsked());  // never "no"
    ask(0x4503560, 2); PartnerCover::noSwap(false); CHECK(!PartnerCover::swapAsked() && !ask(0x4502DA0, 0xD058819F));
    printf("clock: %d checks, %d failed\n", g_run, g_fail);
    return g_fail != 0;
}
