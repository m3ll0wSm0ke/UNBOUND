#include "cover.h"
#include <atomic>
#include <intrin.h>
#include <iterator>
namespace unbound {
namespace {
struct Context { uint64_t *args, *ret; int32_t argc, retc; };  // what a native's handler is given (ViceHook, core.h)
typedef void (*Handler)(Context*);
constexpr int kCount = 13, kState = 5, kSwap = 7, kBusy = 8, kPad = 9;  // from kPad on: the swap buttons, not a person
constexpr uint32_t kWheel = 0x799A5B50, kSwitch = 0xA081CCED;  // INPUT_CHARACTER_WHEEL, INPUT_SWITCH_CHARACTER
// The handlers scripts learn of a death through, with their addresses in build 1.0.2.1 (ViceHook's native table).
constexpr struct { const char* name; uint32_t rva; } kAsk[kCount] = {
    {"IS_ENTITY_DEAD", 0x3C0DDB0}, {"IS_PED_DEAD_OR_DYING", 0x4BD0030}, {"IS_PED_FATALLY_INJURED", 0x4BD0580},
    {"IS_PED_DYING", 0x4BD0200}, {"IS_PERSISTENT_CHARACTER_DEAD", 0x4BD1E10}, {"GET_PED_HEALTH_STATE", 0x4BCCC30},
    {"IS_PED_INCAPACITATED", 0x3CD4730}, {"IS_PROTAGONIST_PED_READY_FOR_SWITCH", 0x4503560},
    {"IS_IN_USE_STORY_CHARACTER", 0x4502DA0}, {"IS_CONTROL_PRESSED", 0x4BCF600}, {"IS_CONTROL_JUST_PRESSED", 0x4BCF540},
    {"IS_CONTROL_JUST_RELEASED", 0x4BCF5A0}, {"GET_CONTROL_NORMAL", 0x4BCA980}};
Handler g_original[kCount];
std::atomic<uint32_t> g_told[kCount];
std::atomic<bool> g_on{false}, g_noSwap{false}, g_swapAsked{false};
std::atomic<uint32_t> g_lead{0};
std::atomic<uint64_t> g_who[4];  // the partner's ped and character, two cells each
uint64_t g_base, g_end;

void answer(int i, Context* c, uint64_t caller) {
    g_original[i](c);
    if (i >= kPad) {  // while they are in hospital the swap buttons are never down for the game's scripts
        if (!g_noSwap || !c || !c->args || !c->ret || c->argc < 2 || caller < g_base || caller >= g_end) return;
        const uint32_t input = (uint32_t)c->args[1];
        if ((input == kWheel || input == kSwitch) && (uint32_t)c->ret[0]) { c->ret[0] = 0; g_told[i]++; }
        return;
    }
    if (!g_on.load(std::memory_order_acquire) || caller < g_base || caller >= g_end) return;  // plugins hear the truth
    if (!c || !c->args || !c->ret || c->argc < 1) return;
    if (i == kBusy) {  // the swap gives up at once when the other lead is busy
        if (!g_noSwap || (uint32_t)c->args[0] != g_lead) return;
        c->ret[0] = 1;
        g_told[i]++;
        return;
    }
    if (c->argc < 2) return;
    const uint64_t a = c->args[0], b = c->args[1];
    if (!a || !((a == g_who[0] && b == g_who[1]) || (a == g_who[2] && b == g_who[3]))) return;
    if (i == kSwap) {  // a swap is under way and holds the player until this is true: never say no, hand control back afterwards
        if (g_noSwap) g_swapAsked = true;
        return;
    }
    const uint32_t v = (uint32_t)c->ret[0];
    if (i == kState ? v < 3 || v > 6 : !(v & 0xFF)) return;  // health state: 3 dying, 6 dead
    c->ret[0] = 0;
    g_told[i]++;
}
template <int I> void hook(Context* c) { answer(I, c, (uint64_t)_ReturnAddress()); }
const Handler kHooks[kCount] = {hook<0>, hook<1>, hook<2>, hook<3>, hook<4>, hook<5>, hook<6>, hook<7>, hook<8>,
                                 hook<9>, hook<10>, hook<11>, hook<12>};

// What the scripts do about a death, for the log: whose it was, and which call ends the game.
constexpr struct { uint64_t id; const char* name; } kWatch[] = {
    {0xDDB8A43E03C55389ull, "SET_GAMEPLAY_STATE_MODE"}, {0x307EF1D689D879F5ull, "SET_PLAYER_STATE_DEAD"},
    {0x6E1B592683AFCE7Dull, "NOTIFY_PLAYER_DIED"}, {0x9D9CD2CF2AE9AF0Eull, "SET_PLAYER_STATE_PLAYING"},
    {0x98EC55ADF4C56654ull, "SET_PERSCHAR_DEAD"}, {0xA21A9B863500F9D0ull, "SET_PERSCHAR_PERMANENTLY_DEAD"}};
struct Event { uint64_t id, a, b; };
SRWLOCK g_lock = SRWLOCK_INIT;
Event g_events[32];
int g_eventCount;
bool yes(BOOL b) { return (b & 0xFF) != 0; }
bool exists(const Entity& e) { return e.valid() && yes(ENTITY::DOES_ENTITY_EXIST(e)); }
void cover(const Entity& ped, const Entity& pc) {
    g_on = false;
    g_who[0] = ped.a; g_who[1] = ped.b; g_who[2] = pc.a; g_who[3] = pc.b;
    g_on.store(pc.valid(), std::memory_order_release);
}
}  // namespace
void PartnerCover::watched(uint64_t id, const uint64_t* args, int argc, const uint64_t*) {
    AcquireSRWLockExclusive(&g_lock);
    if (g_eventCount < (int)std::size(g_events)) g_events[g_eventCount++] = {id, argc > 0 ? args[0] : 0, argc > 1 ? args[1] : 0};
    ReleaseSRWLockExclusive(&g_lock);
}
void PartnerCover::start(HMODULE module) {
    size_t size = 0;
    g_base = (uint64_t)getGameImage(&size);
    g_end = g_base + size;
    int in = 0;
    for (int i = 0; i < kCount && g_base; i++) {
        uint8_t have[12];
        void* const at = (void*)(g_base + kAsk[i].rva);
        if (kAsk[i].rva + sizeof have < size && memRead(at, have, sizeof have) &&
            hookInstall(module, at, (void*)kHooks[i], (void**)&g_original[i], have, sizeof have)) in++;
        else log_.info("cover: no hook on %s", kAsk[i].name);
    }
    for (const auto& w : kWatch) if (!nativeWatch(w.id, watched)) log_.info("cover: cannot watch %s", w.name);
    ready_ = in > 0;
    log_.info("cover: %d of %d questions about a death can be answered", in, kCount);
}
void PartnerCover::frame(bool on) {
    if (g_on && (!on || PLAYER::PLAYER_PED_ID() == ped_)) g_on = false;
}
void PartnerCover::tick(bool on) {
    const Entity me = PLAYER::PLAYER_PED_ID();
    Event e[32];
    AcquireSRWLockExclusive(&g_lock);
    const int n = g_eventCount;
    for (int i = 0; i < n; i++) e[i] = g_events[i];
    g_eventCount = 0;
    ReleaseSRWLockExclusive(&g_lock);
    for (int i = 0; i < n && lines_ < 400; i++, lines_++)
        for (const auto& w : kWatch)
            if (w.id == e[i].id)
                log_.info("cover: a script called %s(%llx, %llx); player health %d dead %d, partner dead %d", w.name, e[i].a, e[i].b,
                          exists(me) ? ENTITY::GET_ENTITY_HEALTH(me) : -1, exists(me) && yes(ENTITY::IS_ENTITY_DEAD(me)),
                          exists(ped_) && yes(ENTITY::IS_ENTITY_DEAD(ped_)));
    for (int i = 0; i < kCount; i++)
        if (const uint32_t t = g_told[i].exchange(0); t && lines_ < 400) {
            static bool said[kCount];
            if (!said[i]) { said[i] = true; lines_++; log_.info("cover: %s about the %s: told %s (%u times so far)", kAsk[i].name, i >= kPad ? "swap buttons" : "partner", i == kBusy ? "yes" : "no", t); }
        }
    if (!ready_ || !on || !exists(me)) { g_on = false; return; }
    for (uint32_t lead : {0x072B3FF4u, 0xD058819Fu}) {  // player_jason, player_lucia
        const Entity pc = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(lead);
        if (!pc.valid() || !yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(pc))) continue;
        Entity ped = PERSCHAR::_GET_PERSCHAR_PED_INDEX(pc);
        if (ped == me) continue;
        if (!ped.valid() && pc == pc_) ped = ped_;  // the character has let go of the body: still the same one
        if (!(pc == pc_) || !(ped == ped_)) { log_.info("cover: partner %08x, ped %llx", lead, ped.a); ped_ = ped; pc_ = pc; lead_ = lead; g_lead = lead; }
        if (!g_on || g_who[0] != ped.a || g_who[2] != pc.a) cover(ped, pc);
        return;
    }
    g_on = false;
}
void PartnerCover::leave(bool revive) {
    if (revive && pc_.valid() && yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(pc_)) &&
        !(PERSCHAR::_GET_PERSCHAR_PED_INDEX(pc_) == PLAYER::PLAYER_PED_ID()) &&
        (yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_DEAD(pc_)) || (exists(ped_) && yes(ENTITY::IS_ENTITY_DEAD(ped_))))) {
        const bool said = yes(PERSCHAR::_REVIVE_PERSCHAR(pc_));
        log_.info("cover: a mission starts and the partner is dead: revive said %d, still dead %d", said, yes(PERSCHAR::_IS_PERSISTENT_CHARACTER_DEAD(pc_)));
    }
    g_on = false;
}
void PartnerCover::noSwap(bool on) { g_noSwap = on; if (!on) g_swapAsked = false; }
bool PartnerCover::swapAsked() { return g_swapAsked.exchange(false); }
void PartnerCover::restore(const char* why) {
    g_on = false;
    if (ready_) log_.info("cover: off: %s", why);
}
}
