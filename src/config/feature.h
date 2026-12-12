#pragma once

// Mechanics that can be switched off. Racial stat percentages are not listed:
// those multipliers always apply and are not read from the config file.
enum class Feature {
    DarkTime = 0,
    DarkRest,
    VampireLifesteal,
    VampireBloodlust,
    ElfManaOnHit,
    DwarfLamp,
    DwarfGold,
    SwimSpeed,
    AppearanceScale,
    OrkStaminaCost,
    Count
};
