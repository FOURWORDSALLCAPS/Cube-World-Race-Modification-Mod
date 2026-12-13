#include "elf_mana_on_hit.h"
#include "../config/feature_config.h"
#include "../enums/classes.h"
#include "../enums/races.h"
#include "loadout.h"
#include "on_hit_resource.h"

namespace {

constexpr float kManaRatio = 0.0075f;

} // namespace

void ElfManaOnHit::Reset() {
    hostCursor_ = 0;
    clientCursor_ = 0;
    recentKeys_.clear();
}

void ElfManaOnHit::Update(cube::Game* game, cube::Creature* player) {
    if (!FeatureConfig::Instance().Enabled(Feature::ElfManaOnHit)) {
        return;
    }
    if (!game || !player || !IsElf(player->entity_data.race)) {
        return;
    }
    // Mage keeps Spell Power + Mana Gen instead of mana-on-hit.
    if (player->entity_data.classType == (unsigned char)Class::MAGE) {
        return;
    }
    if (!IsPhysicalMeleeLoadout(player)) {
        return;
    }

    OnHit::ProcessResourceList(
        player,
        game->host.world.server_updates.hit_packet_list,
        &hostCursor_,
        recentKeys_,
        OnHit::Resource::Mana,
        kManaRatio);
    if (game->world) {
        OnHit::ProcessResourceList(
            player,
            game->world->server_updates.hit_packet_list,
            &clientCursor_,
            recentKeys_,
            OnHit::Resource::Mana,
            kManaRatio);
    }
}
