#pragma once
#include "../../CWSDK/cwsdk.h"
#include <cstddef>
#include <cstdint>
#include <deque>

class ElfManaOnHit {
public:
    void Reset();
    void Update(cube::Game* game, cube::Creature* player);

private:
    std::size_t hostCursor_ = 0;
    std::size_t clientCursor_ = 0;
    std::deque<std::uint64_t> recentKeys_;
};
