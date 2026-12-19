// EngineFreedom against a made-up game image: the expected bytes at every address, and small stand-ins for the game's
// functions. Shows that our answers are what we mean them to be; it says nothing about the real game's functions.
#include "../unbound/engine.h"
#include <cstdio>
#include <map>
#include <vector>
using namespace unbound;
typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
static constexpr size_t kSize = 0xAC00000;
static u8* g_img;
static std::map<u32, void*> g_hook, g_orig;  // by address in the image
static bool g_wrong;
static int g_fail, g_run;
#define CHECK(x) do { g_run++; if (!(x)) { g_fail++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static u8* page(u32 rva, size_t n = 64) { VirtualAlloc(g_img + rva, n, MEM_COMMIT, PAGE_EXECUTE_READWRITE); return g_img + rva; }
static void jump(u32 rva, void* to) {
    u8* p = page(rva);
    const u8 code[6] = {0xFF, 0x25, 0, 0, 0, 0};
    memcpy(p, code, 6);
    memcpy(p + 6, &to, 8);
}
// ---- What ViceHook gives ----
VH_API void* getGameImage(size_t* size) { *size = kSize; return g_img; }
VH_API BOOL memRead(const void* a, void* out, size_t n) {
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(a, &m, sizeof m) || m.State != MEM_COMMIT) return FALSE;
    memcpy(out, a, n);
    return TRUE;
}
static u64 nothing(u64, u64, u64, u64) { return 0; }
VH_API int hookInstall(HMODULE, void* target, void* detour, void** original, const void* expected, int size) {
    if (memcmp(target, expected, (size_t)size)) return 0;
    const u32 rva = (u32)((u8*)target - g_img);
    g_hook[rva] = detour;
    *original = g_orig.count(rva) ? g_orig[rva] : (void*)nothing;
    return (int)g_hook.size();
}
template <class R, class... A> static R call(u32 rva, A... a) { return ((R(*)(A...))g_hook.at(rva))(a...); }

// ---- A small world. Addresses inside a person are the game's. ----
#pragma warning(disable : 4324)  // padded by alignas: meant
struct alignas(16) Person {
    u8 e[0x100] = {}, flags[0x200] = {}, hc[0x40] = {}, hd[0xE00] = {}, proofs[0x40] = {};
    bool lead = false, ally = false, dead = false, civil = false;
};
static Person g_me, g_lucia, g_story, g_plain, g_child, g_double;
static Person* const kAll[] = {&g_me, &g_lucia, &g_story, &g_plain, &g_child, &g_double};
static u8 g_info[0x1200], g_tg[0x1700], g_stance[0xD00], g_rel[0x20];
template <class T> static T& v(u8* p, size_t o) { return *(T*)(p + o); }
static Person* byId(u32 id) { return id >= 1 && id <= 6 ? kAll[id - 1] : nullptr; }
static Person* of(u8* e) { for (Person* p : kAll) if (p->e == e) return p; return nullptr; }
static u8 isLocal(u32 id) { return id == 1; }
static u8 isLeadFn(u8* e) { return of(e)->lead; }
static u8 isDead(u32 id) { return byId(id)->dead; }
static u8* relOf(u8* e) { return of(e)->ally ? g_rel : nullptr; }
static u8* infoOf(u32) { return g_info; }
static u8* none(u32) { return nullptr; }
static u8* flagsOf(u32 id) { return byId(id)->flags; }
static u8* healthOf(u32 id) { return byId(id)->hc; }
static u8* proofsOf(u32 id) { return byId(id)->proofs; }
static u8* fromHandle(u32 id) { Person* p = byId(id); return p ? p->e : nullptr; }
static u8* pedOf(const Entity* r) { return fromHandle((u32)r->a); }
static int g_unlocks;
static void unlock(u8* hd) { g_unlocks++; hd[0x88] = 0; }
static void unpack(const float* in, float* out) { memcpy(out, in, 16); }
static void inputId(u8*, u32* out, u32 hash) { *out = hash & 0xFFFFFF; }
// Originals
static u32 cannotFire(u8*, u8* t, u8) { Person* p = of(t); return p->civil ? 0x19 : p->ally ? 0x17 : 0; }
static void setInvincible(u8* hd, u8 x) { hd[0x89] = x; }
static void setCompanion(u8* hd, u8* hc, u8 x) {
    hd[0x124] = !x;
    hc[0x17] = (u8)(x ? hc[0x17] | 2 : hc[0x17] & ~2);
    call<void>(0x151A710, hd, x);  // as the game does: through the hooked function
}
static void setProofBit(u8* c, u32 bit, u8 x) { u32& p = v<u32>(c, 0x10); p = x ? p | 1u << bit : p & ~(1u << bit); }
static u32 g_area[3];
static u8 areaBit(float*, u32, u32 bit) { return g_area[bit >> 5] >> (bit & 31) & 1; }
static u8 areaSpot(float*, u32 bit) { return areaBit(nullptr, 0, bit); }
static u8 areaMask(float*, u32, const u32* m, u8*) { return (g_area[0] & m[0]) | (g_area[1] & m[1]) | (g_area[2] & m[2]) ? 1 : 0; }
static u8 areaCollect(u8** ctx, u8*) { memcpy(ctx[2], g_area, 12); return 1; }
static u32 g_reason;
static u32 blockReason(u8*) { return g_reason; }
static int g_firingOff, g_inputOff;
static void disableFiring(u8, u8) { g_firingOff++; }
static void inputOff(u8*, const void*, u32) { g_inputOff++; }
static u64 yesFn() { return 1; }
static u8 noFn() { return 0; }
static u8 friendly(u8* a, u8* b, u8, u8, u8, u8) { return (of(a)->ally || of(b)->ally) ? 1 : 0; }
static u32 code19() { return 0x19; }
static void nothing3() {}
static u8 bulletTest(u8* t, u8*, u8*, float r, u8*, u8*, u8*, u64 last) { return r == 2.5f && last == 77 && !(of(t)->flags[0x4A] & 2) ? 1 : 0; }

static void person(Person& p, u32 id, bool lead, bool ally) {
    p = Person{};
    p.lead = lead;
    p.ally = ally;
    p.e[0x30] = 3;
    v<u32>(p.e, 0x9C) = id;
    v<u8*>(p.hc, 0x20) = p.hd;
    v<u8*>(p.hd, 0xD20) = p.e;
    v<u8*>(p.proofs, 8) = p.e;
    p.hd[0x124] = 1;
    v<int>(p.hd, 0xB4) = 6;
}
static void protect(Person& p) {
    p.hd[0x89] = p.hd[0x88] = 1;
    p.hd[0x124] = 0;
    p.hc[0x17] |= 2;
    v<u32>(p.proofs, 0x10) = 0x80000702;
    v<u32>(p.proofs, 0x18) = 1;
    p.flags[0x4A] = 0xFF;
    p.flags[0x79] = 0x10;
}
static bool guarded(Person& p) {
    return p.hd[0x89] && !p.hd[0x124] && (p.hc[0x17] & 2) && v<u32>(p.proofs, 0x10) == 0x80000702 && v<u32>(p.proofs, 0x18) == 1 &&
           p.flags[0x4A] == 0xFF && p.flags[0x79] == 0x10;
}
static bool bare(Person& p) {
    return !p.hd[0x89] && p.hd[0x124] && !(p.hc[0x17] & 2) && v<u32>(p.proofs, 0x10) == 0x80000000 && !v<u32>(p.proofs, 0x18) &&
           p.flags[0x4A] == 0xFD && !p.flags[0x79];
}
static void world() {
    person(g_me, 1, true, false);
    person(g_lucia, 2, true, true);
    person(g_story, 3, false, true);
    person(g_plain, 4, false, false);
    person(g_child, 5, false, false);
    g_child.civil = true;
    for (Person* p : {&g_lucia, &g_story, &g_child}) protect(*p);
    v<u8*>(page(0xAB56E38), 0) = g_me.e;
    memset(g_tg, 0, sizeof g_tg);
    v<u8*>(g_tg, 8) = g_me.e;
    v<u8*>(g_info, 0x10B0) = g_tg;
    v<u8*>(g_info, 0x10A8) = g_stance;
    v<u32>(g_rel, 0x10) = 0xA448EF1C;
    memset(g_area, 0, sizeof g_area);
    g_reason = 0;
}
static const u32 kCalls[] = {0x16B23B3, 0x04E952A, 0x1240FF1, 0x351F331, 0x0DD5E68, 0x43FFD80, 0x36EDCF4, 0x103D139, 0x103D32F, 0x28054E0, 0x2528432};
// Calls the friend test from inside the image, as the game would at that place.
static u8 friendFrom(u32 at, u8* a, u8* b) { return ((u8(*)(u8*, u8*, u64, u64))(g_img + at - 4))(a, b, 0, 0); }
static u8 g_site;
static u8 threat(u8, u8* t, u8* me) { return friendFrom(kCalls[0], t, me); }

static void image() {
    g_img = (u8*)VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    // The bytes as Classic Mode gives them, typed in apart from the module's own list for a few, so that a slip shows.
    struct { u32 rva; const char* b; int n; } first[] = {
        {0x0632380, "\x56\x57\x48\x83\xEC\x28", 6}, {0x40F3260, "\x56\x57\x48\x83\xEC\x28\x48\x89\xCE", 9},
        {0x27FE400, "\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x30", 10}, {0x012AC20, "\x48\x8B\x05\xB1\xFF\x86\x09", 7}};
    for (auto& f : first) memcpy(page(f.rva), f.b, (size_t)f.n);
    for (u32 c : kCalls) {  // sub rsp,38h; call; add rsp,38h; ret
        u8* p = page(c - 4) ;
        const int rel = (int)(0x4FE0120 - (c + 5));
        const u8 in[4] = {0x48, 0x83, 0xEC, 0x38}, out[5] = {0x48, 0x83, 0xC4, 0x38, 0xC3};
        memcpy(p, in, 4);
        p[4] = 0xE8;
        memcpy(p + 5, &rel, 4);
        memcpy(p + 9, out, 5);
    }
    jump(0x4DA28F0, (void*)isLocal); jump(0x0E8D610, (void*)isLeadFn); jump(0x4E23920, (void*)isDead); jump(0x4FC0450, (void*)relOf);
    jump(0x4DA6540, (void*)infoOf); jump(0x5226DC0, (void*)none); jump(0x5069EB0, (void*)none); jump(0x4EF6280, (void*)flagsOf);
    jump(0x5049640, (void*)healthOf); jump(0x03DDB40, (void*)proofsOf); jump(0x597FFA0, (void*)unlock); jump(0x041E240, (void*)fromHandle);
    jump(0x4DC3790, (void*)unpack); jump(0x0B1B050, (void*)inputId); jump(0x0D1B500, (void*)noFn);
    page(0x4FE0120);
    // The ped lookup: the real first bytes (push rsi; sub rsp,20h; call; test rax,rax), and a stand-in where they call to.
    memcpy(page(0x526E340), "\x56\x48\x83\xEC\x20\xE8\x86\x8F\x1C\xFB\x48\x85\xC0\x48\x83\xC4\x20\x5E\xC3", 19);
    jump(0x526E34A + (u32)0xFB1C8F86, (void*)pedOf);
    g_orig = {{0x27FE400, (void*)cannotFire}, {0x151A710, (void*)setInvincible}, {0x4BBC750, (void*)setCompanion}, {0x03DD960, (void*)setProofBit},
              {0x4F68BD0, (void*)areaBit}, {0x5289370, (void*)areaSpot}, {0x05778D0, (void*)areaMask}, {0x40F3260, (void*)areaCollect},
              {0x0632380, (void*)blockReason}, {0x4512980, (void*)disableFiring}, {0x198C8A0, (void*)inputOff}, {0x012AC20, (void*)yesFn},
              {0x4FE0120, (void*)friendly}, {0x17B34A0, (void*)code19}, {0x27FEA40, (void*)threat}, {0x4626D50, (void*)yesFn},
              {0x36F9A80, (void*)yesFn}, {0x103CD40, (void*)nothing3}, {0x25668C0, (void*)bulletTest}, {0x14046B0, (void*)nothing3},
              {0x0D1BB00, (void*)yesFn}, {0x08EC540, (void*)yesFn}, {0x089F650, (void*)yesFn},
              {0x4E52860, (void*)yesFn}, {0x4E725B0, (void*)yesFn}, {0x33A9680, (void*)noFn}};
}
struct Entry { u32 rva; const char* hex; };
// Every other address and its bytes, from Classic Mode's source, as text.
static const Entry kEntries[] = {
    {0x151A710, "389189000000"}, {0x4BBC750, "5657534883EC20"}, {0x57638A0, "56534883EC2889D3"}, {0x03DD960, "448B5110410FB6C041B901000000"},
    {0x151A630, "4156565755534883EC304889CF"}, {0x4F68BD0, "56574883EC58"}, {0x5289370, "4883EC38C5F82801488D4C2420"},
    {0x05778D0, "41565657534881ECB8020000"}, {0x379E800, "565755534883EC38"}, {0x1466850, "41574156415541545657555348" "81ECD8000000"},
    {0x4512980, "534883EC2089D3"}, {0x198C8A0, "41565657534883EC28"}, {0x0E77590, "41565657534883EC28"}, {0x089F650, "56574883EC28"},
    {0x089F610, "534883EC20"}, {0x089EA20, "5657534883EC20"}, {0x40FB720, "5657534883EC20"}, {0x27F23C0, "4157415641554154565755534881EC58040000"},
    {0x08EC540, "4156565755534881EC80000000"}, {0x0FB9530, "5657534883EC30"}, {0x37B5720, "56574883EC284889D6"},
    {0x379E6E0, "4156565755534883EC304989D6"}, {0x0D1C240, "4157415641554154565755534881EC98000000"}, {0x0D1CC80, "4156565755534883EC204889CF"},
    {0x17B34A0, "415741564154565755534883EC50"}, {0x103CD40, "4157415641554154565755534881EC18020000"}, {0x103B570, "56574883EC284889CE"},
    {0x2813110, "56574883EC38"}, {0x36F9A80, "41565657534883EC38"}, {0x0D1B470, "564883EC40C5F8284170"}, {0x0D1BB00, "415741564154565755534883EC20"},
    {0x03497A0, "415741565657534881EC60010000"}, {0x27FEA40, "41574156565755534883EC38"}, {0x27FE580, "4157415641554154565755534881ECA8000000"},
    {0x2802490, "4157415641554154565755534881ECA8000000"}, {0x28016A0, "4157415641554154565755534881ECA8000000"},
    {0x4626D50, "415741564154565755534883EC40"}, {0x195AC80, "56574883EC384889CE"}, {0x1F86400, "4157415641554154565755534883EC38"},
    {0x1BA2310, "564883EC2040B601"}, {0x25668C0, "4157415641554154565755534883EC68"}, {0x5893C80, "41574156565755534883EC28"},
    {0x0540B00, "41574156565755534883EC38"}, {0x14046B0, "4157415641554154565755534881EC68050000"},
    {0x4E52860, "89C82500003E003D00000600"}, {0x4E725B0, "89C82500003E003D00000600"}, {0x33A9680, "564883EC204889CE"}};

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    image();
    Logger log;
    EngineFreedom e(log);
    world();
    CHECK(!e.start(nullptr) && g_hook.empty());  // another game build: nothing is touched
    for (const Entry& x : kEntries) {
        u8* p = page(x.rva);
        for (const char* h = x.hex; *h; h += 2) { unsigned b; sscanf_s(h, "%2x", &b); *p++ = (u8)b; }
    }
    CHECK(e.start(nullptr) && g_hook.size() == std::size(kEntries) + 5);  // 4 typed above, and the friend test
    jump(0x4FE0120, g_hook.at(0x4FE0120));
    jump(0x4F68BD0, g_hook.at(0x4F68BD0));
    const EngineRules all{true, true, true, true, true};
    u8 *me = g_me.e, *lucia = g_lucia.e, *story = g_story.e, *plain = g_plain.e, *child = g_child.e;
    float here[4] = {}, far_[4] = {500};
    u32 seen[3];
    u8* ctx[3] = {nullptr, nullptr, (u8*)seen};

    // Switched off: the game's own answers.
    g_area[0] = 1u << 9 | 1u << 0x11 | 1; g_area[1] = 1u << 1; g_area[2] = 1u << 3; g_reason = 9;
    CHECK(call<u32>(0x0632380, me) == 9 && call<u8>(0x4F68BD0, here, 1u, 9u) == 1 && call<u64>(0x012AC20, 0ull, 0ull, 0ull, 0ull) == 1);
    CHECK(call<u8>(0x40F3260, ctx, (u8*)nullptr) == 1 && !memcmp(seen, g_area, 12));
    CHECK(friendFrom(kCalls[1], me, lucia) == 1 && call<u32>(0x27FE400, me, lucia, (u8)1) == 0x17 && guarded(g_lucia));

    // An open street: input blocks, firing blocks and momentary holds are the game's business.
    memset(g_area, 0, sizeof g_area);
    e.set(all);
    const u32 fire = 0x07CE1E61 & 0xFFFFFF, jumpKey = 0x1234;
    u8 map[4];
    call<void>(0x198C8A0, map, (const void*)&fire, 0u); CHECK(g_inputOff == 1);
    call<void>(0x4512980, (u8)0, (u8)1); CHECK(g_firingOff == 1);
    g_reason = 0x0A; CHECK(call<u32>(0x0632380, me) == 0x0A);
    g_reason = 0x08; CHECK(call<u32>(0x0632380, me) == 0x08);  // dead

    // A calm zone: weapon rules go, car theft (11h) and jumping (21h) stay.
    g_area[0] = 1u << 9 | 1u << 0x11 | 1; g_area[1] = 1u << 1; g_area[2] = 1u << 3;
    call<u8>(0x40F3260, ctx, (u8*)nullptr);
    CHECK(seen[0] == 1u << 0x11 && seen[1] == 1u << 1 && !seen[2]);
    CHECK(!call<u8>(0x4F68BD0, here, 1u, 9u) && !call<u8>(0x4F68BD0, here, 1u, 0u) && call<u8>(0x4F68BD0, here, 1u, 0x11u) && call<u8>(0x4F68BD0, here, 4u, 9u));
    CHECK(!call<u8>(0x5289370, here, 9u) && call<u8>(0x5289370, far_, 9u));
    const u32 weapon[3] = {1u << 9, 0, 0}, mixed[3] = {1u << 9 | 1u << 0x11, 0, 0};
    CHECK(!call<u8>(0x05778D0, here, 1u, weapon, (u8*)nullptr) && call<u8>(0x05778D0, here, 1u, mixed, (u8*)nullptr));
    CHECK(!call<u64>(0x012AC20, 0ull, 0ull, 0ull, 0ull));
    for (u32 r : {0x04u, 0x09u, 0x0Au, 0x14u, 0x26u, 0x27u, 0x28u, 0x2Eu}) { g_reason = r; CHECK(!call<u32>(0x0632380, me)); }
    for (u32 r : {0x08u, 0x0Bu, 0x10u}) { g_reason = r; CHECK(call<u32>(0x0632380, me) == r); }
    g_reason = 9; CHECK(call<u32>(0x0632380, plain) == 9);  // other people's weapons are theirs
    call<void>(0x198C8A0, map, (const void*)&fire, 0u); CHECK(g_inputOff == 1);
    call<void>(0x198C8A0, map, (const void*)&jumpKey, 0u); CHECK(g_inputOff == 2);
    call<void>(0x4512980, (u8)0, (u8)1); CHECK(g_firingOff == 1);
    CHECK(!call<u8>(0x089F650, me, 0u) && call<u8>(0x089F650, plain, 0u) == 1);
    CHECK(!call<u32>(0x08EC540, me, plain) && call<u32>(0x08EC540, me, child));
    g_info[0x100A] = 0x41; g_stance[0xCB3] = 0xA1; g_me.flags[0xE4] = 0x11;
    call<u8>(0x40F3260, ctx, (u8*)nullptr);
    CHECK(g_info[0x100A] == 1 && g_stance[0xCB3] == 1 && g_me.flags[0xE4] == 1);
    // Firing off, the rest on.
    e.set({true, false, true, false, false});
    call<u8>(0x40F3260, ctx, (u8*)nullptr); CHECK(seen[0] == (1u << 9 | 1u << 0x11));
    g_reason = 0x28; CHECK(call<u32>(0x0632380, me) == 0x28);
    call<void>(0x198C8A0, map, (const void*)&fire, 0u); CHECK(g_inputOff == 3);
    CHECK(call<u32>(0x08EC540, me, lucia) == 1);

    // The partner.
    e.set(all);
    g_unlocks = 0;
    CHECK(guarded(g_lucia) && guarded(g_story));
    v<u8*>(g_tg, 0x4E0) = lucia;
    CHECK(!friendFrom(kCalls[1], me, lucia) && !friendFrom(kCalls[10], me, lucia) && friendFrom(kCalls[1], plain, lucia));
    CHECK(friendFrom(kCalls[0], lucia, me) == 1 && !call<u8>(0x27FEA40, (u8)1, lucia, me));  // only inside the lock-on
    CHECK(guarded(g_lucia));  // looking changes nothing
    CHECK(!call<u32>(0x27FE400, me, lucia, (u8)1) && bare(g_lucia) && g_unlocks == 1 && guarded(g_story));
    CHECK(call<u8>(0x0D1C240, me, (u8*)nullptr, lucia) == 1 && call<u32>(0x17B34A0, me, (u8)0, (u8)0, (u8*)nullptr) == 1);
    CHECK(!call<u8>(0x36F9A80, (u8*)nullptr, me) && call<u8>(0x0D1B470, me) == 1 && !call<u8>(0x0D1BB00, me, 0u));
    CHECK(call<u8>(0x195AC80, lucia) == 1 && !call<u8>(0x195AC80, story) && !call<u8>(0x4626D50, lucia, (u8*)nullptr));
    CHECK(call<u8>(0x25668C0, lucia, me, (u8*)nullptr, 2.5f, (u8*)nullptr, (u8*)nullptr, (u8*)nullptr, 77ull) == 1);
    // The game protects her again meanwhile, and drops one protection: kept for later.
    call<void>(0x4BBC750, g_lucia.hd, g_lucia.hc, (u8)1); call<void>(0x03DD960, g_lucia.proofs, 4u, (u8)1); call<void>(0x03DD960, g_lucia.proofs, 1u, (u8)0);
    CHECK(bare(g_lucia));
    e.tick(GetTickCount64()); CHECK(bare(g_lucia));
    e.tick(GetTickCount64() + 11000);
    CHECK(g_lucia.hd[0x89] && !g_lucia.hd[0x124] && v<u32>(g_lucia.proofs, 0x10) == 0x80000710 && g_lucia.flags[0x4A] == 0xFF);

    // Never: the player, people marked as non-combatants, whoever is switched off.
    world();
    u8 skip = 1;
    CHECK(!call<u8>(0x0D1C240, me, (u8*)nullptr, me) && !call<u8>(0x0D1C240, me, (u8*)nullptr, child) && guarded(g_child));
    v<u8*>(g_tg, 0x4E0) = child; CHECK(call<u8>(0x0D1BB00, me, 0u) == 1 && call<u32>(0x17B34A0, me, (u8)0, (u8)0, (u8*)nullptr) == 0x19);
    e.set({true, true, true, false, true});
    CHECK(call<u32>(0x27FE400, me, lucia, (u8)1) == 0x17 && guarded(g_lucia));
    CHECK(!call<u8>(0x1F86400, story, me, 0u, &skip) && !skip && bare(g_story));
    e.set({true, true, true, true, false}); e.tick(0); CHECK(!bare(g_story) && guarded(g_story));  // at once, not in 10 s

    // Mercy: the partner can be hurt but keeps "cannot die"; it is added for a moment when it was not there.
    world(); e.set({}); e.tick(GetTickCount64() + 11000); world();
    const unsigned hits = EngineFreedom::partnerHits();
    g_unlocks = 0;
    e.set({true, true, true, true, true, true});
    u8 hit[0x240] = {}; v<u8*>(hit, 0x228) = lucia; v<u8*>(hit, 0x40) = me;
    call<void>(0x14046B0, hit, (u8*)nullptr, (u8*)nullptr);
    CHECK(EngineFreedom::partnerHits() == hits + 1 && !g_unlocks);
    CHECK(!g_lucia.hd[0x124] && (g_lucia.hc[0x17] & 2) && !g_lucia.hd[0x89] && !v<u32>(g_lucia.proofs, 0x18));
    e.set({}); e.tick(0); CHECK(guarded(g_lucia));
    person(g_lucia, 2, true, true);  // never protected
    e.set({true, true, true, true, true, true});
    call<void>(0x14046B0, hit, (u8*)nullptr, (u8*)nullptr); CHECK(!g_lucia.hd[0x124]);
    e.set({}); e.tick(0); CHECK(g_lucia.hd[0x124] && !(g_lucia.hc[0x17] & 2) && !g_lucia.hd[0x89]);
    person(g_lucia, 2, true, true); g_lucia.hd[0x124] = 0;  // only half of the lock, as after a stay in hospital
    e.set({true, true, true, true, true, true});
    call<void>(0x14046B0, hit, (u8*)nullptr, (u8*)nullptr); CHECK((g_lucia.hc[0x17] & 2) && !g_lucia.hd[0x124] && !g_lucia.hd[0x89]);
    e.set({}); e.tick(0); CHECK(!g_lucia.hd[0x124] && !(g_lucia.hc[0x17] & 2));  // as it was
    world();

    // The partner's dead double: open to the player also while the partner is protected; other dead people are not.
    person(g_double, 6, true, true); protect(g_double); g_double.dead = true;
    u8* body = g_double.e;
    Entity dbl, mine; dbl.a = 6; mine.a = 1;
    const EngineRules stay{true, true, true, false, true, true};
    e.set(stay);
    CHECK(call<u32>(0x27FE400, me, body, (u8)1) == 0x17 && friendFrom(kCalls[1], me, body) == 1);  // not told yet
    e.body(dbl, Entity{}); CHECK(friendFrom(kCalls[1], me, body) == 1);  // the lookup does not find the player: not trusted
    e.body(dbl, mine);
    const unsigned before = EngineFreedom::partnerHits();
    // Gore: allowed on the body, and on nobody else who is spared it.
    const u32 bodyNo = v<u32>(body, 0x9C), luciaNo = v<u32>(lucia, 0x9C);
    CHECK(!call<u8>(0x4E52860, bodyNo) && !call<u8>(0x4E725B0, bodyNo) && call<u8>(0x33A9680, body) == 1);
    CHECK(call<u8>(0x4E52860, luciaNo) == 1 && call<u8>(0x4E725B0, luciaNo) == 1 && !call<u8>(0x33A9680, lucia));
    g_unlocks = 0;
    v<u8*>(hit, 0x228) = body;
    CHECK(!friendFrom(kCalls[1], me, body) && friendFrom(kCalls[1], plain, body) == 1 && !call<u32>(0x27FE400, me, body, (u8)1));
    CHECK(call<u8>(0x0D1C240, me, (u8*)nullptr, body) == 1 && !call<u8>(0x4626D50, body, (u8*)nullptr) && call<u8>(0x195AC80, body) == 1);
    CHECK(call<u8>(0x25668C0, body, me, (u8*)nullptr, 2.5f, (u8*)nullptr, (u8*)nullptr, (u8*)nullptr, 77ull) == 1);
    CHECK(!call<u8>(0x2813110, body) && call<u8>(0x27FEA40, (u8)1, body, me) == 1);  // no lock-on to the dead
    call<void>(0x14046B0, hit, (u8*)nullptr, (u8*)nullptr);
    CHECK(EngineFreedom::partnerHits() == before && !g_unlocks && !g_double.hd[0x89] && !g_double.hd[0x124]);
    CHECK(call<u32>(0x27FE400, me, lucia, (u8)1) == 0x17 && guarded(g_lucia));  // the real one stays protected
    g_story.dead = true; CHECK(!call<u8>(0x0D1C240, me, (u8*)nullptr, story)); g_story.dead = false;
    e.tick(GetTickCount64()); CHECK(call<u8>(0x195AC80, body) == 1);
    e.set({false, false, false, false, false, true}); CHECK(!friendFrom(kCalls[1], me, body));  // everything else off
    e.set({}); CHECK(friendFrom(kCalls[1], me, body) == 1 && call<u8>(0x4E52860, bodyNo) == 1 && !call<u8>(0x33A9680, body));  // a mission
    e.set(stay); e.body(Entity{}, mine); CHECK(friendFrom(kCalls[1], me, body) == 1 && call<u32>(0x27FE400, me, body, (u8)1) == 0x17);
    e.set({}); e.tick(0); world();

    // Non-combatants: only a known adult, only in a calm place, and only while that is switched on.
    Entity kid, other; kid.a = 5; other.a = 4;
    const EngineRules places{true, true, true, true, false, false, true};
    g_area[0] = 1u << 9;
    e.set(places); call<u8>(0x40F3260, ctx, (u8*)nullptr);
    CHECK(EngineFreedom::inPlace() && EngineFreedom::meet(kid, mine, false) && !EngineFreedom::meet(other, mine, false));  // marked, not known
    CHECK(call<u32>(0x27FE400, me, child, (u8)1) == 0x19 && !call<u8>(0x0D1C240, me, (u8*)nullptr, child) && guarded(g_child));
    CHECK(!EngineFreedom::meet(kid, Entity{}, true) && call<u32>(0x27FE400, me, child, (u8)1) == 0x19);  // the lookup is not trusted
    CHECK(EngineFreedom::meet(kid, mine, true));
    CHECK(!call<u32>(0x27FE400, me, child, (u8)1) && call<u8>(0x0D1C240, me, (u8*)nullptr, child) == 1 && bare(g_child));
    e.tick(GetTickCount64()); CHECK(bare(g_child));
    e.set(all); CHECK(call<u32>(0x27FE400, me, child, (u8)1) == 0x19);  // switched off
    e.set({false, true, true, true, true, false, true}); CHECK(!EngineFreedom::inPlace() && call<u32>(0x27FE400, me, child, (u8)1) == 0x19);
    e.set(places); g_child.dead = true; CHECK(!call<u8>(0x0D1C240, me, (u8*)nullptr, child)); g_child.dead = false;
    const u32 sprint = 0x8FFC75D6 & 0xFFFFFF; u8 map2[4]; const int offs = g_inputOff;
    call<void>(0x198C8A0, map2, (const void*)&sprint, 0u); CHECK(g_inputOff == offs);
    e.set({}); e.tick(0); CHECK(guarded(g_child)); world();

    // A death is left alone; leaving free roam gives everything else back.
    e.set(all);
    u8 damage[0x240] = {}; v<u8*>(damage, 0x228) = story; v<u8*>(damage, 0x40) = me;
    call<void>(0x14046B0, damage, (u8*)nullptr, (u8*)nullptr); CHECK(bare(g_story));
    v<u8*>(damage, 0x228) = lucia; v<u8*>(damage, 0x40) = plain;
    call<void>(0x14046B0, damage, (u8*)nullptr, (u8*)nullptr); CHECK(guarded(g_lucia));  // someone else's attack
    v<u8*>(damage, 0x40) = me;
    call<void>(0x14046B0, damage, (u8*)nullptr, (u8*)nullptr); CHECK(bare(g_lucia));
    g_story.dead = true;
    e.restore("test");
    CHECK(guarded(g_lucia) && bare(g_story));
    CHECK(friendFrom(kCalls[1], me, lucia) == 1 && call<u8>(0x4F68BD0, here, 1u, 9u) == 0);
    (void)g_wrong; (void)g_site; (void)jumpKey;
    printf("engine: %d checks, %d failed\n", g_run, g_fail);
    return g_fail != 0;
}
