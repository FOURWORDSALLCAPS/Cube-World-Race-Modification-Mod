#include "elf_mana_on_hit.h"
#include "../config/feature_config.h"
#include "../enums/classes.h"
#include "../enums/races.h"
#include "loadout.h"
#include "on_hit_resource.h"
#include "player.h"

namespace {

constexpr float kManaRatio = 0.0075f;

// Mage keeps Spell Power + Mana Gen. Bows and staves stay dry. Fists count.
float ElfManaRatio(cube::Creature* creature) {
    if (!creature || !IsPlayer(creature) || !IsElf(creature->entity_data.race)) {
        return 0.f;
    }
    if (creature->entity_data.classType == static_cast<unsigned char>(Class::MAGE)) {
        return 0.f;
    }
    if (!IsPhysicalMeleeLoadout(creature)) {
        return 0.f;
    }
    return kManaRatio;
}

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
    if (player->entity_data.classType == static_cast<unsigned char>(Class::MAGE)) {
        return;
    }

    // The joined player must add mana locally; a host-only write never sticks on their body.
    cube::World* displayed = game->world;
    cube::World* simulated = game->host.running ? &game->host.world : nullptr;
    if (simulated) {
        OnHit::ProcessManaList(
            simulated,
            displayed,
            simulated->server_updates.hit_packet_list,
            &hostCursor_,
            recentKeys_,
            ElfManaRatio,
            player->id);
    }
    if (displayed && displayed != simulated) {
        OnHit::ProcessManaList(
            displayed,
            simulated,
            displayed->server_updates.hit_packet_list,
            &clientCursor_,
            recentKeys_,
            ElfManaRatio,
            player->id);
    }
}
