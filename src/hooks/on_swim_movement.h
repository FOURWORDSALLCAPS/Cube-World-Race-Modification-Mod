#pragma once
#include "cwsdk.h"
#include "../hooks.h"

// Set each tick by RaceSystem: local player + swim mult when in water (1.0 otherwise).
extern cube::Creature* g_swimPlayer;
extern float g_swimMult;

extern "C" int64_t ScaleSwimMovementDelta(cube::Creature* creature, int64_t delta, int64_t axis) {
    if (!creature || creature != g_swimPlayer || g_swimMult == 1.0f) {
        return delta;
    }
    // Do not boost Z — amplifies water-surface / collision corrections and causes jitter.
    if (axis == 2) {
        return delta;
    }
    // Boat / knockback steps are much larger than swim; never amplify those.
    constexpr int64_t kMaxBoostableAbsDelta = 28000; // ~0.43 block
    if (delta > kMaxBoostableAbsDelta || delta < -kMaxBoostableAbsDelta) {
        return delta;
    }
    return (int64_t)((double)delta * (double)g_swimMult);
}

// 1.0.0-1 only: hooks add [r13+rcx*8+10h], rax at RVA 0x2BE3F2 (14-byte far jmp).
GETTER_VAR(void*, ASMOnSwimMovement_jmpback);
GETTER_VAR(void*, ASMOnSwimMovement_collision);

__attribute__((naked)) void ASMOnSwimMovement() {
    asm(".intel_syntax \n"
        // PUSH_ALL: rax..r15 (15 regs).
        // Saved rax (delta) [rsp+0x70], rcx (axis) [rsp+0x60], r13 [rsp+0x10].
        PUSH_ALL
        "mov rdx, [rsp+0x70] \n"
        "mov r8, [rsp+0x60] \n"
        "mov rcx, [rsp+0x10] \n"
        PREPARE_STACK
        "call ScaleSwimMovementDelta \n"
        RESTORE_STACK
        "mov [rsp+0x70], rax \n"
        POP_ALL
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
    // Overwrites add + mov rcx,r13 + call collision; resumes at test al,al.
    WriteFarJMP(CWOffset(0x2BE3F2), (void*)&ASMOnSwimMovement);
    ASMOnSwimMovement_jmpback = CWOffset(0x2BE3FF);
    ASMOnSwimMovement_collision = CWOffset(0x5F0D0);
}
