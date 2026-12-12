#pragma once
#include "../../CWSDK/cwsdk.h"

// Playable character: class 1–4 and not hostile. Town NPCs and monsters fail this.
inline bool IsPlayer(cube::Creature* creature) {
    return creature->entity_data.classType >= 1 &&
        creature->entity_data.classType <= 4 &&
        creature->entity_data.hostility_type == 0;
}
