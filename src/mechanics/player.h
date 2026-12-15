#pragma once
#include "../../CWSDK/cwsdk.h"

inline bool IsPlayer(cube::Creature* creature) {
    return creature->entity_data.classType >= 1 &&
        creature->entity_data.classType <= 4 &&
        creature->entity_data.hostility_type == 0;
}
