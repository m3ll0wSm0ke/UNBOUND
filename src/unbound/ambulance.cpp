#include "ambulance.h"
#include <algorithm>
#include <cmath>
namespace unbound {
namespace {
constexpr uint64_t kCar = 0x3B0670BEA7102573ull;  // "ambulance"
constexpr uint64_t kMedic[2] = {0x903978ED51A7B94Aull, 0x6134999300302880ull};  // s_m_x_aa_emt_00, s_f_x_aa_emt_00
constexpr Hash kRush = 786468;  // goes round traffic and through red lights: GTA V's number, used in this game by Kerosene
// Hospitals by map position, from "GTA VI Landmarks Data" (CC BY 4.0, gtadb.org); approximate, the road nearby is used.
constexpr float kHospitals[][2] = {{-2958.1f, 4498.4f}, {-1418.f, 2873.2f}, {-6876.5f, -123.4f}, {-2004.1f, -5189.8f}, {1036.6f, 2105.6f}, {-1176.5f, 1070.5f}};
bool yes(BOOL b) { return (b & 0xFF) != 0; }
bool exists(const Entity& e) { return e.valid() && yes(ENTITY::DOES_ENTITY_EXIST(e)); }
Vector3 where(const Entity& e) { return ENTITY::GET_ENTITY_COORDS(e, FALSE); }
float apart(const Vector3& a, const Vector3& b) { const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return std::sqrt(x * x + y * y + z * z); }
bool road(const Vector3& from, Vector3* at, float* heading, int kind = 1) {
    alignas(16) float p[8] = {}, h[4] = {};
    if (!yes(PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(from, reinterpret_cast<Any>(p), reinterpret_cast<Any>(h), kind, 3.f, FALSE)))
        return kind == 1 && road(from, at, heading, 0);  // main roads first, then any
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]) || !std::isfinite(h[0])) return false;
    at->x = p[0]; at->y = p[1]; at->z = p[2];
    *heading = std::fabs(h[0]) > 6.3f ? h[0] * 0.0174533f : h[0];  // the game's headings are radians
    return true;
}
void erase(Entity& e, bool car) {
    if (exists(e)) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
        Entity ref = e;  // these take a reference's address and clear it
        if (car) VEHICLE::DELETE_VEHICLE(reinterpret_cast<Any>(&ref));
        else PED::DELETE_PED(reinterpret_cast<Any>(&ref));
    }
    e = Entity{};
}
}  // namespace
void Ambulance::go(Step s, unsigned long long now) {
    static const char* const kNames[] = {"done", "called", "on its way", "there, the medics walk", "the medics tend", "a medic carries the body", "the body is in the back", "loaded, getting in", "driving off"};
    step_ = s;
    at_ = now;
    log_.info("ambulance: %s", kNames[s]);
}
void Ambulance::call(const Entity& body, unsigned long long now, bool carry) {
    remove("called again");
    body_ = body;
    carry_ = carry;
    first_ = 0;
    next_ = now + 8000;
    go(Called, now);
}
void Ambulance::remember(unsigned long long now) {
    if (now < lookAt_) return;
    lookAt_ = now + 2000;
    Road r;
    if (!road(where(PLAYER::PLAYER_PED_ID()), &r.at, &r.heading)) return;
    for (const Road& o : roads_) if (apart(o.at, r.at) < 20.f) return;
    if (roads_.size() >= 64) roads_.erase(roads_.begin());
    roads_.push_back(r);
}
// Where it can start: a stretch of road out of sight, 50 to 250 metres away; else the farthest one in sight. LATE: if
// there is no road at all, the ground close by, where it then simply stands.
bool Ambulance::start(bool late) {
    const Vector3 b = where(body_), me = where(PLAYER::PLAYER_PED_ID());
    Vector3 spot;
    float h = 0, heading = 0, far_ = 0;
    int roads = 0, seen = 0;
    bool near_ = road(b, &stop_, &h) && apart(stop_, b) <= 150.f;
    for (const Road& r : roads_)
        if (apart(r.at, b) <= 150.f && (!near_ || apart(r.at, b) < apart(stop_, b))) { stop_ = r.at; near_ = true; }
    const float gap = near_ ? apart(stop_, b) : -1.f;
    bool found = false, parked = false;
    const int known = (int)roads_.size();
    for (int k = 0; k < 32 + known && near_ && !found; k++) {
            Vector3 p = b, at;
            if (k < 32) {
                const float r = k < 8 ? 120.f : k < 16 ? 80.f : k < 24 ? 160.f : 220.f;
                p.x += r * std::cos(k * 0.7854f);
                p.y += r * std::sin(k * 0.7854f);
                if (!road(p, &at, &h)) continue;
            } else { at = roads_[k - 32].at; h = roads_[k - 32].heading; }
            roads++;
            const float d = apart(at, b), mine = apart(at, me);
            if (d < 50.f || d > 250.f || mine < 50.f) continue;
            const bool visible = yes(CAM::IS_SPHERE_VISIBLE(at, 5.f));
            seen += visible;
            if (visible && mine <= far_) continue;
            spot = at;
            heading = h;
            far_ = mine;
            found = !visible;
        }
    if (far_ == 0 && late) {
        for (int i = 0; i < 24 && !found; i++) {
            const float r = 30.f + 8.f * (i / 8);
            Vector3 at = b;
            at.x += r * std::cos(i * 0.7854f);
            at.y += r * std::sin(i * 0.7854f);
            at.z += 4.f;
            alignas(16) float z[4] = {}, normal[4] = {};
            if (!yes(MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(at, reinterpret_cast<Any>(z), reinterpret_cast<Any>(normal)))) continue;
            if (!std::isfinite(z[0]) || std::fabs(z[0] - b.z) > 4.f) continue;
            at.z = z[0];
            const bool visible = yes(CAM::IS_SPHERE_VISIBLE(at, 5.f));
            if (visible && apart(at, me) <= far_) continue;
            spot = at;
            far_ = apart(at, me);
            found = !visible;
        }
        parked = far_ > 0;
    }
    log_.info("ambulance: road %.0f m from the body (-1: none), %d of 32 places and %d remembered ones tried, %d usable but in sight; start %.0f m from the player, parked %d",
              gap, roads, known, seen, far_, parked);
    if (far_ == 0) return false;
    if (parked) stop_ = spot;
    spot.z += 0.5f;
    if (!spawnVehicle(kCar, spot, heading, &car_) || !car_.valid()) {
        log_.info("ambulance: the game refused the vehicle");
        next_ += 5000;
        return false;
    }
    for (int k = 0; k < 2; k++) {
        Vector3 side = spot;
        side.x += 3.f + k;
        if (!spawnPed(kMedic[k], side, heading, &medics_[k]) || !medics_[k].valid()) { log_.info("ambulance: the game refused medic %d", k); return false; }
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(medics_[k], TRUE);  // they do their work and nothing else
        PED::SET_PED_INTO_VEHICLE(medics_[k], car_, k - 1);
        health_[k] = ENTITY::GET_ENTITY_HEALTH(medics_[k]);
    }
    VEHICLE::SET_VEHICLE_ENGINE_ON(car_, TRUE, TRUE, FALSE);
    VEHICLE::_0x1B9107B9A2DDFF65(car_, TRUE);  // the siren (ViceHook found it)
    if (!parked) TASK::TASK_VEHICLE_DRIVE_TO_COORD(medics_[0], car_, stop_, 20.f, 1, 0, (int)kRush, 6.f, -1.f);
    return true;
}
bool Ambulance::hurt() const {
    // The game changes the health of people by itself (100, 150), so a smaller number alone means nothing.
    if (!exists(car_) || yes(ENTITY::IS_ENTITY_DEAD(car_))) return true;
    for (int k = 0; k < 2; k++)
        if (!exists(medics_[k]) || yes(ENTITY::IS_ENTITY_DEAD(medics_[k])) || ENTITY::GET_ENTITY_HEALTH(medics_[k]) * 5 < health_[k] * 3) return true;
    return false;
}
void Ambulance::putDown() {
    if (held_ && exists(body_)) ENTITY::DETACH_ENTITY(body_, TRUE, TRUE);
    held_ = false;
}
void Ambulance::drive() {
    const Vector3 from = where(car_);
    Vector3 to = from, at;
    float best = 1e12f, h;
    for (const auto& k : kHospitals) {
        const float d = (k[0] - from.x) * (k[0] - from.x) + (k[1] - from.y) * (k[1] - from.y);
        if (d < best) { best = d; to.x = k[0]; to.y = k[1]; }
    }
    if (road(to, &at, &h) && std::hypot(at.x - to.x, at.y - to.y) < 300.f) {
        log_.info("ambulance: to the hospital, %.0f m", std::sqrt(best));
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(medics_[0], car_, at, 20.f, 1, 0, (int)kRush, 6.f, -1.f);
    } else TASK::TASK_VEHICLE_DRIVE_WANDER(medics_[0], car_, 20.f, kRush, FALSE);
}
void Ambulance::letGo(const char* why) {
    putDown();
    for (Entity& m : medics_) {
        if (exists(m)) {
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(m, FALSE);
            Entity ref = m;
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
        }
        m = Entity{};
    }
    if (exists(car_)) {
        Entity ref = car_;
        ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
    }
    car_ = body_ = Entity{};
    log_.info("ambulance: let go at step %d: %s", step_, why);
    step_ = Idle;
}
void Ambulance::remove(const char* why) {
    if (step_ != Idle) log_.info("ambulance: removed at step %d: %s", step_, why);
    putDown();
    for (Entity& m : medics_) erase(m, false);
    erase(car_, true);
    body_ = Entity{};
    taken_ = false;
    step_ = Idle;
}
void Ambulance::tick(unsigned long long now) {
    remember(now);
    if (step_ == Idle) return;
    const unsigned long long t = now - at_;
    if (working() && !exists(body_)) return letGo("no body");
    if (step_ == Called) {
        if (now < next_) return;
        next_ = now + 3000;
        if (start(t > 15000)) return go(Driving, now);
        if (car_.valid()) return remove("could not be made");
        if (t > 30000) letGo("no road out of sight, or no vehicle");
        return;
    }
    if (hurt()) {
        for (int k = 0; k < 2; k++) log_.info("ambulance: medic %d health %d, was %d", k, exists(medics_[k]) ? ENTITY::GET_ENTITY_HEALTH(medics_[k]) : -1, health_[k]);
        log_.info("ambulance: the vehicle is there %d, wrecked %d", exists(car_), exists(car_) && yes(ENTITY::IS_ENTITY_DEAD(car_)));
    }
    if (hurt()) return letGo("a medic or the ambulance was hit");
    const bool seen = yes(ENTITY::IS_ENTITY_ON_SCREEN(car_));
    const Vector3 car = where(car_);
    switch (step_) {
    case Driving: {
        const float left = apart(car, stop_);
        if (first_ == 0) first_ = left;
        if (left < 12.f || (left < 35.f && t > 5000 && ENTITY::GET_ENTITY_SPEED(car_) < 0.5f)) {
            VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(car_, TRUE);  // the lights stay on
            for (int d : {2, 3}) VEHICLE::SET_VEHICLE_DOOR_OPEN(car_, d, FALSE, FALSE);  // at the back
            for (const Entity& m : medics_) TASK::TASK_LEAVE_VEHICLE(m, car_, 0, Entity{}, 0, 0);
            walking_ = false;
            return go(Walking, now);
        }
        if (t > 90000) return letGo("never got there");
        if (t > 75000 || ((t > 45000 || (t > 10000 && left > first_ + 80.f)) && !seen && !yes(CAM::IS_SPHERE_VISIBLE(stop_, 5.f)))) {
            log_.info("ambulance: stuck %.0f m away, put on the spot", left);
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(car_, stop_, FALSE, FALSE, FALSE, 0.f);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car_, FALSE, 0, FALSE);
        }
        return;
    }
    case Walking: {
        bool out = true;
        float best = 1e9f;
        for (const Entity& m : medics_) {
            out = out && !yes(PED::IS_PED_IN_ANY_VEHICLE(m, FALSE, FALSE, FALSE));
            best = std::min(best, apart(where(m), where(body_)));
        }
        if (!walking_ && (out || t > 6000)) {
            walking_ = true;
            for (const Entity& m : medics_) TASK::TASK_GO_TO_ENTITY(m, body_, -1, 1.5f, 2.f);
        }
        if (out && (best < 3.f || (t > 60000 && best < 12.f))) return go(Tending, now);
        if (t > 80000) letGo("no way to the body");
        return;
    }
    case Tending:
        if (t < 7000) return;
        if (carry_) {
            // Across the medic's arms. The same body, so that whatever it lost stays lost.
            Vector3 hold, turn;
            hold.y = 0.45f; hold.z = 0.2f; turn.y = 1.5708f;
            ENTITY::ATTACH_ENTITY_TO_ENTITY(body_, medics_[1], 0, hold, turn, FALSE, FALSE, FALSE, FALSE, 2);
            held_ = true;
            walking_ = false;
            log_.info("ambulance: the body is held %d", yes(ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(body_, medics_[1])));
            for (const Entity& m : medics_) TASK::TASK_GO_TO_ENTITY(m, car_, -1, 4.f, 1.f);
            return go(Carrying, now);
        }
        taken_ = true;
        body_ = Entity{};
        for (int k = 0; k < 2; k++) TASK::TASK_ENTER_VEHICLE(medics_[k], car_, -1, k - 1, 1.f, 1);
        return go(Boarding, now);
    case Carrying: {
        Vector3 back;
        back.y = -4.5f;
        back = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car_, back);
        const Vector3 m = where(medics_[1]);
        if (!walking_ && (apart(m, car) < 8.f || t > 40000)) {
            walking_ = true;
            TASK::TASK_GO_STRAIGHT_TO_COORD(medics_[1], back.x, back.y, back.z, 1.f, Any(15000), 0, Any(0), 0.5f, 0.f, 0);
            next_ = now + 12000;
        }
        if (std::hypot(m.x - back.x, m.y - back.y) > 1.8f && !(walking_ && now >= next_)) return;
        Vector3 in, turn;
        in.y = -1.6f; in.z = 0.6f; turn.x = -1.5708f;
        ENTITY::DETACH_ENTITY(body_, FALSE, FALSE);
        ENTITY::ATTACH_ENTITY_TO_ENTITY(body_, car_, 0, in, turn, FALSE, FALSE, FALSE, FALSE, 2);
        return go(Loading, now);
    }
    case Loading:
        if (t < 1500) return;
        if (held_) {
            for (int d : {2, 3}) VEHICLE::SET_VEHICLE_DOOR_SHUT(car_, d, FALSE);
            held_ = false;
        }
        if (t < 3000) return;
        taken_ = true;  // behind shut doors
        body_ = Entity{};
        for (int k = 0; k < 2; k++) TASK::TASK_ENTER_VEHICLE(medics_[k], car_, -1, k - 1, 1.f, 1);
        return go(Boarding, now);
    case Boarding: {
        bool in = true;
        for (int k = 0; k < 2; k++) {
            const bool sits = yes(PED::IS_PED_IN_ANY_VEHICLE(medics_[k], FALSE, FALSE, FALSE));
            if (!sits && t > 25000) PED::SET_PED_INTO_VEHICLE(medics_[k], car_, k - 1);
            in = in && (sits || t > 25000);
        }
        if (!in) return;
        if (!carry_) for (int d : {2, 3}) VEHICLE::SET_VEHICLE_DOOR_SHUT(car_, d, FALSE);
        VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(car_, FALSE);
        drive();
        return go(Leaving, now);
    }
    default: {
        const float d = apart(car, where(PLAYER::PLAYER_PED_ID()));
        if (d > 250.f || (!seen && (d > 80.f || t > 120000))) remove("out of sight");
        else if (t > 300000) letGo("still here");
    }
    }
}
}
