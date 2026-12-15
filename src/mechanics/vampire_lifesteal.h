#pragma once
#include "../../CWSDK/cwsdk.h"

class VampireLifesteal {
public:
    void Reset();
    void Update(cube::Game* game, cube::Creature* player);
};
