// Ambulance: drives up for someone who lies dead or knocked out, two medics tend to them, and they leave with it.
// The body itself is put away by the caller once taken() says so. Whatever goes wrong (no road, stuck, a medic attacked),
// the crew is let go and the caller falls back on its own way. Script thread only.
#pragma once
#include "natives.h"
#include "log.h"
#include <vector>
namespace unbound {
class Ambulance {
public:
    explicit Ambulance(Logger& log) : log_(log) {}
    void call(const Entity& body, unsigned long long now, bool carry = false);  // it sets off a little later; CARRY: a dead body, carried to it
    void tick(unsigned long long now);                      // a few times a second; may wait some frames
    bool working() const { return step_ > Idle && step_ < Boarding; }  // the body is still theirs to fetch
    bool taken() { const bool t = taken_; taken_ = false; return t; }  // once
    void remove(const char* why);                           // all of it gone at once
    void crew(std::vector<Entity>& out) const { for (const Entity& m : medics_) if (m.valid()) out.push_back(m); }
private:
    enum Step { Idle, Called, Driving, Walking, Tending, Carrying, Loading, Boarding, Leaving };
    void go(Step s, unsigned long long now);
    struct Road { Vector3 at; float heading = 0; };
    void remember(unsigned long long now);  // roads passed by: the game does not always find one later
    bool start(bool late);
    void stretcher();             // made and pushed by the second medic
    void aboard(float y);         // the stretcher on the floor of the ambulance, Y along it
    void walk(int k);             // medic K to the next point of their way round the ambulance
    void putDown();               // the body, if it is being carried
    void drive();                 // to the nearest hospital
    void letGo(const char* why);  // they become ordinary people again
    bool hurt() const;
    Logger& log_;
    std::vector<Road> roads_;
    unsigned long long lookAt_ = 0;
    Entity body_, car_, medics_[2], bed_;
    std::vector<Vector3> path_[2];  // points beside and behind the ambulance, seen from it
    size_t leg_[2] = {};
    unsigned long long legAt_[2] = {};
    float bedLow_ = 0, bedTop_ = 0.9f, bedTurn_ = 0;
    Vector3 stop_;
    int health_[2] = {};
    bool walking_ = false, taken_ = false, carry_ = false, held_ = false;
    float first_ = 0;  // how far it was from its stop at the start
    Step step_ = Idle;
    unsigned long long at_ = 0, next_ = 0;  // when this step began; the next try to find a road
};
}
