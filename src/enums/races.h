#pragma once

enum class Race : unsigned int {
    ELF = 0,
    HUMAN = 2,
    GOBLIN = 4,
    LIZARDMAN = 7,
    DWARF = 9,
    ORK = 11,
    FROGMAN = 13,
    UNDEAD = 15,
    VAMPIRE = 97
};

// Playable females usually use male id + 1 (e.g. Human 2 / 3).
inline bool IsDarkRace(unsigned int race) {
    return race == (unsigned int)Race::UNDEAD
        || race == (unsigned int)Race::UNDEAD + 1
        || race == (unsigned int)Race::VAMPIRE
        || race == (unsigned int)Race::VAMPIRE + 1;
}

inline bool IsVampire(unsigned int race) {
    return race == (unsigned int)Race::VAMPIRE
        || race == (unsigned int)Race::VAMPIRE + 1;
}

inline bool IsElf(unsigned int race) {
    return race == (unsigned int)Race::ELF
        || race == (unsigned int)Race::ELF + 1;
}

inline bool IsDwarf(unsigned int race) {
    return race == (unsigned int)Race::DWARF
        || race == (unsigned int)Race::DWARF + 1;
}
