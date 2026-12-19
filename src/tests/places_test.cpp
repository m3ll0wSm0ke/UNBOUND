// PlaceFreedom against a small made-up club.
#include "../unbound/places.h"
#include "../unbound/adults.h"
#include "../unbound/engine.h"
#include <cstdio>
#include <map>
#include <set>
using namespace unbound;
typedef uint64_t u64;
static int g_fail, g_run;
#define CHECK(x) do { g_run++; if (!(x)) { g_fail++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
struct P { float x = 5; u64 model = kAdults[0]; uint32_t character = 0; bool ignores = true, flees = false, fights = false, byMe = false, human = true, marked = true; int hp = 150, sent = 0; };
static std::map<u64, P> g_p;
static u64 g_me = 1, g_id, g_ret[16], g_list[5 + 2 * 64];
static std::vector<u64> g_a;
static std::set<u64> g_adult;
static bool g_place, g_shooting;
static float g_cap;  // the game's own, 0: none
static NativeWatcher g_clear, g_set; static bool g_noHook = true;
struct Context { u64 *args, *ret; int32_t argc, retc; };
static void (*g_hook)(Context*);
static void setCap(Context* c) { memcpy(&g_cap, &c->args[2], 4); }
bool EngineFreedom::inPlace() { return g_place; }
bool EngineFreedom::meet(const Entity& p, const Entity& me, bool adult) { CHECK(me.a == g_me); if (adult) g_adult.insert(p.a); return g_p.at(p.a).marked; }
VH_API void* getGameImage(size_t* s) { static uint8_t* img = (uint8_t*)VirtualAlloc(nullptr, *s = 0x5000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); *s = 0x5000000; return img; }
VH_API int hookInstall(HMODULE, void*, void* d, void** o, const void*, int) { if (g_noHook) return 0; g_hook = (void (*)(Context*))d; *o = (void*)setCap; return 1; }
VH_API BOOL nativeWatch(u64 id, NativeWatcher w) { if (id == 0x213B0A1D34B279B2ull) g_clear = w; if (id == 0xBD882D146BFE0D2Dull) g_set = w; return TRUE; }
VH_API BOOL nativeExists(u64) { return TRUE; }
VH_API void showNotification(const char*) {}
VH_API BOOL memRead(const void* a, void* out, size_t n) { memcpy(out, a, n); return TRUE; }
VH_API void nativeInit(u64 id) { g_id = id; g_a.clear(); }
VH_API void nativePush64(u64 c) { g_a.push_back(c); }
VH_API u64* nativeCall() {
    memset(g_ret, 0, sizeof g_ret);
    const u64 a = g_a.empty() ? 0 : g_a[0];
    const auto it = g_p.find(a);
    P* p = it == g_p.end() ? nullptr : &it->second;
    switch (g_id) {
    case 0x6471F11FF69D8A77ull: g_ret[0] = g_me; g_ret[1] = 5; break;
    case 0x8173B594DC070A03ull: {
        int n = 0;
        for (auto& [id, q] : g_p) if (id != a) { g_list[5 + 2 * n] = id; g_list[6 + 2 * n++] = 5; }
        g_list[2] = (u64)n; *(u64**)g_a[2] = g_list;
        break;
    }
    case 0xD1F0E9882BD42914ull: g_ret[0] = p != nullptr; break;
    case 0x6C660BB25792A0F9ull: memcpy(g_ret, &p->x, 4); break;
    case 0x6DEF2C9A2589560Cull: g_ret[0] = p->model; break;
    case 0x566D8862467FF9E2ull: g_ret[0] = p->human; break;
    case 0x0FCD5772D974C514ull: g_ret[0] = p->ignores; break;
    case 0x9268240B607556B2ull: p->ignores = (g_a[2] & 0xFF) != 0; break;
    case 0xC7E07B7D44331FF4ull: g_ret[0] = p->flees; break;
    case 0x9959D871B7A60E03ull: g_ret[0] = p->fights; break;
    case 0x9202831602BAE8A5ull: CHECK(g_a[2] == g_me); p->sent++; break;
    case 0x32F80E5ECB9E97D7ull: g_ret[0] = g_shooting; break;
    case 0xEEBC537984918413ull: g_ret[0] = p->byMe; break;
    case 0x18AFB44582A4E077ull: g_ret[0] = p->hp <= 0; break;
    case 0x158C3F087DC97878ull: g_ret[0] = (u64)p->hp; break;
    case 0xC2AFEF69CD5E1C47ull: if (p->character) { g_ret[0] = a + 1000; g_ret[1] = 5; } break;
    case 0x6ECCAA0C7FF20C03ull: g_ret[0] = 1; break;
    case 0xE14D40F7F7B2B95Dull: g_ret[0] = g_p.at(a - 1000).character; break;
    case 0xBD882D146BFE0D2Dull: { Context c{g_a.data(), g_ret, (int)g_a.size(), 0}; g_hook(&c); break; }
    case 0x213B0A1D34B279B2ull: g_cap = 0; g_clear(g_id, g_a.data(), (int)g_a.size(), g_ret); break;
    }
    return g_ret;
}
static void script(u64 who, float v) { u64 a[3] = {who, 5, 0}; memcpy(&a[2], &v, 4); Context c{a, g_ret, 3, 0}; g_hook(&c); }
static void scriptClears() { const u64 a[2] = {g_me, 5}; g_cap = 0; g_clear(0x213B0A1D34B279B2ull, a, 2, nullptr); }
int main() {
    Logger log;
    PlaceFreedom f(log);
    f.start(nullptr);
    CHECK(!g_hook && g_clear && g_set);
    {   // Without the hook: seen, and lifted in the next frame.
        g_p[1] = P{}; g_place = true;
        f.update({true, false, false}, {}, 50000); g_cap = 1.f;
        u64 a[3] = {1, 5, 0}; memcpy(&a[2], &g_cap, 4); g_set(0xBD882D146BFE0D2Dull, a, 3, nullptr);
        f.update({true, false, false}, {}, 50016); CHECK(g_cap == 0);
        const float none = 3.f; memcpy(&a[2], &none, 4); g_set(0xBD882D146BFE0D2Dull, a, 3, nullptr);
        f.update({}, {}, 50032); g_place = false;
    }
    g_noHook = false; f.start(nullptr);
    CHECK(g_hook && g_clear);
    const PlaceRules on{true, true, true}, off{};
    unsigned long long t = 100000;
    g_p[1] = P{}; g_p[1].ignores = false;
    // Running. The street: the game's cap is the game's business. A calm place: no cap, and it is given back outside.
    f.update(on, {}, t);
    script(1, 1.f); CHECK(g_cap == 1.f);
    f.update(on, {}, t += 16); CHECK(g_cap == 1.f);
    g_place = true; f.update(on, {}, t += 16); CHECK(g_cap == 0);
    script(1, 1.f); CHECK(g_cap == 0);          // asked for again inside: refused
    script(2, 1.f); CHECK(g_cap == 1.f); g_cap = 0;  // other people walk as the game likes
    script(1, 3.f); CHECK(g_cap == 3.f); g_cap = 0; script(1, 2.f); CHECK(g_cap == 0);
    f.update({false, true, true}, {}, t += 16); CHECK(g_cap == 2.f);  // switched off
    f.update(on, {}, t += 16); CHECK(g_cap == 0);
    g_place = false; f.update(on, {}, t += 3000); CHECK(g_cap == 0);  // a short gap in the rules is not leaving
    f.update(on, {}, t += 6000); CHECK(g_cap == 2.f);
    g_place = true; f.update(on, {}, t += 16); CHECK(g_cap == 0);
    scriptClears(); f.update(off, {}, t += 16); CHECK(g_cap == 0);  // the game let go itself
    // People.
    g_p[2] = P{};                                    // a dancer
    g_p[3] = P{}; g_p[3].model = 1;                  // not known to be an adult
    g_p[4] = P{}; g_p[4].character = 0xAB;           // staff the game keeps as a character
    g_p[5] = P{}; g_p[5].character = 0xD058819F;     // the partner
    g_p[6] = P{}; g_p[6].x = 80;
    g_p[7] = P{}; g_p[7].human = false;
    g_p[8] = P{}; g_p[8].ignores = false;
    g_p[9] = P{};                                    // a copy of the inspector's
    Entity copy; copy.a = 9; copy.b = 5;
    f.update({true, true, false}, {copy}, t += 300); CHECK(g_adult == (std::set<u64>{2, 8}));
    f.update(off, {copy}, t += 300);
    g_adult.clear(); f.update(on, {copy}, t += 300); CHECK(g_adult == (std::set<u64>{2, 4, 8}));
    f.update(on, {copy}, t += 5000); CHECK(g_p[2].ignores && !g_p[2].sent);  // nothing has happened
    g_shooting = true; f.update(on, {copy}, t += 16); g_shooting = false;  // between two looks
    f.update(on, {copy}, t += 300);
    CHECK(!g_p[2].ignores && !g_p[3].ignores && !g_p[4].ignores && g_p[5].ignores && g_p[6].ignores && g_p[9].ignores && !g_p[2].sent);
    g_p[4].flees = true; g_p[8].fights = true;  // the game's own reaction
    f.update(on, {copy}, t += 1100); f.update(on, {copy}, t += 300); f.update(on, {copy}, t += 300);
    CHECK(g_p[2].sent == 1 && g_p[3].sent == 1 && !g_p[4].sent && !g_p[8].sent && !g_p[5].sent && !g_p[6].sent);
    g_p[2].hp = 0;
    g_place = false; f.update(on, {copy}, t += 6000); CHECK(!g_p[2].ignores && g_p[3].ignores && g_p[4].ignores && !g_p[8].ignores);
    g_place = true; f.update(on, {}, t += 300); f.update(on, {}, t += 300); CHECK(g_p[3].ignores);
    g_p[3].byMe = true; f.update(on, {}, t += 300); CHECK(!g_p[3].ignores && !g_p[4].ignores);  // a punch is enough
    f.update(on, {}, t += 3300); g_p.erase(4);
    f.restore("a mission"); CHECK(g_p[3].ignores);
    f.update(on, {}, t += 9000); f.update(on, {}, t += 300); CHECK(g_p[3].ignores);  // an old wound is not news
    printf("places: %d checks, %d failed\n", g_run, g_fail);
    return g_fail != 0;
}
