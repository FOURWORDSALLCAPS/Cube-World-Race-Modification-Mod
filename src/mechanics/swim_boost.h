#pragma once

namespace cube {
class Game;
class Creature;
}

namespace SwimBoost {

void Install();
void Update(cube::Game* game, cube::Creature* player);

}
