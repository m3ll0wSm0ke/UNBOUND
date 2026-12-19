// Offline tests of the modules that need no game. Argument: an empty scratch folder.
#include "../unbound/config.h"
#include "../unbound/files.h"
#include "../unbound/log.h"
#include "../unbound/state.h"
#include <cstdio>
using namespace unbound;
static int g_fail, g_run;
#define CHECK(x) do { g_run++; if (!(x)) { g_fail++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static std::string slurp(const std::wstring& p) { std::string s; readFile(p, s); return s; }
int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 2;
    const std::wstring d = argv[1];
    CHECK(crc32("123456789") == 0xCBF43926u);
    {   // config
        Config c; std::vector<std::string> w;
        c.parse("\xEF\xBB\xBF[UNBOUND]\r\nENABLED = off\r\ndebug_logging=banana\r\nfuture_thing=7\r\n", w);
        CHECK(!c.enabled); CHECK(!c.debugLogging); CHECK(w.size() == 1); CHECK(c.unknown.size() == 1);
        c.diagnosticMode = true;
        Config e; w.clear(); e.parse(c.write(), w);
        CHECK(!e.enabled && e.diagnosticMode && w.empty() && e.unknown == c.unknown);
        CHECK(e.companionMode == 1 && e.weaponZones && e.storyKillable && e.storyRecovery);  // everything on from the start
        CHECK(e.hospitalMinutes == 3); e.hospitalMinutes = 10; { Config h; h.parse(e.write(), w); CHECK(h.hospitalMinutes == 10); h.parse("hospital_minutes=0", w); CHECK(h.hospitalMinutes == 3 && w.size() == 1); w.clear(); }
        e.companionMode = 0; e.weaponZones = e.engineLevel = false; Config o; CHECK(o.engineLevel); o.parse(e.write(), w); CHECK(!o.companionMode && !o.weaponZones && !o.engineLevel && w.empty());
        o.parse("companion_mode=9", w); CHECK(o.companionMode == 1 && w.size() == 1);
        e.reset(); CHECK(e.enabled && !e.diagnosticMode && e.unknown.size() == 1);
    }
    const std::wstring p = d + L"\\state.dat";
    {   // round trip
        StateStore s(p); CHECK(!s.save());  // not before load
        CHECK(s.load() == LoadResult::Empty); CHECK(s.touch(0) == nullptr);
        CharacterRecord* r = s.touch(0xDEADBEEF); CHECK(r != nullptr);
        r->flags = kKilled | kAttacked; r->deaths = 1; r->changedUtc = 1797600000; CHECK(s.save());
        r->deaths = 2; CHECK(s.touch(0xDEADBEEF) == r); CHECK(s.size() == 1); CHECK(s.save());
        StateStore t(p); CHECK(t.load() == LoadResult::Loaded);
        const CharacterRecord* q = t.find(0xDEADBEEF);
        CHECK(q && q->deaths == 2 && q->flags == 3 && q->changedUtc == 1797600000);
    }
    {   // damaged main file: the backup is used, the damaged file kept
        std::string x = slurp(p); x[x.size() / 2] ^= 1; CHECK(writeFileSafe(p, x, 0));
        StateStore s(p); CHECK(s.load() == LoadResult::RecoveredFromBackup);
        CHECK(s.find(0xDEADBEEF) && s.find(0xDEADBEEF)->deaths == 1); CHECK(slurp(p + L".corrupt") == x); CHECK(s.save());
    }
    {   // every truncation is noticed
        const std::string full = slurp(p); std::map<uint32_t, CharacterRecord> m; int bad = 0;
        for (size_t i = 0; i + 1 < full.size(); i++) if (StateStore::decode(full.substr(0, i), m) == LoadResult::Loaded) bad++;
        CHECK(bad == 0);
    }
    {   // a newer version's file is never replaced
        const std::string x = "UNBOUND-STATE 99\nwhatever\n"; CHECK(writeFileSafe(p, x, 0));
        StateStore s(p); CHECK(s.load() == LoadResult::NewerVersion); CHECK(!s.save()); CHECK(slurp(p) == x);
    }
    {   // a locked file is neither read as empty nor replaced
        HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        StateStore s(p); CHECK(s.load() == LoadResult::ReadError); CHECK(!s.save()); CloseHandle(h);
    }
    {   // all damaged: starts empty and says so; backups stay bounded
        for (const wchar_t* e : {L"", L".bak1", L".bak2", L".bak3"}) CHECK(writeFileSafe(p + e, "junk", 0));
        StateStore s(p); CHECK(s.load() == LoadResult::Corrupt); CHECK(s.size() == 0);
        for (uint32_t i = 1; i <= StateStore::kMaxRecords; i++) s.touch(i);
        CHECK(s.touch(99999) == nullptr); CHECK(s.touch(5) != nullptr);
        for (int i = 0; i < 6; i++) CHECK(s.save());
        std::string t; CHECK(readFile(p + L".bak4", t) == ReadResult::Missing); CHECK(readFile(p + L".tmp", t) == ReadResult::Missing);
        StateStore u(p); CHECK(u.load() == LoadResult::Loaded && u.size() == StateStore::kMaxRecords);
    }
    {   // log
        Logger l; CHECK(l.open(d)); l.info("one"); l.debug("hidden"); l.debugOn = true; l.debug("shown"); l.close();
        const std::string t = slurp(d + L"\\unbound.log");
        CHECK(t.find("one") != std::string::npos && t.find("hidden") == std::string::npos && t.find("shown") != std::string::npos);
        CHECK(l.open(d)); l.close(); CHECK(slurp(d + L"\\unbound.prev.log") == t);
    }
    printf("%d checks, %d failed\n", g_run, g_fail);
    return g_fail ? 1 : 0;
}
