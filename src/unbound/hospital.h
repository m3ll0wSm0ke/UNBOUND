// PartnerHospital: when the other lead is killed, a double in their clothes dies in their place and takes all the gore,
// so the story never sees a death and the lead keeps their limbs. The lead is hidden, and cannot be swapped to until they
// have healed. Without a double (in a vehicle, or the game refuses it) the lead is knocked out instead.
// An ambulance comes for whoever lies there. If a swap gets through all the same, control is handed back.
// Nothing is kept in the save, and everything is undone at once when a
// mission starts, the game loads, the setting is switched off, or the player becomes the partner. Script thread only.
#pragma once
#include "natives.h"
#include "log.h"
#include "ambulance.h"
#include <vector>
namespace unbound {
class PartnerHospital {
public:
    explicit PartnerHospital(Logger& log) : log_(log), ambulance_(log) {}
    void frame();  // every frame: the swap controls stay off during the stay
    // A few times a second. PARTNER may be invalid (not around). HITS: the player's hits on them so far.
    void tick(bool on, const Entity& partner, uint32_t character, unsigned hits, int minutes, unsigned long long now);
    void leave(const char* why, bool all = true);  // healed and back at once. ALL: the ambulance vanishes too
    void sendAmbulance(bool on) { wanted_ = on; }
    void swapBegan(unsigned long long now);  // the game is swapping although we refused
    void ours(std::vector<Entity>& out) const { if (double_.valid()) out.push_back(double_); ambulance_.crew(out); }
    bool away() const { return until_ != 0; }
    Entity body() const { return shown_ ? double_ : Entity{}; }  // the double, once it lies there dead
private:
    void hide(const Entity& ped);
    void show();
    void mute(const Entity& ped);  // the lead is alive and only hidden, and would go on talking
    void unmute();
    void quiet(const Entity& ped);  // cuts off what is being said
    void heal(const Entity& ped);
    void make(const Entity& ped, unsigned long long now);  // waits a few frames
    void dropBody();
    bool dieAsDouble(const Entity& ped);
    void handBack(const Entity& other, unsigned long long now);
    void noteBlow(const Entity& ped, unsigned long long now);  // where the player's shot went in
    void strike();  // the same shots into the double, so that the same parts come off
    void say(const char* text, unsigned long long now);
    Logger& log_;
    Ambulance ambulance_;
    struct Blow { int bone; uint32_t weapon; unsigned long long at; };
    std::vector<Blow> blows_;
    int blowWait_ = 0, tries_ = 0;
    bool wanted_ = true;
    unsigned long long backAt_ = 0, tryAt_ = 0, swapAt_ = 0;  // backAt_: the player is the partner since
    Entity ped_, hidden_, double_, muted_;
    bool hadSpeech_ = false, hadScripted_ = false, hadPain_ = false, cut_ = false;  // off already before we muted them
    uint32_t character_ = 0;
    unsigned long long until_ = 0, downAt_ = 0, hitAt_ = 0, makeAt_ = 0;
    unsigned hits_ = 0, seen_ = 0;
    int hp_ = -1;
    bool checked_ = false, gone_ = false, shown_ = false;  // shown: the double lies there dead
};
}
