#pragma once
#include "cwsdk.h"
#include "../hooks.h"
#include "../mechanics/on_hit_resource.h"

// Where a landed hit compares damage with current HP.
// r13 = victim, xmm9 = damage. The attacker has been seen in r15, and sometimes rsi.
// Guest hits are resolved here and then dropped from the hit list before the game tick,
// so the list walk never sees them. Elf mana is siphoned while the attacker pointer is still live.
// 14-byte far jmp covers the compare and the branch; both targets are replayed below.

extern "C" void OnCombatHit(cube::Creature* victim, cube::Creature* fromR15, cube::Creature* fromRsi, float damage) {
    OnHit::ApplySiphonFromHit(victim, fromR15, fromRsi, damage);
}

GETTER_VAR(void*, ASMOnCombatHit_jmpback);
GETTER_VAR(void*, ASMOnCombatHit_bail);

__attribute__((naked)) void ASMOnCombatHit() {
    asm(".intel_syntax \n"
        // Keep the value this site loads for the rest of the hit.
        "mov r14, [rsp+0x20] \n"
        PUSH_ALL
        "mov rcx, r13 \n"
        "mov rdx, r15 \n"
        "mov r8, rsi \n"
        "movss xmm3, xmm9 \n"
        PREPARE_STACK
        "call OnCombatHit \n"
        RESTORE_STACK
        POP_ALL
        // Damage still in xmm9, victim still in r13. Below max HP survives.
        "comiss xmm9, dword ptr [r13+0x180] \n"
        "jb 1f \n"
        DEREF_JMP(ASMOnCombatHit_jmpback)
        "1: \n"
        DEREF_JMP(ASMOnCombatHit_bail)
        ".att_syntax \n"
    );
}

inline void InitializeCombatHitHook() {
    OnHit::InitSiphonHook();
    WriteFarJMP(CWOffset(0x29E486), (void*)&ASMOnCombatHit);
    ASMOnCombatHit_jmpback = CWOffset(0x29E494);
    ASMOnCombatHit_bail = CWOffset(0x29EB1C);
}
