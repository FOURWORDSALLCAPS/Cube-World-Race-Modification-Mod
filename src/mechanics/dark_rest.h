#pragma once
#include "../../CWSDK/cwsdk.h"

// Stops dark races from sleeping through the night in a bed.
// Innkeeper night skip stays available.
class DarkRest {
public:
    void Update(cube::Game* game, cube::Creature* player);
    void ResetTimeSample();

private:
    bool IsSleeping(cube::Creature* player) const;
    void BlockTimeSkip(cube::Game* game, cube::Creature* player);
    bool DarkPlayerSleeping(cube::World* world, cube::Creature* local) const;
    void RestoreClock(cube::Game* game) const;

    // Last known day/time. If a dark-race character starts sleeping,
    // we snap the clock back to this sample so the bed skip never sticks.
    bool hasTimeSample_ = false;
    int lastWorldDay_ = 0;
    float lastWorldTimeMs_ = 0.f;
    // Frames left to keep the pre-sleep sample after the pose drops.
    // The sped-up clock is written when they stand; sampling that write is the skip.
    int holdFrames_ = 0;
};
