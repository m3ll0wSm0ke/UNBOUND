// UNBOUND Probe 0.2.1 - Phase Zero, READ ONLY. It never calls a native that changes the game: it reads peds and the
// PERSCHAR system, and watches the calls the game's own scripts make. Log: <mods>\UNBOUND\logs\probe.log
#include "natives.h"
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <share.h>
#include <string>
#include <unordered_map>
#include <utility>

static HMODULE g_module;
static FILE* g_log;
static long g_bytes;
static constexpr long kMaxLog = 16L * 1024 * 1024;
static constexpr uint32_t kBuild = 1794606036;  // Xbox Series 1.0.2.1

static void out(const char* fmt, ...) {  // script thread only
    if (!g_log || g_bytes > kMaxLog) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    g_bytes += fprintf(g_log, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a;
    va_start(a, fmt);
    g_bytes += vfprintf(g_log, fmt, a);
    va_end(a);
    g_bytes += fprintf(g_log, "\n");
    fflush(g_log);
}

// ---- The game's own calls. Watchers run on game threads: copy under a short lock, nothing else.
struct Call { uint64_t id; uint64_t a[6]; int n; uint64_t r[2]; bool hasRet; };
static SRWLOCK g_lock = SRWLOCK_INIT;
static Call g_ring[4096];
static unsigned g_head, g_tail, g_lost;
static std::atomic<bool> g_attack{false};  // the per-frame calls are only kept while an attack is recorded
static bool perFrame(uint64_t id) {
    return id == 0xF863094301664992ull || id == 0x2A060376D68F6D60ull || id == 0xA29B3EAACAEDDFDAull;
}
static void watch(uint64_t id, const uint64_t* args, int argc, const uint64_t* ret) {
    if (perFrame(id) && !g_attack) return;
    Call c{};
    c.id = id;
    c.n = argc;
    for (int i = 0; i < argc && i < 6; i++) c.a[i] = args[i];
    if (ret) { c.r[0] = ret[0]; c.hasRet = true; }
    AcquireSRWLockExclusive(&g_lock);
    if (g_head - g_tail < 4096) g_ring[g_head++ % 4096] = c; else g_lost++;
    ReleaseSRWLockExclusive(&g_lock);
}
struct Watched { uint64_t id; const char* name; bool entityFirst; };
static const Watched kWatched[] = {
    {0x3BD903475A3C78C9ull, "SET_ENTITY_INVINCIBLE", true},
    {0x9076F4470511F663ull, "SET_ENTITY_PROOFS", true},
    {0x46F179E0F2F92ADDull, "SET_ENTITY_CAN_BE_DAMAGED", true},
    {0x40BE3B9CE6EC01B3ull, "SET_PED_CONFIG_FLAG", true},
    {0x74639FCA8E43717Cull, "RESURRECT_PED", true},
    {0x687EADEAB6573D32ull, "_REVIVE_PERSCHAR", true},
    {0x9A7C26AEB0891C98ull, "_CREATE_PERSISTENT_CHARACTER", false},
    {0x88668B8DF3523C56ull, "_FORCE_SPAWN_PERSCHAR", true},
    {0x093C2D7884DFB077ull, "_FORCE_DESPAWN_PERSCHAR", true},
    {0xB2A0083F03883A4Bull, "_DELETE_PERSCHAR", true},
    {0x59F8BD2814674C73ull, "_IS_PERSISTENT_CHARACTER_DEAD", true},
    {0xCFF4391AEED220A9ull, "VI_GET_PERSISTENT_CHARACTER", false},
    {0x3A50DE2EA1CAA9DDull, "VI_GET_SCRIPT_PERSCHAR_BY_NAME", false},
    {0xF863094301664992ull, "DISABLE_CONTROL_ACTION", false},
    {0x2A060376D68F6D60ull, "DISABLE_PLAYER_FIRING", true},
    {0xA29B3EAACAEDDFDAull, "ENABLE_CONTROL_ACTION", false},
    {0x7D62226D37F58B53ull, "SET_PED_RELATIONSHIP_GROUP_HASH", true},
    {0xC8A5C85240DA1476ull, "SET_RELATIONSHIP_BETWEEN_GROUPS", false},
};
static void drainCalls() {
    static std::unordered_map<uint64_t, unsigned> seen;  // each distinct call once, then at 10, 100, 1000...
    for (int i = 0; i < 256; i++) {
        Call c{};
        AcquireSRWLockExclusive(&g_lock);
        const bool any = g_tail != g_head;
        if (any) c = g_ring[g_tail++ % 4096];
        const unsigned lost = g_lost;
        g_lost = 0;
        ReleaseSRWLockExclusive(&g_lock);
        if (lost) out("watch: %u calls lost (ring full)", lost);
        if (!any) return;
        const Watched* w = nullptr;
        for (const auto& k : kWatched) if (k.id == c.id) w = &k;
        if (!w || seen.size() > 20000) continue;
        uint64_t key = 1469598103934665603ull;
        for (uint64_t v : {c.id, c.a[0], c.a[1], c.a[2], c.a[3], c.a[4], c.a[5], c.r[0]}) key = (key ^ v) * 1099511628211ull ^ (v >> 32);
        const unsigned n = ++seen[key];
        if (n != 1 && n != 10 && n != 100 && n != 1000 && n != 10000) continue;
        uint32_t model = 0;
        const Entity e{c.a[0], c.a[1]};
        if (w->entityFirst && e.valid() && ENTITY::DOES_ENTITY_EXIST(e)) model = ENTITY::GET_ENTITY_MODEL(e);
        char line[320];
        snprintf(line, sizeof line, "game call %s cells=%d ent=%016llx:%016llx model=%08x args=%llx,%llx,%llx,%llx ret=%llx",
                 w->name, c.n, c.a[0], c.a[1], model, c.a[2], c.a[3], c.a[4], c.a[5], c.hasRet ? c.r[0] : 0ull);
        out("%s  (x%u)", line, n);
    }
}

static void onEvent(const char* name, const char* json, void*) {
    out("EVENT %s %s", name, json ? json : "");
    VhFlow f{};
    if (getFlowState(&f)) out("  flow running=%d ticking=%d busy=%d active=%d", f.running, f.ticking, f.busy, f.activeNodes);
}

// ---- Peds
typedef std::pair<uint64_t, uint64_t> Key;
static std::map<Key, std::string> g_last;
static std::atomic<bool> g_dump{false};
static void scanPeds(bool all) {
    static Entity peds[1024];
    int n = worldGetAll(VH_WORLD_PEDS, peds, 1024);
    if (n < 0) { out("worldGetAll not available"); return; }
    if (n > 1024) n = 1024;
    if (g_last.size() > 4096) g_last.clear();
    const Vector3 me = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), FALSE);
    if (all) out("==== DUMP: %d peds", n);
    for (int i = 0; i < n; i++) {
        const Entity p = peds[i];
        if (!ENTITY::DOES_ENTITY_EXIST(p)) continue;
        const int hp = ENTITY::GET_ENTITY_HEALTH(p), mx = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
        const bool dead = ENTITY::IS_ENTITY_DEAD(p) != 0, dmg = ENTITY::GET_ENTITY_CAN_BE_DAMAGED(p) != 0;
        const bool mission = ENTITY::IS_ENTITY_A_MISSION_ENTITY(p) != 0;
        const uint32_t proofs = ENTITY::GET_ENTITY_PROOFS(p);
        char s[256];
        snprintf(s, sizeof s, "model=%08x human=%d dead=%d canDamage=%d proofs=%08x mission=%d pop=%08x script=%08x",
                 ENTITY::GET_ENTITY_MODEL(p), PED::IS_PED_HUMAN(p) != 0, dead, dmg, proofs, mission,
                 ENTITY::GET_ENTITY_POPULATION_TYPE(p), ENTITY::GET_ENTITY_SCRIPT(p));
        std::string& last = g_last[Key(p.a, p.b)];
        const bool changed = last != s;
        if (all || (changed && (!last.empty() || mission || !dmg || proofs || dead))) {
            const Vector3 c = ENTITY::GET_ENTITY_COORDS(p, FALSE);
            const float dx = c.x - me.x, dy = c.y - me.y, dz = c.z - me.z;
            out("ped %016llx:%016llx hp=%d/%d dist2=%.0f %s%s", p.a, p.b, hp, mx, dx * dx + dy * dy + dz * dz, s,
                !last.empty() && changed ? "  (CHANGED)" : "");
        }
        last = s;
        if (i % 6 == 5) WAIT(0);  // spread the work over frames
    }
}

// What sets one ped apart from another for the player's attacks: relationships and every config flag that is on. The
// flags' meanings are unknown here: a protected character is compared with ordinary people.
static void nearbyDetail() {
    static Entity peds[1024];
    int n = worldGetAll(VH_WORLD_PEDS, peds, 1024);
    if (n > 1024) n = 1024;
    const Entity me = PLAYER::PLAYER_PED_ID();
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me, FALSE);
    std::multimap<float, Entity> closest;
    for (int i = 0; i < n; i++) {
        if (ENTITY::DOES_ENTITY_EXIST(peds[i]) && PED::IS_PED_HUMAN(peds[i])) {
            const Vector3 c = ENTITY::GET_ENTITY_COORDS(peds[i], FALSE);
            const float x = c.x - at.x, y = c.y - at.y, z = c.z - at.z;
            closest.emplace(x * x + y * y + z * z, peds[i]);
        }
        if (i % 12 == 11) WAIT(0);
    }
    int left = 10;
    for (const auto& [d2, p] : closest) {
        if (left-- == 0) break;
        if (!ENTITY::DOES_ENTITY_EXIST(p)) continue;
        out("detail ped %016llx:%016llx%s model=%08x dist2=%.0f group=%08x default=%08x toPlayer=%08x fromPlayer=%08x", p.a, p.b,
            p == me ? " PLAYER" : "", ENTITY::GET_ENTITY_MODEL(p), d2, PED::GET_PED_RELATIONSHIP_GROUP_HASH(p),
            PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(p), PED::GET_RELATIONSHIP_BETWEEN_PEDS(p, me),
            PED::GET_RELATIONSHIP_BETWEEN_PEDS(me, p));
        std::string on;
        for (int f = 0; f < 1100; f++) {
            if (f % 128 == 127) { WAIT(0); if (!ENTITY::DOES_ENTITY_EXIST(p)) break; }
            if (PED::GET_PED_CONFIG_FLAG(p, f) & 0xFF) on += std::to_string(f) + " ";
        }
        out("  flags on: %s", on.c_str());
    }
}
static std::atomic<bool> g_askAttack{false};
static void askAttack(int, int, int, void*) {
    g_askAttack = true;
    showNotification("UNBOUND Probe: close the menu and try to attack (20 seconds)");
}

static void askDump(int, int, int, void*) {
    g_dump = true;
    showNotification("UNBOUND Probe: snapshot written to the log");
}

static void scriptMain() {
    char path[MAX_PATH];
    GetModuleFileNameA(g_module, path, MAX_PATH);
    if (char* s = strrchr(path, '\\')) *s = 0;
    std::string dir = std::string(path) + "\\UNBOUND";
    CreateDirectoryA(dir.c_str(), nullptr);
    dir += "\\logs";
    CreateDirectoryA(dir.c_str(), nullptr);
    g_log = _fsopen((dir + "\\probe.log").c_str(), "a", _SH_DENYWR);  // others may read it while the game runs
    char build[64] = "", hook[96] = "", layer[96] = "";
    getGameBuildName(build, sizeof build);
    getHookBuild(hook, sizeof hook);
    getLayerName(layer, sizeof layer);
    out("======== UNBOUND Probe 0.2.1 (read only) game=%u (%s) hook=%s layer=%s", getGameVersion(), build, hook, layer);
    if (getGameVersion() != kBuild) {
        out("unsupported game build: the probe does nothing");
        showNotification("UNBOUND Probe: unsupported game build, switched off");
        for (;;) WAIT(1000);
    }
    for (const char* f : {"worldGetAll", "getFlowState", "nativeWatch", "holdGameSaves", "spawnPed", "eventSubscribe"})
        out("feature %s = %d", f, getHookFeature(f));
    for (const auto& w : kWatched) out("watch %s exists=%d hooked=%d", w.name, nativeExists(w.id), nativeWatch(w.id, watch));
    for (const char* e : {"mission_started", "mission_ended", "player_died", "player_spawned", "wanted_changed", "save_started", "save_done"})
        eventSubscribe(g_module, e, onEvent, nullptr);
    const int page = menuPageAdd(g_module, "UNBOUND Probe");
    VhMenuItem it{sizeof(VhMenuItem)};
    it.kind = VH_ITEM_ACTION;
    it.label = "Write a snapshot of everyone nearby";
    it.callback = askDump;
    menuItemAdd(page, &it);
    it.label = "Record an attack attempt (20 seconds)";
    it.callback = askAttack;
    menuItemAdd(page, &it);
    showNotification("UNBOUND Probe 0.2.1 is recording (read only)");
    ULONGLONG attackEnd = 0;
    ULONGLONG next = 0;
    for (;;) {
        drainCalls();
        if (g_askAttack.exchange(false)) {
            out("==== ATTACK RECORDING starts");
            nearbyDetail();
            g_attack = true;
            attackEnd = GetTickCount64() + 20000;
        }
        if (g_attack && GetTickCount64() >= attackEnd) {
            g_attack = false;
            out("==== ATTACK RECORDING ends");
            showNotification("UNBOUND Probe: attack recording finished");
        }
        const bool dump = g_dump.exchange(false);
        if (dump || GetTickCount64() >= next) {
            scanPeds(dump);
            if (dump) nearbyDetail();
            next = GetTickCount64() + 2000;
        }
        WAIT(0);
    }
}

// The PERSCHAR names are unchecked ("guide"), so they get a script of their own: a fault here ends only this one. Each
// call is announced before it is made, so the log's last line names the culprit.
static void perscharMain() {
    while (!g_log) WAIT(500);
    if (getGameVersion() != kBuild) for (;;) WAIT(1000);
    WAIT(5000);
    std::map<Key, std::string> last;
    bool said = false;
    for (;;) {
        static Entity peds[1024];
        int n = worldGetAll(VH_WORLD_PEDS, peds, 1024);
        if (n > 1024) n = 1024;
        if (last.size() > 4096) last.clear();
        for (int i = 0; i < n; i++) {
            const Entity p = peds[i];
            if (!ENTITY::DOES_ENTITY_EXIST(p) || !PED::IS_PED_HUMAN(p)) continue;
            if (!said) out("perschar: first call _GET_PERSCHAR_INDEX_FROM_PED_INDEX");
            const Entity pc = PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(p);
            if (!said) out("perschar: it returned %016llx:%016llx", pc.a, pc.b);
            said = true;
            if (pc.valid()) {
                static int loud = 8;
                if (loud > 0) out("perschar: calling VALID, DEAD, CHARACTER_HASH, PED_INDEX on %016llx:%016llx", pc.a, pc.b);
                const int valid = PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(pc);
                char s[256];
                if (valid) {
                    const int dead = PERSCHAR::_IS_PERSISTENT_CHARACTER_DEAD(pc);
                    const uint32_t hash = (uint32_t)PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(pc);
                    const Entity back = PERSCHAR::_GET_PERSCHAR_PED_INDEX(pc);
                    snprintf(s, sizeof s, "perschar=%016llx:%016llx character=%08x persDead=%d entDead=%d roundtrip=%d model=%08x",
                             pc.a, pc.b, hash, dead, ENTITY::IS_ENTITY_DEAD(p) != 0, back == p, ENTITY::GET_ENTITY_MODEL(p));
                } else {
                    snprintf(s, sizeof s, "perschar=%016llx:%016llx not valid", pc.a, pc.b);
                }
                if (loud > 0) loud--;
                std::string& l = last[Key(p.a, p.b)];
                if (l != s) { out("STORY CHARACTER ped %016llx:%016llx %s", p.a, p.b, s); l = s; }
            }
            if (i % 6 == 5) WAIT(0);
        }
        WAIT(2000);
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        scriptRegister(module, scriptMain);
        scriptRegisterAdditionalThread(module, perscharMain);
    } else if (reason == DLL_PROCESS_DETACH) {
        scriptUnregister(module);
        if (g_log) fclose(g_log);
        g_log = nullptr;
    }
    return TRUE;
}
