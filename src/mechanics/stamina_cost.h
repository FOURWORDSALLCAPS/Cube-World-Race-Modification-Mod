#pragma once

namespace cube {
class Creature;
}

namespace StaminaCost {

void Install();
void Apply(cube::Creature* player);

}
