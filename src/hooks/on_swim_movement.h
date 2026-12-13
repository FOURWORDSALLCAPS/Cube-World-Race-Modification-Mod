#pragma once
#include "cwsdk.h"
#include "../hooks.h"
#include "../mechanics/vampire_flight_jump.h"

// Filled every frame by RaceSystem while the local player is swimming with a race bonus.
// g_swimMult == 1.0 means "do not change movement".
extern cube::Creature* g_swimPlayer;
extern float g_swimMult;

// Scale one axis of the position delta the game just computed.
// delta is fixed-point (world units * 65536). axis: 0 = X, 1 = Y, 2 = Z.
extern "C" int64_t ScaleSwimMovementDelta(cube::Creature* creature, int64_t delta, int64_t axis) {
    // Same site integrates flight and the spec flip. Scale the flip's upward kick first.
    delta = VampireFlightJump::ClampUpDelta(creature, delta, axis);
    if (!creature || creature != g_swimPlayer || g_swimMult == 1.0f) {
        return delta;
    }
    // Vertical boost fights water-surface collision and makes the camera jitter.
    if (axis == 2) {
        return delta;
    }
    // Very large steps are boat / knockback, not swim stride — leave them alone.
    constexpr int64_t kMaxBoostableAbsDelta = 28000; // about 0.43 block
    if (delta > kMaxBoostableAbsDelta || delta < -kMaxBoostableAbsDelta) {
        return delta;
    }
    return (int64_t)((double)delta * (double)g_swimMult);
}

GETTER_VAR(void*, ASMOnSwimMovement_jmpback);
GETTER_VAR(void*, ASMOnSwimMovement_collision);

// Replaces the game's "add delta to creature position" instruction.
// At the hook site the game had: r13 = Creature*, rcx = axis, rax = delta.
__attribute__((naked)) void ASMOnSwimMovement() {
    asm(".intel_syntax \n"
        // After PUSH_ALL, saved regs sit on the stack:
        //   [rsp+0x70] = rax (delta), [rsp+0x60] = rcx (axis), [rsp+0x10] = r13 (creature)
        PUSH_ALL
        "mov rdx, [rsp+0x70] \n"
        "mov r8, [rsp+0x60] \n"
        "mov rcx, [rsp+0x10] \n"
        PREPARE_STACK
        "call ScaleSwimMovementDelta \n"
        RESTORE_STACK
        "mov [rsp+0x70], rax \n"
        POP_ALL
        // Original work: position[axis] += scaled_delta, then collision check.
        "add qword ptr [r13+rcx*8+0x10], rax \n"
        "mov rcx, r13 \n"
        PREPARE_STACK
        "call Get_ASMOnSwimMovement_collision \n"
        "call rax \n"
        RESTORE_STACK
        DEREF_JMP(ASMOnSwimMovement_jmpback)
        ".att_syntax \n"
    );
}

inline void InitializeSwimMovementHook() {
    // Patch the add/mov/call sequence; return path lands on the following `test al, al`.
    WriteFarJMP(CWOffset(0x2BE3F2), (void*)&ASMOnSwimMovement);
    ASMOnSwimMovement_jmpback = CWOffset(0x2BE3FF);
    ASMOnSwimMovement_collision = CWOffset(0x5F0D0);
}
