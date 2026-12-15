#pragma once
#include "../../CWSDK/cwsdk.h"

// Blocks bed sleep for dark races. Innkeeper night skip is left alone.
class DarkRest {
public:
    void Update(cube::Game* game, cube::Creature* player);
    void ResetTimeSample();

private:
    bool IsSleeping(cube::Creature* player) const;
    void BlockTimeSkip(cube::Game* game, cube::Creature* player);
    bool DarkPlayerSleeping(cube::World* world, cube::Creature* local) const;
    void RestoreClock(cube::Game* game) const;

    // Pre-sleep day/time. Snap back so the bed skip never sticks.
    bool hasTimeSample_ = false;
    int lastWorldDay_ = 0;
    float lastWorldTimeMs_ = 0.f;
    // Hold the sample after the pose ends; the sped-up clock is written on stand.
    int holdFrames_ = 0;
};
