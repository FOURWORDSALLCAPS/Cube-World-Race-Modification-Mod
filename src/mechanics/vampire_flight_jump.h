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

// DirectInput scan codes. Shift is the modifier on the flip jump; jump follows the binding.
constexpr int kScanLeftShift = 0x2A;
constexpr int kScanRightShift = 0x36;

struct State {
    cube::Game* game = nullptr;
    cube::Creature* player = nullptr;
    int dampFrames = 0;
    // Upward speed the game wrote for this flip, before we scaled it. Negative = not captured yet.
    float fullUpSpeed = -1.f;
    bool comboHeld = false;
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

inline bool IsFlyingVampire(cube::Creature* player) {
    return player && IsPlayer(player) && IsVampire(player->entity_data.race) && IsFlipJumpSpec(player);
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

inline void Reset() {
    State& state = FlightState();
    state.dampFrames = 0;
    state.fullUpSpeed = -1.f;
    state.comboHeld = false;
}

inline void Update(cube::Game* game, cube::Creature* player) {
    State& state = FlightState();
    state.game = game;
    state.player = player;
    if (!IsFlyingVampire(state.player)) {
        Reset();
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
    if (!IsFlyingVampire(state.player)) {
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
    if (axis != 2 || delta <= 0 || creature != state.player || !IsFlyingVampire(creature)) {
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
