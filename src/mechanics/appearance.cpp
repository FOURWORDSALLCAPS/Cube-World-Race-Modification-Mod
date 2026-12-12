#include "appearance.h"
#include "../config/feature_config.h"
#include "../enums/races.h"

namespace {

bool IsOrk(unsigned int race) {
    return race == (unsigned int)Race::ORK || race == (unsigned int)Race::ORK + 1;
}

bool IsGoblin(unsigned int race) {
    return race == (unsigned int)Race::GOBLIN || race == (unsigned int)Race::GOBLIN + 1;
}

} // namespace

namespace Appearance {

void Apply(cube::Creature* player) {
    if (!player) {
        return;
    }
    const unsigned int race = player->entity_data.race;
    if (!IsOrk(race) && !IsGoblin(race)) {
        return;
    }

    auto& appearance = player->entity_data.appearance;
    // Scale is stored on the creature. Off puts ork/goblin back to 1 so a
    // character saved while enlarged does not keep that body.
    if (!FeatureConfig::Instance().Enabled(Feature::AppearanceScale)) {
        if (appearance.graphics_scale != 1.f
            || appearance.hitbox_scale != 1.f
            || appearance.physics_scale != 1.f) {
            appearance.graphics_scale = 1.f;
            appearance.hitbox_scale = 1.f;
            appearance.physics_scale = 1.f;
        }
        return;
    }

    if (IsOrk(race)) {
        if (appearance.graphics_scale != 1.5f) {
            appearance.graphics_scale = 1.5f;
            appearance.hitbox_scale = 1.5f;
            appearance.physics_scale = 3.3f;
        }
        return;
    }

    if (appearance.graphics_scale != 0.7f) {
        appearance.graphics_scale = 0.7f;
        appearance.hitbox_scale = 0.7f;
        appearance.physics_scale = 1.555f;
    }
}

} // namespace Appearance
