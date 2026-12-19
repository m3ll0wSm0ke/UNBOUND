// UNBOUND, a mod by m3ll0w. GPL-3.0-or-later; see LICENSE.
// UNBOUNDCore: start-up, compatibility gate, settings, log, state file, menu page, and the companion unlock on trial
// (milestone 3).
#include "main.h"
#include "clock.h"
#include "companion.h"
#include "config.h"
#include "cover.h"
#include "engine.h"
#include "files.h"
#include "hospital.h"
#include "log.h"
#include "places.h"
#include "state.h"
#include "inspector.h"
#include "story.h"
#include "weapons.h"
#include <memory>
using namespace unbound;
static constexpr const char* kVersion = "0.6.10-dev";
static constexpr uint32_t kGameBuild = 1794606036;  // Xbox Series 1.0.2.1
static constexpr uint32_t kMinHook = 0x001100;      // 0.17.0 (0xMMmmpp)
static HMODULE g_module;
static std::wstring g_dir;
static Config g_config;
static bool g_configWritable = true;
static Logger g_log;
static std::unique_ptr<StateStore> g_state;
static int g_page, g_freedom, g_companionItem = -1;
static struct { const char* label; bool Config::*field; int page = 0, item = -1; } g_toggles[] = {
    {"Enable UNBOUND", &Config::enabled}, {"Debug logging", &Config::debugLogging}, {"Diagnostic mode", &Config::diagnosticMode},
    {"Keep my weapons in restricted places", &Config::weaponZones}, {"Allow firing there", &Config::weaponFiring},
    {"Allow melee there", &Config::weaponMelee}, {"Log weapon blocks", &Config::weaponLog},
    {"Protected story characters can die", &Config::storyKillable},
    {"Bring back someone I killed when a mission asks for them", &Config::storyRecovery},
    {"Engine level (after a restart)", &Config::engineLevel}, {"Partner goes to hospital instead of WASTED", &Config::partnerCover},
    {"Run and sprint there", &Config::placeMovement}, {"People there notice and can be killed", &Config::placePeople},
    {"An ambulance fetches your partner", &Config::ambulance}};

static CompanionUnlock g_companion(g_log);
static WeaponFreedom g_weapons(g_log);
static EngineFreedom g_engine(g_log);
static StoryFreedom g_story(g_log, g_state);
static Inspector g_inspector(g_log);
static std::vector<Act> g_acts;  // asked for in the menu, done by the script below: a copy has to wait for the game
static StoryClock g_clock(g_log);
static PartnerCover g_cover(g_log);
static PartnerHospital g_hospital(g_log);
static PlaceFreedom g_places(g_log);
static int g_hospitalItem = -1;
static constexpr int kMinutes[] = {1, 3, 5, 10};
static int minutesIndex() {
    for (int i = 3; i > 0; i--) if (g_config.hospitalMinutes >= kMinutes[i]) return i;
    return 0;
}
static void onHurt(int, int, int, void*) { g_companion.hurt(); }
static void onUnload() { g_clock.stop(); g_hospital.leave("unload"); g_engine.body({}, {}); g_cover.restore("unload"); g_companion.restore("unload"); g_weapons.restore("unload"); g_places.restore("unload"); g_story.restore("unload"); g_inspector.restore(); g_engine.restore("unload"); }
static void onAct(int, int, int, void* ctx) { if (g_acts.size() < 8) g_acts.push_back((Act)(intptr_t)ctx); }
static void onReport(int, int, int, void*) { g_weapons.report(); g_engine.report(); showNotification("UNBOUND: weapon report written to the log"); }

static void saveConfig() {
    if (!g_configWritable || !writeFileSafe(g_dir + L"\\UNBOUND.ini", g_config.write(), 1)) {
        g_log.info("settings could not be saved");
        showNotification("UNBOUND: settings could not be saved");
    }
}
static void applyConfig() {
    g_log.debugOn = g_config.debugLogging;
    for (const auto& t : g_toggles) if (t.item >= 0) menuItemSet(t.page, t.item, g_config.*t.field);
    if (g_companionItem >= 0) menuItemSet(g_freedom, g_companionItem, g_config.companionMode);
    if (g_hospitalItem >= 0) menuItemSet(g_freedom, g_hospitalItem, minutesIndex());
}
static void onToggle(int, int, int value, void* ctx) {
    const int i = (int)(intptr_t)ctx;
    g_config.*g_toggles[i].field = value != 0;
    g_log.debugOn = g_config.debugLogging;
    g_log.info("setting %d = %d", i, value);
    saveConfig();
}
static void onLevel(int, int, int value, void*) {
    g_config.companionMode = value;
    saveConfig();
    g_log.info("companion unlock mode %d", value);
}
static void onMinutes(int, int, int value, void*) {
    g_config.hospitalMinutes = kMinutes[value < 0 || value > 3 ? 1 : value];
    saveConfig();
}
static void onResetConfig(int, int, int, void*) {
    g_config.reset();
    applyConfig();
    saveConfig();
    g_log.info("settings reset");
    showNotification("UNBOUND: settings reset");
}
static int add(int page, int kind, const char* label, VhMenuCallback cb = nullptr, int value = 0, int ctx = 0) {
    VhMenuItem it{sizeof(VhMenuItem)};
    it.kind = kind;
    it.label = label;
    it.value = value;
    it.callback = cb;
    it.ctx = (void*)(intptr_t)ctx;
    return menuItemAdd(page, &it);
}
static int subPage(const char* title) {
    const int p = menuPageAdd(g_module, title);
    VhMenuItem it{sizeof(VhMenuItem)};
    it.kind = VH_ITEM_LINK;
    it.label = title;
    it.link = p;
    menuItemAdd(g_page, &it);
    return p;
}
static void addToggles(int page, int from, int to) {
    for (int i = from; i <= to; i++) {
        g_toggles[i].page = page;
        g_toggles[i].item = add(page, VH_ITEM_TOGGLE, g_toggles[i].label, onToggle, g_config.*g_toggles[i].field, i);
    }
}
// CompatibilityManager. The reason UNBOUND stays off, or "".
static std::string incompatible() {
    if (getGameVersion() != kGameBuild) return "this game build is not supported (needs 1.0.2.1)";
    if (getHookVersion() < kMinHook) return "ViceHook 0.17.0 or newer is needed";
    for (const char* f : {"getFlowState", "nativeWatch"})
        if (getHookFeature(f) != 1) return std::string("ViceHook's ") + f + " does not work here";
    return "";
}
static void scriptMain() {
    wchar_t path[MAX_PATH * 4];
    const DWORD n = GetModuleFileNameW(g_module, path, MAX_PATH * 4);
    g_dir.assign(path, n);
    g_dir = g_dir.substr(0, g_dir.find_last_of(L'\\')) + L"\\UNBOUND";
    CreateDirectoryW(g_dir.c_str(), nullptr);
    CreateDirectoryW((g_dir + L"\\logs").c_str(), nullptr);
    g_log.open(g_dir + L"\\logs");
    char build[64] = "", hook[96] = "", layer[96] = "";
    getGameBuildName(build, sizeof build);
    getHookBuild(hook, sizeof hook);
    getLayerName(layer, sizeof layer);
    g_log.info("UNBOUND %s, game %u (%s), ViceHook %s, layer %s", kVersion, getGameVersion(), build, hook, layer);
    WAIT(1000);  // feature answers are 0 until ViceHook has searched the game
    const std::string why = incompatible();
    if (!why.empty()) {
        g_log.info("switched off: %s", why.c_str());
        showNotification(("UNBOUND is off: " + why).c_str());
        for (;;) WAIT(1000);
    }
    g_companion.start();
    g_weapons.start();
    g_story.start();
    g_clock.start();
    std::string text;
    const ReadResult r = readFile(g_dir + L"\\UNBOUND.ini", text);
    g_configWritable = r != ReadResult::Error;
    std::vector<std::string> warnings;
    if (r == ReadResult::Ok) g_config.parse(text, warnings);
    for (const auto& w : warnings) g_log.info("UNBOUND.ini: %s", w.c_str());
    if (r == ReadResult::Missing) saveConfig();
    if (g_config.engineLevel) g_engine.start(g_module);
    else g_log.info("engine: switched off in the settings; script level only");
    if (g_engine.active()) g_places.start(g_module);
    if (g_engine.active()) g_cover.start(g_module);  // the same proof that the addresses fit
    g_state = std::make_unique<StateStore>(g_dir + L"\\state.dat");
    static const char* const kNames[] = {"empty", "loaded", "recovered from a backup", "damaged: starting empty",
                                         "from a newer UNBOUND: left alone", "could not be read: left alone"};
    const LoadResult s = g_state->load();
    g_log.info("state file: %s, %zu characters", kNames[(int)s], g_state->size());
    g_page = menuPageAdd(g_module, "UNBOUND");
    addToggles(g_page, 0, 2);
    addToggles(g_page, 9, 9);
    add(g_page, VH_ITEM_ACTION, "Reset configuration", onResetConfig);
    const int freedom = subPage("UNBOUND: NPC freedom"), weapons = subPage("UNBOUND: Weapons"), people = subPage("UNBOUND: NPC inspector");
    addToggles(weapons, 3, 5);
    addToggles(weapons, 11, 12);
    addToggles(weapons, 6, 6);
    add(weapons, VH_ITEM_ACTION, "Report: why can't I use a weapon here?", onReport);
    addToggles(freedom, 7, 8);
    addToggles(freedom, 10, 10);
    addToggles(freedom, 13, 13);
    static constexpr struct { Act act; const char* label; } kActs[] = {
        {Act::SelectAimed, "Choose whom I aimed at"}, {Act::SelectNearest, "Choose the nearest person"}, {Act::Inspect, "Inspect"},
        {Act::Freeze, "Freeze"}, {Act::Unfreeze, "Unfreeze"}, {Act::Killable, "Lift their protection"}, {Act::Flee, "Flee from me"},
        {Act::AttackMe, "Attack me"}, {Act::HandsUp, "Hands up"}, {Act::Calm, "Back to normal"}, {Act::Clone, "Make a copy"},
        {Act::RemoveClones, "Remove my copies"}};
    for (const auto& a : kActs) add(people, VH_ITEM_ACTION, a.label, onAct, 0, (int)a.act);
    VhMenuItem it{sizeof(VhMenuItem)};
    it.kind = VH_ITEM_CHOICE;
    it.label = "Attack your partner (Jason or Lucia)";
    it.value = g_config.companionMode;
    it.options = "Off\nStandard\nMaximum";
    it.callback = onLevel;
    g_companionItem = menuItemAdd(g_freedom = freedom, &it);
    it.label = "Time in hospital";
    it.value = minutesIndex();
    it.options = "1 minute\n3 minutes\n5 minutes\n10 minutes";
    it.callback = onMinutes;
    g_hospitalItem = menuItemAdd(freedom, &it);
    add(freedom, VH_ITEM_ACTION, "TEST: take 10 health from your companion", onHurt);
    unloadHandlerRegister(g_module, onUnload);
    applyConfig();
    g_log.info("ready");
    showNotification("UNBOUND 0.6.10-dev loaded");
    bool wasFree = false;
    Story story_ = Story::Unknown;
    Entity player;
    for (ULONGLONG workAt = 0, storyAt = 0;;) {
        const ULONGLONG now = GetTickCount64();
        // Not during a mission or a loading screen: the story stops ticking then. Unknown counts as a mission.
        const Story st = g_clock.read(now);
        if (st != story_) g_log.info("story %s", st == Story::Free ? "ticks: free roam" : st == Story::Held ? "is held: mission or loading" : "unknown: waiting");
        story_ = st;
        const Entity me = PLAYER::PLAYER_PED_ID();
        if (!(me == player)) { player = me; g_clock.lookAgain(); }
        const bool freeRoam = g_config.enabled && st == Story::Free;
        // With the engine's help, Standard leaves the partner in the player's group, so they can keep following.
        const bool cover = freeRoam && g_config.partnerCover && g_config.companionMode != kOff && g_engine.active();
        if (!cover) g_hospital.leave(freeRoam ? "switched off" : "mission, loading or off");
        if (PartnerCover::swapAsked()) g_hospital.swapBegan(now);
        g_hospital.sendAmbulance(g_config.ambulance);
        g_hospital.frame();
        const bool away = g_hospital.away();  // protected again while they are down
        PartnerCover::noSwap(away);
        const int mode = freeRoam && !away ? g_config.companionMode : kOff;
        const int level = g_engine.active() && mode == kStandard ? kOff : mode;
        const bool story = freeRoam && g_config.storyKillable;
        if (!freeRoam && wasFree) {  // the script level first: the engine level remembers what it puts back
            g_companion.update(kOff);
            g_story.update(false, {});
            g_cover.leave(g_config.enabled && st == Story::Held && g_config.storyRecovery && g_config.partnerCover);
        }
        wasFree = freeRoam;
        g_cover.frame(cover);
        g_engine.set({freeRoam && g_config.weaponZones, g_config.weaponFiring, g_config.weaponMelee, mode != kOff, story, cover, g_config.placePeople});
        if (now >= workAt) {
            workAt = now + 250;
            g_companion.update(level);
            g_engine.tick(now);
            g_cover.tick(cover);
            g_hospital.tick(cover, g_cover.partner(), g_cover.character(), EngineFreedom::partnerHits(), g_config.hospitalMinutes, now);
        }
        g_engine.body(g_hospital.body(), PLAYER::PLAYER_PED_ID());
        if (level) g_companion.observe();
        g_weapons.update({g_config.weaponZones, g_config.weaponFiring, g_config.weaponMelee, g_config.weaponLog}, freeRoam, now);
        std::vector<Entity> made = g_inspector.clones();  // people of ours, to be left alone
        g_hospital.ours(made);
        const bool places = freeRoam && g_config.weaponZones && g_engine.active();
        g_places.update({places && g_config.placeMovement, places && g_config.placePeople, story}, made, now);
        if (now >= storyAt) {
            storyAt = now + 1000;
            g_story.recover(g_config.enabled && g_config.storyRecovery && st == Story::Held);
            g_story.update(story, made);
        }
        if (g_config.enabled) {
            g_inspector.track(now);
            const std::vector<Act> acts = std::move(g_acts);
            g_acts.clear();
            for (Act a : acts) g_inspector.run(a, now, freeRoam);
        }
        WAIT(0);
    }
}
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_module = module; scriptRegister(module, scriptMain); }
    else if (reason == DLL_PROCESS_DETACH) scriptUnregister(module);
    return TRUE;
}
