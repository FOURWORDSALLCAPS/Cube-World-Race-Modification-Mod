#pragma once
#include "../../CWSDK/cwsdk.h"
#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>

// Session-only thirst. Own clock sample — must not share the sleep/inn rewind cache.
class VampireBloodlust {
public:
    void Reset();
    void Update(cube::Game* game, cube::Creature* player);
    float HpMult() const;
    float ApMult() const;

private:
    void AdvanceThirst(cube::Game* game);
    void ProcessKillList(
        cube::Game* game,
        cube::Creature* player,
        cube::World* world,
        std::list<cube::ServerUpdates::SU_HitPacket>& hits,
        std::size_t* cursor);
    void NotifyFeed(cube::Game* game, float thirstBefore);
    void NotifyDeciles(cube::Game* game);
    void NotifyThresholds(cube::Game* game);
    void SyncDecileAfterFeed();
    bool IsFeedTarget(cube::Creature* target) const;

    float thirst_ = 0.f;
    bool hasAbsSample_ = false;
    float lastAbsMs_ = 0.f;
    // Separate hit cursors from lifesteal so this walk does not skip finishing blows.
    std::size_t hostCursor_ = 0;
    std::size_t clientCursor_ = 0;
    std::deque<std::uint64_t> recentHitKeys_;
    std::deque<std::int64_t> recentKillGuids_;
    // Last announced 10% hunger step; lowered on feed so rising chat can fire again.
    int lastReportedDecile_ = 0;
    bool chatHalf_ = false;
    bool chatHigh_ = false;
    bool chatFull_ = false;
};
