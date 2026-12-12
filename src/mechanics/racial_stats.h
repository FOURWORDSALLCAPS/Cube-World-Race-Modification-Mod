#pragma once
#include <cstdint>

// Hardcoded race multipliers. Not gated by the ini — turning a mechanic off
// leaves these bonuses and penalties in place.
namespace RacialStats {

float Hp(unsigned int race, unsigned char classType);
float Armor(unsigned int race);
float AttackPower(unsigned int race);
float SpellPower(unsigned int race);
float Crit(unsigned int race);
float Haste(unsigned int race);
float Regen(unsigned int race);
float ManaGen(unsigned int race, unsigned char classType);

}
