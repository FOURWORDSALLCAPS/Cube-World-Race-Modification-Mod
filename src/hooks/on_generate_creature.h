#pragma once
#include "cwsdk.h"
#include "../hooks.h"
#include "../systems/race_expansion_system.h"
#include "../enums/races.h"

// Map character-creation menu index (+ gender bit) to the race id stored on the creature.
// Returns -1 to leave the game's original path alone for unknown slots.
extern "C" int OnGenerateCreatureHook(int menuIndex, char gender) {
    if (menuIndex > 8) return -1;

    if (g_RaceExpansionSystem) {
        int customRace = g_RaceExpansionSystem->GetCustomRace(menuIndex, gender);
        if (customRace != -1) {
            return customRace;
        }
    }

    // Vanilla slots: odd gender bit selects the female variant (base id + 1).
    switch (menuIndex) {
    case 0: return (gender & 1) + (int)Race::HUMAN;
    case 1: return (gender & 1) + (int)Race::ELF;
    case 2: return (gender & 1) + (int)Race::DWARF;
    case 3: return (gender & 1) + (int)Race::ORK;
    case 4: return (gender & 1) + (int)Race::GOBLIN;
    case 5: return (gender & 1) + (int)Race::LIZARDMAN;
    case 6: return (gender & 1) + (int)Race::UNDEAD;
    case 7: return (gender & 1) + (int)Race::FROGMAN;
    default: return -1;
    }
}

GETTER_VAR(void*, ASMOnGenerateCreature_jmpback);
__attribute__((naked)) void ASMOnGenerateCreature() {
    asm(".intel_syntax \n"
        PUSH_ALL
        // r8 points at a small struct: [0]=menuIndex (int), [4]=gender (byte)
        "mov ecx, [r8] \n"
        "movzx edx, byte ptr [r8+4] \n"
        PREPARE_STACK
        "call OnGenerateCreatureHook \n"
        RESTORE_STACK
        // Write chosen race id into the creature being generated.
        "mov [r12], eax \n"
        POP_ALL
        DEREF_JMP(ASMOnGenerateCreature_jmpback)
        ".att_syntax \n"
    );
}
