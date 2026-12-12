#pragma once
#include "../../CWSDK/cwsdk.h"
#include <cstddef>
#include <cstdint>
#include <deque>

class VampireLifesteal {
public:
    void Reset();
    void Update(cube::Game* game, cube::Creature* player);

private:
    // How far we have already read into each hit list, plus recent packet fingerprints
    // so the same hit is not applied twice if it sits in the queue for multiple frames.
    std::size_t hostCursor_ = 0;
    std::size_t clientCursor_ = 0;
    std::deque<std::uint64_t> recentKeys_;
};
