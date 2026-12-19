// ConfigurationManager: UNBOUND.ini. Only settings whose feature exists are listed; each milestone adds its own.
#pragma once
#include <string>
#include <vector>
namespace unbound {
struct Config {
    bool enabled = true;
    bool debugLogging = false;
    bool diagnosticMode = false;
    bool weaponZones = true, weaponFiring = true, weaponMelee = true;
    bool weaponLog = true;   // while in development
    bool storyKillable = true, storyRecovery = true;
    bool partnerCover = true;
    bool placeMovement = true, placePeople = true, ambulance = true;
    bool engineLevel = true;  // read at start-up only
    int companionMode = 1;  // 0 off, 1 standard, 2 maximum
    int hospitalMinutes = 3;  // 1 to 60
    std::vector<std::string> unknown;  // lines this version does not know (a newer version's): kept as they are
    void reset() { auto u = std::move(unknown); *this = Config{}; unknown = std::move(u); }
    // Bad values keep the default and are described in WARNINGS.
    void parse(const std::string& text, std::vector<std::string>& warnings);
    std::string write() const;
};
}
