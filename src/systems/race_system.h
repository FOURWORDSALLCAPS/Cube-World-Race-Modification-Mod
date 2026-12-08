#pragma once
#include "../../CWSDK/cwsdk.h"
#include "../enums/races.h"
#include "../enums/classes.h"
#include "../enums/npc_class_types.h"
#include "../enums/weapon_types.h"
#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>

class RaceSystem {
private:
    int currentRace = -1;

    // Last known day/time. If a dark-race character starts sleeping or pays an innkeeper,
    // we snap the clock back to this sample so the night/day skip never sticks.
    bool hasTimeSample = false;
    int lastWorldDay = 0;
    float lastWorldTimeMs = 0.f;

    cube::Game* tickGame = nullptr;
    cube::Creature* tickPlayer = nullptr;
    // Local creature identity for detecting character swaps without relying on id alone
    // (the game often reuses the same local id across characters).
    bool hasLocalPlayer = false;
    std::int64_t lastLocalPlayerId = 0;
    char lastLocalPlayerName[16] = {};
    // List clear empties the model; the drawn chat stays stale until SyncChatVisual.
    bool pendingChatVisualSync = false;
    // Set when we want to swallow the Use key near an innkeeper this frame.
    bool blockInnkeeperUseKey = false;
    // Rising-edge guard so the refuse chat line is not spammed while Use is held.
    bool prevInnkeeperUsePressed = false;
    // True while we are forcing EndTalk on an already-open inn dialog (one refuse line).
    bool innkeeperDialogRefusePrinted = false;

    // How far we have already read into each hit list, plus recent packet fingerprints
    // so the same hit is not applied twice if it sits in the queue for multiple frames.
    std::size_t hostHitListCursor = 0;
    std::size_t clientHitListCursor = 0;
    std::deque<std::uint64_t> recentHitKeys;

    // Hunger 0…1 for Vampire. Own abs-time sample — must not share the sleep/inn rewind cache.
    float bloodlustThirst = 0.f;
    bool bloodlustHasAbsSample = false;
    float bloodlustLastAbsMs = 0.f;
    // Separate hit cursors from lifesteal so its list walk does not skip finishing blows.
    std::size_t bloodlustHostHitCursor = 0;
    std::size_t bloodlustClientHitCursor = 0;
    std::deque<std::uint64_t> recentBloodlustHitKeys;
    std::deque<std::int64_t> recentKillGuids;
    // Last announced 10% hunger step; lowered on feed so rising chat can fire again.
    int bloodlustLastReportedDecile = 0;
    bool bloodlustChatHalf = false;
    bool bloodlustChatHigh = false;
    bool bloodlustChatFull = false;

    // AP / spell / haste scale for dark races; refreshed each tick from world clock hours.
    enum class DarkTimePhase {
        Unknown = -1,
        Morning = 0,
        Day = 1,
        Evening = 2,
        Night = 3,
    };
    DarkTimePhase darkTimePhase = DarkTimePhase::Unknown;
    float darkTimeCombatMult = 1.f;

    enum class OnHitResource {
        Health,
        Mana,
    };

    void ApplyAppearance(cube::Creature* player);
    void UpdateSwimMovementBoost(cube::Game* game, cube::Creature* player);
    void ApplyStaminaCostPatch(cube::Creature* player);
    void BlockTimeSkipIfDark(cube::Game* game, cube::Creature* player);
    void ForbidInnKeeperDialogIfDark(cube::Game* game, cube::Creature* player);
    void PrintInnKeeperRefuseMessage(cube::Game* game);
    void ClearSessionChat(cube::Game* game);
    void SyncChatVisual(cube::Game* game);
    void UpdateDarkTimeCombat(cube::Game* game, cube::Creature* player);
    void NotifyDarkTimePhase(cube::Game* game, DarkTimePhase phase);
    void UpdateVampireLifesteal(cube::Game* game, cube::Creature* player);
    void UpdateVampireBloodlust(cube::Game* game, cube::Creature* player);
    void ResetBloodlustState();
    void AdvanceBloodlustThirst(cube::Game* game);
    void ProcessBloodlustKillList(
        cube::Game* game,
        cube::Creature* player,
        cube::World* world,
        std::list<cube::ServerUpdates::SU_HitPacket>& hits,
        std::size_t* cursor);
    void NotifyBloodlustFeed(cube::Game* game, float thirstBefore);
    void NotifyBloodlustDeciles(cube::Game* game);
    void NotifyBloodlustThresholds(cube::Game* game);
    void SyncBloodlustDecileAfterFeed();
    void UpdateElfManaOnHit(cube::Game* game, cube::Creature* player);
    void ProcessOnHitResourceList(
        cube::Creature* player,
        std::list<cube::ServerUpdates::SU_HitPacket>& hits,
        std::size_t* cursor,
        OnHitResource resource,
        float ratio);
    bool IsPhysicalMeleeLoadout(cube::Creature* player) const;
    bool IsPhysicalRangedLoadout(cube::Creature* player) const;
    float GetVampireLifestealRatio(cube::Creature* player) const;
    bool IsSleeping(cube::Creature* player) const;
    bool IsInteractingWithInnKeeper(cube::Game* game) const;
    bool IsNearInnKeeper(cube::Game* game, cube::Creature* player) const;
    bool IsBloodlustFeedTarget(cube::Creature* target) const;

    bool IsPlayerInWater(cube::Game* game, cube::Creature* player);
    bool IsPlayerOnBoat(cube::Game* game, cube::Creature* player);

    float GetBloodlustHpMult() const;
    float GetBloodlustApMult() const;
    float GetDarkTimeCombatMult() const;
    float GetHpMult(unsigned int race, unsigned char classType);
    float GetArmorMult(unsigned int race);
    float GetAttackPowerMult(unsigned int race);
    float GetSpellPowerMult(unsigned int race);
    float GetCritMult(unsigned int race);
    float GetHasteMult(unsigned int race);
    float GetRegenMult(unsigned int race);
    float GetManaGenMult(unsigned int race, unsigned char classType);
    float GetSwimSpeedMult(unsigned int race);
    float GetClimbSpeedMult(unsigned int race);
    float GetClimbStaminaCostMult(unsigned int race);
    float GetRollStaminaCostMult(unsigned int race);
    float GetDiveStaminaCostMult(unsigned int race);

public:
    void Update(cube::Game* game, cube::Creature* player);
    // No local creature this tick (menu / character select) — clear session chat.
    void OnNoLocalPlayer(cube::Game* game);
    void OnGetKeyboardState(BYTE* diKeys);

    void Initialize();
    void OnHPCalculated(cube::Creature* creature, float* hp);
    void OnArmorCalculated(cube::Creature* creature, float* armor);
    void OnAttackPowerCalculated(cube::Creature* creature, float* power);
    void OnSpellPowerCalculated(cube::Creature* creature, float* power);
    void OnCriticalCalculated(cube::Creature* creature, float* critical);
    void OnHasteCalculated(cube::Creature* creature, float* haste);
    void OnRegenerationCalculated(cube::Creature* creature, float* regen);
    void OnManaGenerationCalculated(cube::Creature* creature, float* manaGen);
};
