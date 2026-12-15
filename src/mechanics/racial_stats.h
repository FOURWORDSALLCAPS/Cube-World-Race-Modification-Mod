#pragma once
#include <cstdint>

// Always on. Ini flags do not gate these multipliers.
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
