#include "dark_rest.h"
#include "../config/feature_config.h"
#include "../enums/npc_class_types.h"
#include "../enums/races.h"

namespace {

// Animation id used while lying in a bed / bedroll. (Boat uses 64 — keep them distinct.)
constexpr int kSleepAnimationStateId = 56;
// How close the player must be to an innkeeper NPC before we treat Use as "talk to inn".
constexpr int64_t kInnKeeperBlockRangeDots = 4 * (int64_t)cube::DOTS_PER_BLOCK;

} // namespace

void DarkRest::NoteGame(cube::Game* game) {
    game_ = game;
}

void DarkRest::BeginTick(cube::Game* game) {
    game_ = game;
    blockInnkeeperUseKey_ = false;
}

void DarkRest::ResetTimeSample() {
    hasTimeSample_ = false;
}

void DarkRest::Update(cube::Game* game, cube::Creature* player) {
    if (!FeatureConfig::Instance().Enabled(Feature::DarkRest)) {
        return;
    }
    BlockTimeSkip(game, player);
    ForbidInn(game, player);
}

bool DarkRest::IsSleeping(cube::Creature* player) const {
    if (!player) return false;
    return player->animation_state.current_animation_state_id == kSleepAnimationStateId;
}

bool DarkRest::IsInteractingWithInnKeeper(cube::Game* game) const {
    if (!game) return false;
    // field_1EA0 holds the NPC class of the open shop / dialog (innkeeper = 132).
    return game->field_1EA0 == (int)NpcClassType::InnKeeper;
}

bool DarkRest::IsNearInnKeeper(cube::Game* game, cube::Creature* player) const {
    if (!game || !game->world || !player) return false;

    const auto& ppos = player->entity_data.position;
    for (cube::Creature* creature : game->world->creatures) {
        if (!creature) continue;
        if (creature->entity_data.classType != (unsigned char)NpcClassType::InnKeeper) {
            continue;
        }
        const auto& cpos = creature->entity_data.position;
        const int64_t dx = cpos.x - ppos.x;
        const int64_t dy = cpos.y - ppos.y;
        const int64_t dz = cpos.z - ppos.z;
        if (dx <= kInnKeeperBlockRangeDots && dx >= -kInnKeeperBlockRangeDots
            && dy <= kInnKeeperBlockRangeDots && dy >= -kInnKeeperBlockRangeDots
            && dz <= kInnKeeperBlockRangeDots && dz >= -kInnKeeperBlockRangeDots) {
            return true;
        }
    }
    return false;
}

void DarkRest::PrintRefuse(cube::Game* game) {
    if (!game || !game->gui.chat_widget) return;
    game->PrintMessage(L"You are not of this world, traveler. Go away.", 200, 80, 80);
}

void DarkRest::ForbidInn(cube::Game* game, cube::Creature* player) {
    if (!game || !player || !IsDarkRace(player->entity_data.race)) {
        return;
    }

    // Before the dialog opens: mark Use so OnGetKeyboardState can clear it this frame.
    if (game->looking_at_creature && IsNearInnKeeper(game, player)) {
        blockInnkeeperUseKey_ = true;
    }

    if (!IsInteractingWithInnKeeper(game)) {
        innkeeperDialogRefusePrinted_ = false;
        return;
    }

    // Dialog already open: close it, refuse once in chat, restore the clock if payment already advanced time.
    if (!innkeeperDialogRefusePrinted_) {
        PrintRefuse(game);
        innkeeperDialogRefusePrinted_ = true;
    }
    player->interactions.push_back(cube::Interaction(cube::Interaction::EndTalk));
    game->field_1EA0 = 0;
    game->field_1E98 = 0;

    if (hasTimeSample_ && game->world) {
        game->world->state.day = lastWorldDay_;
        game->world->SetTime(lastWorldTimeMs_);
    }
}

void DarkRest::OnGetKeyboardState(BYTE* diKeys) {
    if (!FeatureConfig::Instance().Enabled(Feature::DarkRest)) {
        prevInnkeeperUsePressed_ = false;
        return;
    }
    if (!blockInnkeeperUseKey_ || !diKeys || !game_) {
        prevInnkeeperUsePressed_ = false;
        return;
    }

    // DirectInput: bit 0x80 means "pressed".
    auto isPressed = [&](int32_t dik) {
        return dik >= 0 && dik < 256 && (diKeys[dik] & 0x80) != 0;
    };
    const bool usePressed =
        isPressed(game_->controls.button_use) || isPressed(game_->controls.button_use_2);

    // Rising edge only — holding Use must not flood the chat.
    if (usePressed && !prevInnkeeperUsePressed_) {
        PrintRefuse(game_);
    }
    prevInnkeeperUsePressed_ = usePressed;

    // Clear Use so the game never opens the inn dialog.
    auto clearKey = [&](int32_t dik) {
        if (dik >= 0 && dik < 256) {
            diKeys[dik] &= (BYTE)~0x80;
        }
    };
    clearKey(game_->controls.button_use);
    clearKey(game_->controls.button_use_2);
}

void DarkRest::BlockTimeSkip(cube::Game* game, cube::Creature* player) {
    if (!game || !game->world || !player) return;

    const int day = game->world->state.day;
    const float timeMs = game->world->GetTime();

    if (!IsDarkRace(player->entity_data.race)) {
        hasTimeSample_ = true;
        lastWorldDay_ = day;
        lastWorldTimeMs_ = timeMs;
        return;
    }

    if (!hasTimeSample_) {
        hasTimeSample_ = true;
        lastWorldDay_ = day;
        lastWorldTimeMs_ = timeMs;
        return;
    }

    if (IsSleeping(player)) {
        // Cancel the sleep pose and rewind time to the sample from before lying down.
        player->animation_state.current_animation_state_id = 0;
        player->animation_state.current_animation_state_timer = 0;
        game->world->state.day = lastWorldDay_;
        game->world->SetTime(lastWorldTimeMs_);
        return;
    }

    lastWorldDay_ = day;
    lastWorldTimeMs_ = timeMs;
}
