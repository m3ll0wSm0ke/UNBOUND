// Ambulance on a made-up street.
#include "../unbound/ambulance.h"
#include <cmath>
#include <cstdio>
#include <map>
using namespace unbound;
typedef uint64_t u64;
static int g_fail, g_run;
#define CHECK(x) do { g_run++; if (!(x)) { g_fail++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
struct T { float x = 0, y = 0; int hp = 200; bool seated = false, blocked = false, walks = false; };
static std::map<u64, T> g_w;  // 1 player, 2 body, then what is made
static u64 g_next = 10, g_id, g_ret[16], g_car;
static std::vector<u64> g_a;
static bool g_road, g_visible, g_refuse, g_siren, g_wander;
static bool g_ground = false;
static int g_doors, g_freed, g_deleted;
static float g_speed;
static u64 g_bed, g_bedOn;  // the stretcher, and what it is attached to
static float g_bedY;
static bool g_noBed, g_heavy = true;
struct Step { u64 who; float x, y; };
static std::vector<Step> g_way;  // where the medics were sent, seen from the ambulance
static u64 g_on;  // what the body is attached to
static u64 born(Vector3 p) { T t; t.x = p.x; t.y = p.y; g_w[++g_next] = t; return g_next; }
VH_API BOOL spawnVehicle(uint64_t, Vector3 p, float, Vehicle* o) { o->a = g_car = born(p); o->b = 5; return TRUE; }
VH_API BOOL spawnPed(uint64_t, Vector3 p, float, Ped* o) { if (g_refuse) return FALSE; o->a = born(p); o->b = 5; return TRUE; }
VH_API BOOL spawnObject(uint64_t m, Vector3 p, Object* o) { CHECK(m == 0x69A90EE1885248A2ull); if (g_noBed) return FALSE; o->a = g_bed = born(p); o->b = 5; return TRUE; }
VH_API void nativeInit(u64 id) { g_id = id; g_a.clear(); }
VH_API void nativePush64(u64 c) { g_a.push_back(c); }
VH_API u64* nativeCall() {
    memset(g_ret, 0, sizeof g_ret);
    const u64 a = g_a.empty() ? 0 : g_a[0];
    const auto it = g_w.find(a);
    T* t = it == g_w.end() ? nullptr : &it->second;
    switch (g_id) {
    case 0x6471F11FF69D8A77ull: g_ret[0] = 1; g_ret[1] = 5; break;
    case 0xD1F0E9882BD42914ull: g_ret[0] = t != nullptr; break;
    case 0x6C660BB25792A0F9ull: memcpy(g_ret, &t->x, 4); memcpy((char*)g_ret + 4, &t->y, 4); break;
    case 0x34DBCCABDC3002B3ull: {  // a road along y = 10
        float v[4];
        memcpy(v, g_a.data(), 16);
        float* const p = (float*)g_a[2];
        p[0] = v[0]; p[1] = 10.f;
        *(float*)g_a[3] = 1.5f;
        g_ret[0] = g_road;
        break;
    }
    case 0x9CE61954D5D63565ull: *(float*)g_a[2] = 0.f; g_ret[0] = g_ground; break;
    case 0x05D67639D16BE4A0ull: g_ret[0] = g_visible; break;
    case 0x272487E09EC3EA2Aull: g_ret[0] = g_visible; break;
    case 0x158C3F087DC97878ull: g_ret[0] = (u64)t->hp; break;
    case 0x18AFB44582A4E077ull: g_ret[0] = t->hp <= 0; break;
    case 0xF09D8C864792D64Eull: g_ret[0] = 1; break;
    case 0xE2DA35F466854298ull: g_ret[0] = t->seated; break;
    case 0x61E3F9C208A4F29Dull: case 0xB92F63573DF1AF55ull: t->seated = true; t->walks = false; break;
    case 0x5B6F41FD2C24319Eull: t->seated = false; break;
    case 0x9268240B607556B2ull: t->blocked = (g_a[2] & 0xFF) != 0; break;
    case 0x1B9107B9A2DDFF65ull: g_siren = true; break;
    case 0x14F2E77D95F8EDBAull: CHECK(g_a[2] == 2 || g_a[2] == g_car); t->walks = true; break;
    case 0x54F86920946442C7ull: if (a == 2) g_on = g_a[2]; else { CHECK(a == g_bed); g_bedOn = g_a[2]; memcpy(&g_bedY, (char*)&g_a[5] + 4, 4); } break;
    case 0x5EF7C058F31248D7ull: g_heavy = (g_a[2] & 0xFF) != 0; break;
    case 0x40A63F48119529C5ull: g_ret[0] = g_on != 0; break;
    case 0x2FAB58182347222Aull: ((float*)g_a[2])[1] = 2.f; ((float*)g_a[2])[0] = 0.7f; ((float*)g_a[2])[2] = 1.f; break;
    case 0x78DD3D9C6CE6EBD9ull: g_w.erase(*(u64*)a); g_bed = 0; break;
    case 0xD3651963B68394E5ull: { float w[2]; memcpy(w, &g_a[2], 8); w[0] -= t->x; w[1] -= t->y; memcpy(g_ret, w, 8); break; }
    case 0x4071352C9B321629ull: if (a == 2) g_on = 0; else g_bedOn = 0; break;
    case 0x6B68FAC1EAB5C3ADull: g_ret[0] = g_on == g_a[2]; break;
    case 0x4F1ED7B7E7660CD7ull: { float w[2]; memcpy(w, &g_a[2], 8); const float x = w[0] + t->x, y = w[1] + t->y; memcpy(g_ret, &x, 4); memcpy((char*)g_ret + 4, &y, 4); break; }
    case 0xB0E190742894A84Bull: memcpy(&t->x, &g_a[2], 4); memcpy(&t->y, &g_a[3], 4); g_way.push_back({a, t->x - g_w[g_car].x, t->y - g_w[g_car].y}); break;
    case 0x5ACC207E04945AEFull: memcpy(g_ret, &g_speed, 4); break;
    case 0x5B98DBEDAAF31C6Dull: g_doors++; break;
    case 0xE02F15F695C3DB46ull: g_doors--; break;
    case 0x62CC82FFB7FEBD6Aull: g_wander = true; break;
    case 0x9A6288581D5D55D0ull: if (g_a[0] != 2) CHECK(t->seated && g_a[2] == g_car); break;
    case 0xC9AB631CDA6A22BDull: case 0xBE729DC69D64058Bull: g_freed++; break;
    case 0x066C9A3A33F10EBFull: case 0x73B58F071DF56F62ull: g_deleted++; g_w.erase(*(u64*)a); break;
    }
    return g_ret;
}
static Entity body() { Entity e; e.a = 2; e.b = 5; return e; }
static void world() {
    g_w.clear(); g_w[1] = T{}; g_w[1].x = 3; g_w[2] = T{};
    g_road = true; g_visible = g_refuse = g_siren = g_wander = false; g_doors = g_freed = g_deleted = 0; g_speed = 10;
}
int main() {
    Logger log;
    Ambulance a(log);
    unsigned long long t = 100000;
    auto run = [&](int ms) { for (int i = 0; i < ms; i += 250) a.tick(t += 250); };
    std::vector<Entity> crew;
    auto send = [&] { world(); a.call(body(), t); run(9000); crew.clear(); a.crew(crew); CHECK(crew.size() == 2 && a.working()); };
    // All goes well.
    world(); a.call(body(), t); run(7000); CHECK(a.working() && g_w.size() == 2);
    send(); CHECK(g_w.size() == 5 && g_siren && std::fabs(g_w[g_car].x) > 50 && g_w[crew[0].a].seated && g_w[crew[1].a].blocked);
    g_w[g_car].x = 5; run(250); CHECK(g_doors == 2 && !g_w[crew[0].a].seated);
    for (auto& m : crew) g_w[m.a].x = 5, g_w[m.a].y = 10;
    run(500); CHECK(g_w[crew[0].a].walks && a.working());
    g_w[crew[1].a].x = g_w[crew[1].a].y = 1; run(250); run(6500); CHECK(!a.taken() && a.working());
    run(1000); CHECK(a.taken() && !a.taken() && !a.working()); g_w.erase(2);
    run(500); CHECK(g_wander && !g_doors);
    g_visible = true; g_w[g_car].x = 150; run(1000); CHECK(!g_deleted);
    g_visible = false; run(250); CHECK(g_deleted == 3 && g_w.size() == 1);
    // Laid on the stretcher, round the ambulance, in at the back, doors shut, and only then gone.
    auto fetch = [&] { world(); g_on = g_bedOn = 0; g_way.clear(); a.call(body(), t, true); run(9000); crew.clear(); a.crew(crew); g_w[g_car].x = 5; run(500);
        for (auto& m : crew) g_w[m.a].x = 30, g_w[m.a].y = 10;
        run(250); CHECK(g_noBed || g_bedOn == crew[1].a);
        for (auto& m : crew) g_w[m.a].x = 1, g_w[m.a].y = 1;
        run(7500); };
    fetch(); CHECK(g_on == g_bed && g_bedOn == crew[1].a && !g_heavy && a.working() && !a.taken() && g_doors == 2 && g_way.empty());
    for (auto& m : crew) g_w[m.a].x = 5, g_w[m.a].y = 15;  // in front of it
    for (int i = 0; i < 40 && g_bedOn != g_car; i++) run(250);
    CHECK(g_on == g_bed && g_bedOn == g_car && g_doors == 2 && !a.taken() && g_bedY < -4);
    for (const Step& s : g_way) CHECK(std::fabs(s.x) > 1.6f || s.y < -5.f);  // never through it
    CHECK(g_way.size() >= 6);
    run(2250); CHECK(g_bedY > -2 && g_doors == 2); run(750); CHECK(!g_doors && !a.taken() && g_bed); run(1500); CHECK(a.taken() && !a.working() && !g_bed); a.remove("x");
    // No stretcher: in the medic's arms. Shot at or called off on the way: the body is put down. Shot at while it is loaded: gone all the same.
    g_noBed = true; fetch(); CHECK(g_on == crew[1].a && !g_heavy);
    g_w[crew[0].a].hp = 60; run(250); CHECK(!g_on && g_heavy && !a.working() && !a.taken()); g_noBed = false;
    fetch(); a.remove("mission"); CHECK(!g_on && !g_bed && g_heavy && g_w.size() == 2);
    fetch(); for (auto& m : crew) g_w[m.a].x = 5, g_w[m.a].y = 4;
    for (int i = 0; i < 80 && g_bedOn != g_car; i++) run(250);
    g_w[crew[0].a].hp = 0; run(250); CHECK(!a.working() && a.taken() && !g_bed);
    // No road, or the game makes no medics: given up, the body is the caller's again.
    world(); g_road = false; a.call(body(), t); run(45000); CHECK(!a.working() && !a.taken() && g_w.size() == 2);
    // Every road in plain view: the farthest one. No road, but ground: it stands there, and the medics walk.
    world(); g_visible = true; a.call(body(), t); run(9000); CHECK(a.working() && g_w.size() == 5 && std::fabs(g_w[g_car].x) > 200); a.remove("x");
    world(); g_road = false; g_ground = true; a.call(body(), t); run(14000); CHECK(g_w.size() == 2); run(6000); crew.clear(); a.crew(crew);
    CHECK(crew.size() == 2 && g_doors == 2 && std::hypot(g_w[g_car].x, g_w[g_car].y) < 50); a.remove("x"); g_ground = false;
    world(); g_refuse = true; a.call(body(), t); run(9000); CHECK(!a.working() && g_w.size() == 2 && g_deleted == 1);
    // Shot at: they are let go, and may react.
    send(); g_w[crew[0].a].hp = 140; run(250); CHECK(a.working());  // the game does this by itself
    g_w[crew[0].a].hp = 100; run(250);
    CHECK(!a.working() && g_freed == 3 && !g_deleted && !g_w[crew[0].a].blocked && !g_w[crew[1].a].blocked);
    // The game finds no road any more, but one was passed by before.
    { Ambulance b(log); world(); g_w[1].x = 130; b.tick(t += 3000); g_w[1].x = 20; b.tick(t += 3000); g_road = false; g_w[1].x = 250;
      b.call(body(), t); for (int i = 0; i < 40; i++) b.tick(t += 250);
      CHECK(b.working() && g_w.size() == 5 && g_w[g_car].x == 130); b.remove("x"); }
    // It never gets there; it gets there and the medics do not.
    send(); g_visible = true; run(95000); CHECK(!a.working() && !a.taken() && g_freed == 3);
    send(); g_w[g_car].x = 0; run(250); g_w[crew[0].a].x = g_w[crew[1].a].x = 60; run(81000); CHECK(!a.working() && !a.taken() && g_freed == 3);
    // A mission: everything gone at once. The body gone: no more work.
    send(); a.remove("mission"); CHECK(g_deleted == 3 && g_w.size() == 2 && !a.working());
    send(); g_w.erase(2); run(250); CHECK(!a.working() && g_freed == 3);
    printf("ambulance: %d checks, %d failed\n", g_run, g_fail);
    return g_fail != 0;
}
