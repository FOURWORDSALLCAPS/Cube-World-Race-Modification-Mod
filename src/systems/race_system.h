#pragma once
#include "../../CWSDK/cwsdk.h"
#include "../mechanics/dark_rest.h"
#include "../mechanics/dark_time.h"
#include "../mechanics/elf_mana_on_hit.h"
#include "../mechanics/vampire_bloodlust.h"
#include "../mechanics/vampire_lifesteal.h"
#include <cstdint>

class RaceSystem {
private:
    int currentRace = -1;

    cube::Creature* tickPlayer = nullptr;
    // Local creature identity for detecting character swaps without relying on id alone
    // (the game often reuses the same local id across characters).
    bool hasLocalPlayer = false;
    std::int64_t lastLocalPlayerId = 0;
    char lastLocalPlayerName[16] = {};
    // List clear empties the model; the drawn chat stays stale until SyncChatVisual.
    bool pendingChatVisualSync = false;

    DarkRest darkRest;
    DarkTime darkTime;
    VampireLifesteal lifesteal;
    VampireBloodlust bloodlust;
    ElfManaOnHit elfManaOnHit;

    void ClearSessionChat(cube::Game* game);
    void SyncChatVisual(cube::Game* game);
    void ResetMechanicState();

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
