#pragma once
#include "../../CWSDK/cwsdk.h"

class DarkTime {
public:
    void Reset();
    void Update(cube::Game* game, cube::Creature* player);
    float CombatMult() const;

private:
    enum class Phase {
        Unknown = -1,
        Morning = 0,
        Day = 1,
        Evening = 2,
        Night = 3,
    };

    void Notify(cube::Game* game, Phase phase);

    Phase phase_ = Phase::Unknown;
    float combatMult_ = 1.f;
};
