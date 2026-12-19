// The layout of the story's runner (program, type indexes, offsets, and where the heaps are) is ViceHook's work:
// src/flow.cpp and src/patterns.cpp, https://github.com/0x000NULL/vicehook, MIT License, Copyright (c) 2026 Ethan
// Aldrich; the licence text is in THIRD_PARTY.md. Game build 1.0.2.1 only. Nothing here writes to the game.
#include "clock.h"
#include <algorithm>
#include <atomic>
#include <intrin.h>
#include <vector>
namespace unbound {
namespace {
typedef uint32_t u32;
typedef uint64_t u64;
constexpr u32 kHeapCode = 0x7CD4B0;  // mov rax,[young]; ... ; sub rsi,[old]: names both heap pointers
constexpr u64 kUsual = 0x550000000ull, kHeader = 0x00FFFFFFFFFFFFFFull;
constexpr u32 kProgramName = 0x08D17348, kRunnerType = 15749, kStateType = 19552, kProviderType = 14843;
constexpr u32 kTicking = 0x20, kActive = 0x18;
constexpr size_t kChunk = 4u << 20;

struct Found { u64 runner = 0, state = 0; u64 rec[3] = {}; int nodes = -1; };
SRWLOCK g_lock = SRWLOCK_INIT;
Found g_found;
std::atomic<int> g_scans{0}, g_ms{0}, g_count{0};
std::atomic<bool> g_stop{false};
HANDLE g_thread, g_wake;
std::atomic<u64> g_program{0};  // the story program, where it is loaded in this run
std::atomic<u32> g_mb{0}, g_headers{0};
std::atomic<bool> g_flag{false};
u64 g_spaces[2];  // addresses of the pointers to the two heaps

u64 q(u64 p) { u64 v = 0; return p && memRead((const void*)p, &v, 8) ? v : 0; }
u32 d(u64 p) { u32 v = 0; return p && memRead((const void*)p, &v, 4) ? v : 0; }
u64 header(u64 o) { return q(o) & kHeader; }
bool records(u64* rec) {
    const u64 p = g_program;
    if (!p || d(p + 0x10) != kProgramName) return false;
    const u64 types = q(p + 0x30);
    if (!types) return false;
    const u32 index[3] = {kRunnerType, kStateType, kProviderType};
    for (int i = 0; i < 3; i++) rec[i] = types + 0x88ull * index[i];
    return true;
}
// From the running script's own list of the programs it uses. Script thread only: the thread's block is found through
// Windows' table of them, as the one with a script context whose functions are the game's.
void findProgram() {
    if (const u64 p = g_program; p && d(p + 0x10) == kProgramName) return;
    size_t size = 0;
    const u64 base = (u64)getGameImage(&size), slots = __readgsqword(0x58);
    for (int i = 0; i < 128; i++) {
        const u64 block = q(slots + i * 8ull), context = block ? q(block + 0x1478) : 0, functions = q(context);
        if (functions < base || functions >= base + size) continue;
        const u64 root = q(context + 0x20);
        if (d(root + 0x10) == kProgramName) { g_program = root; return; }
        const u64 list = q(root + 0x148);
        const u32 n = d(root + 0x144);
        for (u32 k = 0; list && k < n && k < 512; k++)
            if (d(list + k * 24ull + 8) == kProgramName)
                if (const u64 p = q(list + k * 24ull); d(p + 0x10) == kProgramName) { g_program = p; return; }
    }
    if (d(kUsual + 0x10) == kProgramName) g_program = kUsual;
}
void flagged(u64, const u64*, int, const u64*) { g_flag = true; }
bool valid(const Found& f) {
    return f.runner && header(f.runner) == f.rec[0] && q(f.runner + 8) == f.state && header(f.state) == f.rec[1];
}
void look() {
    Found best;
    u64 rec[3];
    int count = 0;
    u32 headers = 0;
    u64 read = 0;
    if (!records(rec)) return;
    static std::vector<u64> buf(kChunk / 8);
    u64 budget = 1ull << 30;
    for (u64 space : g_spaces) {
        const u64 p = q(space);
        MEMORY_BASIC_INFORMATION m;
        if (!p || !VirtualQuery((void*)p, &m, sizeof m)) continue;
        void* const whole = m.AllocationBase;
        for (u64 at = (u64)whole; VirtualQuery((void*)at, &m, sizeof m) && m.AllocationBase == whole && budget; at += m.RegionSize) {
            if (m.State != MEM_COMMIT || !(m.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE))) continue;
            for (u64 o = 0; o < m.RegionSize && budget; o += kChunk) {
                if (g_stop) return;
                const size_t n = (size_t)std::min<u64>({kChunk, m.RegionSize - o, budget});
                budget -= n;
                read += n;
                if (memRead((const void*)(at + o), buf.data(), n))
                    for (size_t i = 0; i < n / 8; i++) {
                        if ((buf[i] & kHeader) != rec[0]) continue;
                        headers++;
                        Found f;
                        f.runner = at + o + i * 8;
                        f.state = q(f.runner + 8);
                        for (int k = 0; k < 3; k++) f.rec[k] = rec[k];
                        if (header(f.state) != rec[1] || header(q(f.state + 0x10)) != rec[2]) continue;
                        count++;
                        f.nodes = (int)d(q(f.state + kActive) + 0x18);
                        if (f.nodes > best.nodes) best = f;  // more than one can run; the story is the big one
                    }
                Sleep(1);  // never in the game's way
            }
        }
    }
    g_count = count;
    g_headers = headers;
    g_mb = (u32)(read >> 20);
    if (!best.runner) return;
    AcquireSRWLockExclusive(&g_lock);
    g_found = best;
    ReleaseSRWLockExclusive(&g_lock);
}
DWORD WINAPI work(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    while (!g_stop) {
        const ULONGLONG t = GetTickCount64();
        look();
        g_ms = (int)(GetTickCount64() - t);
        g_scans++;
        AcquireSRWLockShared(&g_lock);
        const Found f = g_found;
        ReleaseSRWLockShared(&g_lock);
        WaitForSingleObject(g_wake, valid(f) ? 30000 : 2000);
    }
    return 0;
}
bool heaps() {
    size_t size = 0;
    const u64 base = (u64)getGameImage(&size);
    uint8_t b[43];
    if (!base || size < kHeapCode + sizeof b || !memRead((const void*)(base + kHeapCode), b, sizeof b)) return false;
    if (memcmp(b, "\x48\x8B\x05", 3) || memcmp(b + 7, "\x48\x89\x1E\x48\x8D\x88\xFF\xFF\x1F\x00", 10) || memcmp(b + 36, "\x48\x2B\x35", 3)) return false;
    int young, old;
    memcpy(&young, b + 3, 4);
    memcpy(&old, b + 39, 4);
    g_spaces[0] = base + kHeapCode + 43 + (long long)old;
    g_spaces[1] = base + kHeapCode + 7 + (long long)young;
    return true;
}
}  // namespace
void StoryClock::start() {
    if (g_thread) return;
    if (!heaps()) { log_.info("clock: the script heaps are not where expected; using ViceHook's slower answer"); return; }
    g_stop = false;
    nativeWatch(0xA57D0A7C46C570F5ull, flagged);  // SET_MISSION_FLAG: a reason to look when only the slow way works
    g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_thread = CreateThread(nullptr, 0, work, nullptr, 0, nullptr);
    log_.info("clock: looking for the story on a thread of its own: %s", g_thread ? "yes" : "no");
}
void StoryClock::stop() {
    if (!g_thread) return;
    g_stop = true;
    SetEvent(g_wake);
    WaitForSingleObject(g_thread, INFINITE);  // it looks at g_stop every few milliseconds
    CloseHandle(g_thread);
    CloseHandle(g_wake);
    g_thread = g_wake = nullptr;
}
void StoryClock::lookAgain() { if (g_thread) SetEvent(g_wake); }
Story StoryClock::now() {
    AcquireSRWLockShared(&g_lock);
    const Found f = g_found;
    ReleaseSRWLockShared(&g_lock);
    uint8_t ticking = 0;
    if (!valid(f) || !memRead((const void*)(f.runner + kTicking), &ticking, 1)) return Story::Unknown;
    if (!found_) {
        found_ = told_ = true;
        log_.info("clock: story found, %d active nodes, 1 of %d, the search took %d ms beside the game", f.nodes, g_count.load(), g_ms.load());
    }
    return ticking ? Story::Free : Story::Held;
}
Story StoryClock::read(unsigned long long t) {
    if (at_ && t < at_ + 100) return last_;
    at_ = t;
    Story s = now();
    if (s == Story::Unknown && t >= programAt_) {
        programAt_ = t + 1000;
        const u64 before = g_program;
        findProgram();
        if (g_program != before) { log_.info("clock: story program at %llx", g_program.load()); lookAgain(); }
    }
    if (s == Story::Unknown && (!g_thread || g_scans > 8) && (t >= slowAt_ || (g_flag && t >= slowAt_ - 115000))) {
        // Cannot be found: the slow way, which freezes the game for a moment. Every two minutes, or when a mission starts or ends.
        slowAt_ = t + 120000;
        g_flag = false;
        VhFlow f{};
        if (getFlowState(&f)) s = f.ticking ? Story::Free : Story::Held;
        if (!told_) { told_ = true; log_.info("clock: story not found by us (program %llx, heaps %llx %llx, %u MB read, %u headers, %d searches, %d ms); asking ViceHook now and then",
                                                   g_program.load(), g_thread ? q(g_spaces[0]) : 0, g_thread ? q(g_spaces[1]) : 0, g_mb.load(), g_headers.load(), g_scans.load(), g_ms.load()); }
    }
    if (s != Story::Unknown) { seenAt_ = t; last_ = s; }
    else {
        if (last_ != Story::Unknown) lookAgain();  // moved by the script heap's clean-up: found again within a second or two
        if (t > seenAt_ + (slowAt_ > t ? 125000 : 5000)) last_ = Story::Unknown;
    }
    return last_;
}
}
