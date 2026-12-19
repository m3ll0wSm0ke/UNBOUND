#include "config.h"
#include <algorithm>
#include <cctype>
#include <sstream>
namespace unbound {
static const struct { const char* key; bool Config::*field; } kKeys[] = {
    {"enabled", &Config::enabled}, {"debug_logging", &Config::debugLogging}, {"diagnostic_mode", &Config::diagnosticMode},
    {"weapon_zones", &Config::weaponZones}, {"weapon_zones_firing", &Config::weaponFiring}, {"weapon_zones_melee", &Config::weaponMelee},
    {"weapon_log", &Config::weaponLog}, {"story_killable", &Config::storyKillable}, {"story_recovery", &Config::storyRecovery},
    {"engine_level", &Config::engineLevel}, {"partner_no_wasted", &Config::partnerCover},
    {"place_movement", &Config::placeMovement}, {"place_people", &Config::placePeople}, {"ambulance", &Config::ambulance}};
static std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}
void Config::parse(const std::string& text, std::vector<std::string>& warnings) {
    reset();
    unknown.clear();
    std::istringstream in(text.rfind("\xEF\xBB\xBF", 0) == 0 ? text.substr(3) : text);
    for (std::string raw; std::getline(in, raw);) {
        const std::string line = trim(raw);
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') continue;
        const size_t eq = line.find('=');
        const std::string key = lower(trim(line.substr(0, eq)));
        const auto k = std::find_if(std::begin(kKeys), std::end(kKeys), [&](const auto& e) { return key == e.key; });
        if (eq != std::string::npos && key == "companion_mode") {
            const std::string v = trim(line.substr(eq + 1));
            if (v == "0" || v == "1" || v == "2") companionMode = v[0] - '0';
            else warnings.push_back("bad value for " + key + ": \"" + v + "\" (the default is used)");
            continue;
        }
        if (eq != std::string::npos && key == "hospital_minutes") {
            const std::string v = trim(line.substr(eq + 1));
            const bool number = !v.empty() && v.size() < 3 && v.find_first_not_of("0123456789") == std::string::npos;
            if (number && std::stoi(v) >= 1 && std::stoi(v) <= 60) hospitalMinutes = std::stoi(v);
            else warnings.push_back("bad value for " + key + ": \"" + v + "\" (the default is used)");
            continue;
        }
        if (eq == std::string::npos || k == std::end(kKeys)) {
            if (unknown.size() < 200) unknown.push_back(line);
            continue;
        }
        const std::string v = lower(trim(line.substr(eq + 1)));
        if (v == "1" || v == "true" || v == "on" || v == "yes") this->*k->field = true;
        else if (v == "0" || v == "false" || v == "off" || v == "no") this->*k->field = false;
        else warnings.push_back("bad value for " + key + ": \"" + v + "\" (the default is used)");
    }
}
std::string Config::write() const {
    std::string s = "; UNBOUND settings. 1 = on, 0 = off. Also in game: ViceMenu > Plugins > UNBOUND\r\n[UNBOUND]\r\n";
    for (const auto& k : kKeys) s += std::string(k.key) + "=" + (this->*k.field ? "1" : "0") + "\r\n";
    s += "; 0 = off, 1 = standard, 2 = maximum\r\ncompanion_mode=" + std::to_string(companionMode) + "\r\n";
    s += "; how long a knocked out partner stays in hospital, 1 to 60\r\nhospital_minutes=" + std::to_string(hospitalMinutes) + "\r\n";
    for (const auto& u : unknown) s += u + "\r\n";
    return s;
}
}
