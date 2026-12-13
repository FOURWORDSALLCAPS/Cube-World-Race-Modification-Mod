#pragma once
#include "../../CWSDK/cwsdk.h"
#include "../enums/classes.h"
#include "../enums/races.h"
#include "player.h"

namespace VampireFlightJump {

// Share of the flip's upward speed that flight keeps. 1 = full launch, 0 = none.
constexpr float kFlipUpScale = 0.5f;
// Frames after Shift+Space is released during which a fresh full kick is still cut to kFlipUpScale.
constexpr int kTailFrames = 20;
// One integration step taller than this is an ability impulse, not flight climb.
constexpr int64_t kSpikeUpDelta = static_cast<int64_t>(cube::DOTS_PER_BLOCK) * 2;
// Blocks per movement step while walk/ctrl is held in the air. Raise to drop faster.
constexpr float kDescendBlocks = 0.015f;
// A one-block ledge still counts as ground. The body center sits about a block above the
// feet, and stepping up or down adds another block — forcing a drop inside that band
// cancels the step-up and slams the step-down.
constexpr float kGroundClearanceBlocks = 2.5f;
constexpr int64_t kDescendStep = static_cast<int64_t>(kDescendBlocks * static_cast<float>(cube::DOTS_PER_BLOCK));

// DirectInput scan codes. Shift is the flip modifier. Ctrl is walk, and in the air it descends.
constexpr int kScanLeftShift = 0x2A;
constexpr int kScanRightShift = 0x36;
constexpr int kScanLeftCtrl = 0x1D;
constexpr int kScanRightCtrl = 0x9D;

struct State {
    cube::Game* game = nullptr;
    cube::Creature* player = nullptr;
    int dampFrames = 0;
    // Upward speed the game wrote for this flip, before we scaled it. Negative = not captured yet.
    float fullUpSpeed = -1.f;
    bool comboHeld = false;
    bool descendHeld = false;
};

// One copy for the whole DLL. The movement hook and the tick both touch it.
inline State& FlightState() {
    static State state;
    return state;
}

inline bool Pressed(const unsigned char* keys, int dik) {
    return keys && dik >= 0 && dik < 256 && (keys[dik] & 0x80) != 0;
}

// Second subclass from the town trainer: rogue ninja, ranger scout.
inline bool IsFlipJumpSpec(const cube::Creature* player) {
    if (!player) {
        return false;
    }
    const unsigned char cls = player->entity_data.classType;
    return player->entity_data.specialization == 1
        && (cls == static_cast<unsigned char>(Class::ROGUE)
            || cls == static_cast<unsigned char>(Class::RANGER));
}

inline bool IsVampirePlayer(cube::Creature* player) {
    return player && IsPlayer(player) && IsVampire(player->entity_data.race);
}

inline bool IsFlyingVampire(cube::Creature* player) {
    return IsVampirePlayer(player) && IsFlipJumpSpec(player);
}

// True when this column has a surface close enough to stand on or step onto.
inline bool ColumnHasNearSurface(cube::Game* game, int64_t bx, int64_t by, int64_t bz, int64_t posZ, int64_t maxGap) {
    constexpr int kLookDown = 5;
    for (int i = 0; i <= kLookDown; ++i) {
        const cube::Block under = game->world->GetBlockInterpolated(LongVector3(bx, by, bz - i));
        if (under.type == cube::Block::Air) {
            continue;
        }
        const int64_t surfaceTop = (bz - i + 1) * static_cast<int64_t>(cube::DOTS_PER_BLOCK);
        return posZ - surfaceTop <= maxGap;
    }
    return false;
}

// Open air, not a one-block step. Neighbor columns count so a ledge you are
// climbing or leaving is still ground.
inline bool IsAirborne(cube::Game* game, cube::Creature* player) {
    if (!game || !game->world || !player) {
        return false;
    }
    if (player->animation_state.current_animation_state_id == 64) {
        return false;
    }
    const auto& pos = player->entity_data.position;
    const int64_t bx = pydiv(pos.x, cube::DOTS_PER_BLOCK);
    const int64_t by = pydiv(pos.y, cube::DOTS_PER_BLOCK);
    const int64_t bz = pydiv(pos.z, cube::DOTS_PER_BLOCK);
    const cube::Block here = game->world->GetBlockInterpolated(LongVector3(bx, by, bz));
    if (here.type != cube::Block::Air) {
        return false;
    }
    const int64_t maxGap = static_cast<int64_t>(kGroundClearanceBlocks * static_cast<float>(cube::DOTS_PER_BLOCK));
    const int ox[9] = { 0, 1, -1, 0, 0, 1, 1, -1, -1 };
    const int oy[9] = { 0, 0, 0, 1, -1, 1, -1, 1, -1 };
    for (int n = 0; n < 9; ++n) {
        if (ColumnHasNearSurface(game, bx + ox[n], by + oy[n], bz, pos.z, maxGap)) {
            return false;
        }
    }
    return true;
}

inline bool FlipJumpHeld(const unsigned char* keys) {
    State& state = FlightState();
    if (!state.game || !keys) {
        return false;
    }
    const bool jump = Pressed(keys, state.game->controls.button_jump)
        || Pressed(keys, state.game->controls.button_jump_2);
    const bool shift = Pressed(keys, kScanLeftShift) || Pressed(keys, kScanRightShift);
    return jump && shift;
}

inline bool DescendHeld(const unsigned char* keys) {
    State& state = FlightState();
    if (!state.game || !keys) {
        return false;
    }
    return Pressed(keys, kScanLeftCtrl)
        || Pressed(keys, kScanRightCtrl)
        || Pressed(keys, state.game->controls.button_walk)
        || Pressed(keys, state.game->controls.button_walk_2);
}

inline void Reset() {
    State& state = FlightState();
    state.dampFrames = 0;
    state.fullUpSpeed = -1.f;
    state.comboHeld = false;
    state.descendHeld = false;
}

inline void Update(cube::Game* game, cube::Creature* player) {
    State& state = FlightState();
    state.game = game;
    state.player = player;
    if (!IsVampirePlayer(state.player)) {
        Reset();
        return;
    }
    if (!IsFlipJumpSpec(state.player)) {
        state.dampFrames = 0;
        state.fullUpSpeed = -1.f;
        state.comboHeld = false;
        return;
    }
    // Keyboard refreshes the window while Shift+Space is held. This drains it afterward.
    if (state.dampFrames > 0 && --state.dampFrames == 0) {
        state.fullUpSpeed = -1.f;
    }
}

inline void OnKeyboard(unsigned char* diKeys) {
    State& state = FlightState();
    if (!state.game || !diKeys) {
        return;
    }
    if (cube::Creature* live = state.game->GetPlayer()) {
        state.player = live;
    }
    if (!IsVampirePlayer(state.player)) {
        state.descendHeld = false;
        return;
    }
    state.descendHeld = DescendHeld(diKeys);
    if (!IsFlipJumpSpec(state.player)) {
        return;
    }
    if (FlipJumpHeld(diKeys)) {
        // New press: the next step still has the game's full kick, so capture that, not a later half.
        if (!state.comboHeld) {
            state.fullUpSpeed = -1.f;
        }
        state.comboHeld = true;
        state.dampFrames = kTailFrames;
    } else {
        state.comboHeld = false;
    }
}

// Called from the position-step hook. axis 2 is Z. Returns the delta to apply.
inline int64_t ClampUpDelta(cube::Creature* creature, int64_t delta, int64_t axis) {
    State& state = FlightState();
    if (axis != 2 || creature != state.player || !IsVampirePlayer(creature)) {
        return delta;
    }
    // Walk/ctrl in the air pulls down. On the ground the same key stays a slow walk.
    if (state.descendHeld && IsAirborne(state.game, creature)) {
        if (creature->entity_data.velocity.z > 0.f) {
            creature->entity_data.velocity.z = 0.f;
        }
        if (creature->entity_data.acceleration.z > 0.f) {
            creature->entity_data.acceleration.z = 0.f;
        }
        if (delta > -kDescendStep) {
            return -kDescendStep;
        }
        return delta;
    }
    if (delta <= 0 || !IsFlipJumpSpec(creature)) {
        return delta;
    }
    // While the flip is in progress, upward speed sticks as flight.
    // Outside that window, only a single huge step (the impulse itself) is scaled.
    const bool impulse = state.dampFrames > 0 || delta > kSpikeUpDelta;
    if (!impulse) {
        return delta;
    }
    // Flight does not bleed this off, so the game's full kick becomes a long climb.
    // Remember that kick once and pin to kFlipUpScale of it. Multiplying every step would stack.
    bool scaleStep = false;
    if (state.fullUpSpeed < 0.f && creature->entity_data.velocity.z > 0.f) {
        state.fullUpSpeed = creature->entity_data.velocity.z;
        scaleStep = true;
    } else if (state.fullUpSpeed < 0.f) {
        scaleStep = true;
    }
    if (state.fullUpSpeed >= 0.f) {
        const float kept = state.fullUpSpeed * kFlipUpScale;
        if (creature->entity_data.velocity.z > kept) {
            creature->entity_data.velocity.z = kept;
            scaleStep = true;
        }
        if (creature->entity_data.acceleration.z > kept) {
            creature->entity_data.acceleration.z = kept;
        }
    }
    if (!scaleStep) {
        return delta;
    }
    return (int64_t)((double)delta * (double)kFlipUpScale);
}

} // namespace VampireFlightJump
