#include "dark_rest.h"
#include "../config/feature_config.h"
#include "../enums/races.h"
#include "player.h"

namespace {

// Animation id used while lying in a bed / bedroll. (Boat uses 64 — keep them distinct.)
constexpr int kSleepAnimationStateId = 56;
// The sleep skip is applied when the pose ends, sometimes a few frames later.
constexpr int kHoldAfterSleepFrames = 20;

void WriteClock(cube::World* world, int day, float timeMs) {
    if (!world) return;
    world->state.day = day;
    world->SetTime(timeMs);
}

} // namespace

void DarkRest::ResetTimeSample() {
    hasTimeSample_ = false;
    holdFrames_ = 0;
}

void DarkRest::Update(cube::Game* game, cube::Creature* player) {
    if (!FeatureConfig::Instance().Enabled(Feature::DarkRest)) {
        return;
    }
    BlockTimeSkip(game, player);
}

bool DarkRest::IsSleeping(cube::Creature* player) const {
    if (!player) return false;
    return player->animation_state.current_animation_state_id == kSleepAnimationStateId;
}

bool DarkRest::DarkPlayerSleeping(cube::World* world, cube::Creature* local) const {
    if (local && IsDarkRace(local->entity_data.race) && IsSleeping(local)) {
        return true;
    }
    if (!world) return false;

    for (cube::Creature* creature : world->creatures) {
        if (!creature || creature == local) continue;
        // Remote players live in the creature list. Only they can start a shared sleep skip.
        if (!IsPlayer(creature) || !IsDarkRace(creature->entity_data.race)) continue;
        if (IsSleeping(creature)) return true;
    }
    return false;
}

void DarkRest::RestoreClock(cube::Game* game) const {
    if (!game) return;
    WriteClock(game->world, lastWorldDay_, lastWorldTimeMs_);
    // Host world is the clock other players receive. The displayed world is often a copy.
    if (game->host.running) {
        WriteClock(&game->host.world, lastWorldDay_, lastWorldTimeMs_);
    }
}

void DarkRest::BlockTimeSkip(cube::Game* game, cube::Creature* player) {
    if (!game || !player) return;

    cube::World* displayed = game->world;
    cube::World* simulated = game->host.running ? &game->host.world : nullptr;
    cube::World* sampleFrom = simulated ? simulated : displayed;
    if (!sampleFrom) return;

    const int day = sampleFrom->state.day;
    const float timeMs = sampleFrom->GetTime();

    const bool darkSleeping = DarkPlayerSleeping(displayed, player)
        || (simulated && simulated != displayed && DarkPlayerSleeping(simulated, player));

    if (!hasTimeSample_) {
        hasTimeSample_ = true;
        lastWorldDay_ = day;
        lastWorldTimeMs_ = timeMs;
        return;
    }

    // Sleep speeds the simulation, then writes that total when the pose ends.
    // Adopting the clock on that frame is the skip. A displayed-world-only rewind
    // freezes this client while the host clock (and the other player) keep running.
    if (!darkSleeping && holdFrames_ <= 0) {
        lastWorldDay_ = day;
        lastWorldTimeMs_ = timeMs;
        return;
    }

    if (darkSleeping) {
        holdFrames_ = kHoldAfterSleepFrames;
        if (IsDarkRace(player->entity_data.race) && IsSleeping(player)) {
            player->animation_state.current_animation_state_id = 0;
            player->animation_state.current_animation_state_timer = 0;
        }
    } else {
        --holdFrames_;
    }

    RestoreClock(game);
}
