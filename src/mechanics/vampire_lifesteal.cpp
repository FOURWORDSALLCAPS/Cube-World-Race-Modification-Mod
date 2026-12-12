#include "vampire_lifesteal.h"
#include "../config/feature_config.h"
#include "../enums/races.h"
#include "loadout.h"
#include "on_hit_resource.h"

namespace {

constexpr float kMeleeRatio = 0.15f;
constexpr float kRangedRatio = 0.09f;

// Melee stays the strong drain; bows get a weaker siphon; staves stay dry.
float RatioFor(cube::Creature* player) {
    switch (VampireAttackFor(player)) {
    case VampireAttack::Melee:
        return kMeleeRatio;
    case VampireAttack::Ranged:
        return kRangedRatio;
    default:
        return 0.f;
    }
}

} // namespace

void VampireLifesteal::Reset() {
    hostCursor_ = 0;
    clientCursor_ = 0;
    recentKeys_.clear();
}

void VampireLifesteal::Update(cube::Game* game, cube::Creature* player) {
    if (!FeatureConfig::Instance().Enabled(Feature::VampireLifesteal)) {
        return;
    }
    if (!game || !player || !IsVampire(player->entity_data.race)) {
        return;
    }
    const float ratio = RatioFor(player);
    if (!(ratio > 0.f)) {
        return;
    }

    // Single-player combat is driven from the host world; the client list is a backup mirror.
    OnHit::ProcessResourceList(
        player,
        game->host.world.server_updates.hit_packet_list,
        &hostCursor_,
        recentKeys_,
        OnHit::Resource::Health,
        ratio);
    if (game->world) {
        OnHit::ProcessResourceList(
            player,
            game->world->server_updates.hit_packet_list,
            &clientCursor_,
            recentKeys_,
            OnHit::Resource::Health,
            ratio);
    }
}
