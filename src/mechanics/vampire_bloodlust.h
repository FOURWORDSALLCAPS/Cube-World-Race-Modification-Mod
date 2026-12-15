#pragma once
#include "../../CWSDK/cwsdk.h"
#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>
#include <map>

// Session-only thirst, one record per vampire player. Must not share the sleep/inn rewind cache.
// The host keeps a record for every vampire it simulates; chat is only for the local one.
class VampireBloodlust {
public:
    void Reset();
    void Update(cube::Game* game, cube::Creature* player);
    float HpMultFor(cube::Creature* creature) const;
    float ApMultFor(cube::Creature* creature) const;

private:
    struct Record {
        float thirst = 0.f;
        bool hasAbsSample = false;
        float lastAbsMs = 0.f;
        int lastReportedDecile = 0;
        bool chatHalf = false;
        bool chatHigh = false;
        bool chatFull = false;
    };

    void NoteVampires(cube::Creature* local, cube::World* world);
    void AdvanceAll(cube::World* clockWorld);
    void ProcessKillList(
        cube::Game* game,
        cube::World* world,
        std::list<cube::ServerUpdates::SU_HitPacket>& hits,
        std::size_t* cursor,
        std::int64_t localId);
    void ClampCreature(cube::Creature* creature);
    void ClampWorld(cube::World* world);
    void NotifyFeed(cube::Game* game, const Record& record, float thirstBefore);
    void NotifyDeciles(cube::Game* game, Record& record);
    void NotifyThresholds(cube::Game* game, Record& record);
    void SyncDecileAfterFeed(Record& record);
    bool IsFeedTarget(cube::Creature* target) const;
    static float HpMultFrom(float thirst);
    static float ApMultFrom(float thirst);

    std::map<std::int64_t, Record> records_;
    // Separate hit cursors from lifesteal so this walk does not skip finishing blows.
    std::size_t hostCursor_ = 0;
    std::size_t clientCursor_ = 0;
    std::deque<std::uint64_t> recentHitKeys_;
    std::deque<std::int64_t> recentKillGuids_;
};
