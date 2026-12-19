// The people around someone, from the game's own short list. (ViceHook's worldGetAll copies the whole pool, and fails in
// this build.) Script thread only.
#pragma once
#include "natives.h"
#include <vector>
namespace unbound {
inline std::vector<Entity> nearbyPeople(const Entity& me) {
    alignas(16) uint64_t out[8] = {};
    PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<Any>(out), -1);
    // A script array: type, ?, count, ?, element type, then 16 bytes a person.
    uint64_t head[5];
    std::vector<Entity> people;
    if (!out[0] || !memRead((const void*)out[0], head, sizeof head) || !head[2] || head[2] > 512) return people;
    people.resize((size_t)head[2]);
    if (!memRead((const void*)(out[0] + sizeof head), people.data(), people.size() * sizeof(Entity))) people.clear();
    return people;
}
static_assert(sizeof(Entity) == 16, "two cells");
}
