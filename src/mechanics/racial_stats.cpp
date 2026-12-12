#include "racial_stats.h"
#include "../enums/classes.h"
#include "../enums/races.h"

namespace RacialStats {

float Hp(unsigned int race, unsigned char classType) {
    switch ((Race)race) {
    case Race::ELF:
    case (Race)((unsigned int)Race::ELF + 1):
        // Mage keeps full HP; other classes take the elf penalty and use mana-on-hit instead.
        return (classType == (unsigned char)Class::MAGE) ? 1.0f : 0.85f;
    case Race::HUMAN:
    case (Race)((unsigned int)Race::HUMAN + 1):
        return 1.1f;
    case Race::GOBLIN:
    case (Race)((unsigned int)Race::GOBLIN + 1):
        return 0.5f;
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 1.3f;
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 0.75f;
    default:
        return 1.0f;
    }
}

float Armor(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:
    case (Race)((unsigned int)Race::GOBLIN + 1):
        return 0.8f;
    case Race::DWARF:
    case (Race)((unsigned int)Race::DWARF + 1):
        return 1.3f;
    case Race::FROGMAN:
    case (Race)((unsigned int)Race::FROGMAN + 1):
        return 0.85f;
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 0.75f;
    default:
        return 1.0f;
    }
}

float AttackPower(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:
    case (Race)((unsigned int)Race::GOBLIN + 1):
        return 0.8f;
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 1.4f;
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 1.2f;
    default:
        return 1.0f;
    }
}

float SpellPower(unsigned int race) {
    switch ((Race)race) {
    case Race::ELF:
    case (Race)((unsigned int)Race::ELF + 1):
    case Race::FROGMAN:
    case (Race)((unsigned int)Race::FROGMAN + 1):
        return 1.3f;
    default:
        return 1.0f;
    }
}

float Crit(unsigned int race) {
    switch ((Race)race) {
    case Race::LIZARDMAN:
    case (Race)((unsigned int)Race::LIZARDMAN + 1):
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 1.2f;
    default:
        return 1.0f;
    }
}

float Haste(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:
    case (Race)((unsigned int)Race::GOBLIN + 1):
        return 1.3f;
    case Race::DWARF:
    case (Race)((unsigned int)Race::DWARF + 1):
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 0.8f;
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 1.2f;
    default:
        return 1.0f;
    }
}

float Regen(unsigned int race) {
    switch ((Race)race) {
    case Race::HUMAN:
    case (Race)((unsigned int)Race::HUMAN + 1):
        return 1.2f;
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 0.7f;
    default:
        return 1.0f;
    }
}

float ManaGen(unsigned int race, unsigned char classType) {
    switch ((Race)race) {
    case Race::ELF:
    case (Race)((unsigned int)Race::ELF + 1):
        // Non-Mage Elves get mana-on-hit instead of passive Mana Gen.
        return (classType == (unsigned char)Class::MAGE) ? 1.5f : 1.0f;
    default:
        return 1.0f;
    }
}

} // namespace RacialStats
