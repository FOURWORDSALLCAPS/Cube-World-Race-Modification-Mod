#pragma once
#include "cwsdk.h"
#include "../hooks.h"
#include "../config/feature_config.h"
#include "../enums/races.h"

namespace {
// Same curve as the game: diameter_m = 20 - 240/(skill+20). UI radius = diameter/2.
float LampSkillToDiameterMeters(int skill) {
    if (skill < 0) {
        skill = 0;
    }
    return 20.f - 240.f / (static_cast<float>(skill) + 20.f);
}
} // namespace

// Replaces sub_14005F6E0 (RVA 0x5F6E0). RCX = Creature*; return diameter meters in XMM0.
// Callers: character sheet (Light Radius " m") and main_loop store at Creature+0x198.
extern "C" float HookedGetLampDiameter(cube::Creature* creature) {
    int skill = 0;
    if (creature) {
        // Mirror game: flag at +96 selects an alternate skill source; else +0xB74.
        if (*reinterpret_cast<const unsigned char*>(reinterpret_cast<const char*>(creature) + 96)) {
            skill = 10 * *reinterpret_cast<const int*>(reinterpret_cast<const char*>(creature) + 324);
        } else {
            skill = creature->lamp_diameter;
        }
    }

    float diameter = LampSkillToDiameterMeters(skill);
    // Flag off: keep the vanilla diameter. The hook stays installed either way.
    if (creature && IsDwarf(creature->entity_data.race)
        && FeatureConfig::Instance().Enabled(Feature::DwarfLamp)) {
        diameter *= 2.5f;
    }
    return diameter;
}

__attribute__((naked)) void ASMOnLampDiameter() {
    asm(".intel_syntax noprefix \n"
        // rcx already holds Creature* (game __fastcall).
        PREPARE_STACK
        "call HookedGetLampDiameter \n"
        RESTORE_STACK
        // float return already in xmm0
        "ret \n"
        ".att_syntax \n");
}

inline void InitializeLampDiameterHook() {
    WriteFarJMP(CWOffset(0x5F6E0), (void*)&ASMOnLampDiameter);
}
