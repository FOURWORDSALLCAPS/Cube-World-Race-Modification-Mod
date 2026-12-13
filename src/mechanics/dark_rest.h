#pragma once
#include "../../CWSDK/cwsdk.h"

// Stops dark races from sleeping through the night or paying an innkeeper to skip time.
class DarkRest {
public:
    // Remember the game pointer even when there is no local player, so a leftover
    // Use-block still sees the same controls object the tick stored.
    void NoteGame(cube::Game* game);
    // Clear the Use-block at the start of a player tick, before the inn check may set it again.
    void BeginTick(cube::Game* game);
    void Update(cube::Game* game, cube::Creature* player);
    void OnGetKeyboardState(BYTE* diKeys);
    void ResetTimeSample();

private:
    bool IsSleeping(cube::Creature* player) const;
    bool IsInteractingWithInnKeeper(cube::Game* game) const;
    bool IsNearInnKeeper(cube::Game* game, cube::Creature* player) const;
    void PrintRefuse(cube::Game* game);
    void BlockTimeSkip(cube::Game* game, cube::Creature* player);
    void ForbidInn(cube::Game* game, cube::Creature* player);
    bool DarkPlayerSleeping(cube::World* world, cube::Creature* local) const;
    void RestoreClock(cube::Game* game) const;

    // Last known day/time. If a dark-race character starts sleeping or pays an innkeeper,
    // we snap the clock back to this sample so the night/day skip never sticks.
    bool hasTimeSample_ = false;
    int lastWorldDay_ = 0;
    float lastWorldTimeMs_ = 0.f;
    // Frames left to keep the pre-sleep sample after the pose drops.
    // The sped-up clock is written when they stand; sampling that write is the skip.
    int holdFrames_ = 0;

    cube::Game* game_ = nullptr;
    // Set when we want to swallow the Use key near an innkeeper this frame.
    bool blockInnkeeperUseKey_ = false;
    // Rising-edge guard so the refuse chat line is not spammed while Use is held.
    bool prevInnkeeperUsePressed_ = false;
    // True while we are forcing EndTalk on an already-open inn dialog (one refuse line).
    bool innkeeperDialogRefusePrinted_ = false;
};
