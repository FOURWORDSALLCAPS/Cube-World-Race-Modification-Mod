#include "swim_boost.h"
#include "../config/feature_config.h"
#include "../enums/races.h"
#include "../hooks/on_swim_movement.h"

cube::Creature* g_swimPlayer = nullptr;
float g_swimMult = 1.0f;

namespace {

float SpeedMult(unsigned int race) {
    // Female playable ids are male id + 1 — include both.
    switch ((Race)race) {
    case Race::LIZARDMAN:
    case (Race)((unsigned int)Race::LIZARDMAN + 1):
        return 2.0f;
    case Race::FROGMAN:
    case (Race)((unsigned int)Race::FROGMAN + 1):
        return 2.5f;
    default:
        return 1.0f;
    }
}

bool IsInWater(cube::Game* game, cube::Creature* player) {
    if (!game || !game->world || !player) return false;

    const auto& pos = player->entity_data.position;
    int64_t bx = pydiv(pos.x, cube::DOTS_PER_BLOCK);
    int64_t by = pydiv(pos.y, cube::DOTS_PER_BLOCK);
    int64_t bz = pydiv(pos.z, cube::DOTS_PER_BLOCK);

    auto isWaterType = [](cube::Block::Type type) {
        return type == cube::Block::Water || type == cube::Block::Wet;
    };

    // Position is the body center, not the feet.
    // Swimming: the center block (or one above) is water.
    // On a boat the center is often in air, so we do not use "water below" alone.
    cube::Block atCenter = game->world->GetBlockInterpolated(LongVector3(bx, by, bz));
    if (isWaterType(atCenter.type)) return true;

    cube::Block above = game->world->GetBlockInterpolated(LongVector3(bx, by, bz + 1));
    return isWaterType(above.type);
}

bool IsOnBoat(cube::Creature* player) {
    if (!player) return false;

    // Animation 64 is the reliable "on boat" signal (swim / land use 0).
    if (player->animation_state.current_animation_state_id == 64) {
        return true;
    }

    // Secondary flag observed on some boat sessions; anim 64 is still the primary check.
    if ((player->entity_data.binary_toggles & 0x2000) != 0) {
        return true;
    }

    return false;
}

} // namespace

namespace SwimBoost {

void Install() {
    InitializeSwimMovementHook();
}

void Update(cube::Game* game, cube::Creature* player) {
    g_swimPlayer = player;
    // Hook stays installed. A multiplier of 1 leaves the position delta unchanged.
    if (!FeatureConfig::Instance().Enabled(Feature::SwimSpeed)) {
        g_swimMult = 1.0f;
        return;
    }

    const float mult = SpeedMult(player->entity_data.race);
    if (mult != 1.0f && IsInWater(game, player) && !IsOnBoat(player)) {
        g_swimMult = mult;
    } else {
        g_swimMult = 1.0f;
    }
}

} // namespace SwimBoost
