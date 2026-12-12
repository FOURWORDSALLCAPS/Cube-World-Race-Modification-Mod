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

enum class Resource {
    Health,
    Mana,
};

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

// Walk newly appended hit packets and add a fraction of damage to HP or MP.
// `cursor` is how far this caller has already read; lifesteal and mana-on-hit keep separate cursors.
void ProcessResourceList(
    cube::Creature* player,
    std::list<cube::ServerUpdates::SU_HitPacket>& hits,
    std::size_t* cursor,
    std::deque<std::uint64_t>& recentKeys,
    Resource resource,
    float ratio);

} // namespace OnHit
