#pragma once
#include "../../CWSDK/cwsdk.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <list>

namespace OnHit {

constexpr std::size_t kMaxRecentHitKeys = 64;
// Hit type 0 = connected strike. Other values cover block / miss / absorb and should not restore.
constexpr std::uint8_t kHitTypeNormal = 0;

// The packet field is typed as int32, but some paths store a float in the same 4 bytes.
// Prefer a sane float decode; otherwise treat the bits as a plain integer.
inline float PacketDamage(const cube::ServerUpdates::SU_HitPacket& hit) {
    float asFloat = 0.f;
    std::memcpy(&asFloat, &hit.damage_value, sizeof(asFloat));
    if (std::isfinite(asFloat) && std::fabs(asFloat) >= 0.01f && std::fabs(asFloat) < 1.0e6f) {
        return asFloat;
    }
    return static_cast<float>(hit.damage_value);
}

// Hash attacker/target/damage/position so we can ignore duplicate packets in the queue.
inline std::uint64_t MakeKey(const cube::ServerUpdates::SU_HitPacket& hit) {
    std::uint64_t h = static_cast<std::uint64_t>(hit.damage_from_guid);
    h ^= static_cast<std::uint64_t>(hit.damage_to_guid) * 0x9E3779B97F4A7C15ULL;
    h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(hit.damage_value)) << 1;
    h ^= static_cast<std::uint64_t>(hit.some_pos.x) * 0xC2B2AE3D27D4EB4FULL;
    h ^= static_cast<std::uint64_t>(hit.some_pos.y) << 7;
    h ^= static_cast<std::uint64_t>(hit.some_pos.z) << 13;
    return h;
}

// Attacker for a hit packet. Local creature, id map, then the live list.
inline cube::Creature* FindCreature(cube::World* world, std::int64_t id) {
    if (!world || id == 0) {
        return nullptr;
    }
    if (world->local_creature && world->local_creature->id == id) {
        return world->local_creature;
    }
    auto it = world->id_to_creature_map.find(static_cast<std::uint64_t>(id));
    if (it != world->id_to_creature_map.end() && it->second) {
        return it->second;
    }
    for (cube::Creature* creature : world->creatures) {
        if (creature && creature->id == id) {
            return creature;
        }
    }
    return nullptr;
}

// 0 means this attacker does not gain mana.
using RatioFor = float (*)(cube::Creature* attacker);

// Called from the hit itself, before the hit list is cleared.
// fromR15 / fromRsi are the two registers that have held the attacker here.
void ApplySiphonFromHit(cube::Creature* victim, cube::Creature* fromR15, cube::Creature* fromRsi, float damage);
void InitSiphonHook();
// True when the hit hook just siphoned for this creature, so the later list walk must not add it again.
bool RecentlyHooked(std::int64_t attackerId);

// Walk newly appended hit packets whose attacker guid is `ownerId`.
// The guest's body is updated from the guest, so mana written only on the
// host's copy of that body never shows up for them. Each machine siphons for
// its own player. `mirrorWorld` gets the same MP when it holds a second object.
void ProcessManaList(
    cube::World* hitWorld,
    cube::World* mirrorWorld,
    std::list<cube::ServerUpdates::SU_HitPacket>& hits,
    std::size_t* cursor,
    std::deque<std::uint64_t>& recentKeys,
    RatioFor ratioFor,
    std::int64_t ownerId);

} // namespace OnHit
