#include "on_hit_resource.h"

namespace OnHit {
namespace {

// Absolute MP ceiling until a real max-MP getter/field is confirmed.
constexpr float kMpAbsCeil = 1.0e5f;

} // namespace

void ProcessResourceList(
    cube::Creature* player,
    std::list<cube::ServerUpdates::SU_HitPacket>& hits,
    std::size_t* cursor,
    std::deque<std::uint64_t>& recentKeys,
    Resource resource,
    float ratio) {
    if (!player || !cursor) return;

    const std::size_t size = hits.size();
    // List was cleared / rebuilt — start over.
    if (size < *cursor) {
        *cursor = 0;
    }

    std::size_t index = 0;
    for (const cube::ServerUpdates::SU_HitPacket& hit : hits) {
        if (index++ < *cursor) {
            continue;
        }

        if (hit.damage_from_guid != player->id) {
            continue;
        }
        if (hit.damage_to_guid == 0 || hit.damage_to_guid == player->id) {
            continue;
        }
        if (hit.some_hit_type_byte != kHitTypeNormal) {
            continue;
        }

        const float damage = PacketDamage(hit);
        if (!(damage > 0.f)) {
            continue;
        }

        const std::uint64_t key = MakeKey(hit);
        bool seen = false;
        for (std::uint64_t recent : recentKeys) {
            if (recent == key) {
                seen = true;
                break;
            }
        }
        if (seen) {
            continue;
        }
        recentKeys.push_back(key);
        while (recentKeys.size() > kMaxRecentHitKeys) {
            recentKeys.pop_front();
        }

        const float amount = damage * ratio;
        if (amount <= 0.f) {
            continue;
        }

        if (resource == Resource::Health) {
            // Never heal past max HP.
            const float maxHp = player->GetMaxHP();
            const float nextHp = player->entity_data.HP + amount;
            player->entity_data.HP = (nextHp < maxHp) ? nextHp : maxHp;
            continue;
        }

        // No max-MP getter in the SDK yet; soft-cap until a real ceiling is confirmed.
        // Do not use float_184 as max MP — older layouts map that slot to block power.
        const float nextMp = player->entity_data.MP + amount;
        if (!std::isfinite(nextMp) || nextMp < 0.f) {
            continue;
        }
        player->entity_data.MP = (nextMp < kMpAbsCeil) ? nextMp : kMpAbsCeil;
    }

    *cursor = size;
}

} // namespace OnHit
