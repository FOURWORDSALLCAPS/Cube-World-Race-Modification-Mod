#include "race_system.h"
#include "../config/feature_config.h"
#include "../enums/classes.h"
#include "../enums/races.h"
#include "../hooks/on_dwarf_gold_drop.h"
#include "../hooks/on_lamp_diameter.h"
#include "../mechanics/appearance.h"
#include "../mechanics/player.h"
#include "../mechanics/racial_stats.h"
#include "../mechanics/stamina_cost.h"
#include "../mechanics/swim_boost.h"
#include "../mechanics/vampire_flight_jump.h"
#include <cstring>

void RaceSystem::ResetMechanicState() {
    darkRest.ResetTimeSample();
    lifesteal.Reset();
    elfManaOnHit.Reset();
    bloodlust.Reset();
    darkTime.Reset();
    VampireFlightJump::Reset();
}

void RaceSystem::OnNoLocalPlayer(cube::Game* game) {
    tickPlayer = nullptr;
    darkRest.NoteGame(game);
    if (!hasLocalPlayer) {
        return;
    }
    ClearSessionChat(game);
    hasLocalPlayer = false;
    lastLocalPlayerId = 0;
    std::memset(lastLocalPlayerName, 0, sizeof(lastLocalPlayerName));
    currentRace = -1;
    ResetMechanicState();
}

void RaceSystem::Update(cube::Game* game, cube::Creature* player) {
    tickPlayer = player;
    darkRest.BeginTick(game);

    // Name check covers swaps where local id did not change and we missed a null-player tick.
    const bool identityChanged = !hasLocalPlayer
        || player->id != lastLocalPlayerId
        || std::memcmp(player->entity_data.name, lastLocalPlayerName, sizeof(lastLocalPlayerName)) != 0;
    if (identityChanged) {
        if (hasLocalPlayer) {
            ClearSessionChat(game);
        }
        hasLocalPlayer = true;
        lastLocalPlayerId = player->id;
        std::memcpy(lastLocalPlayerName, player->entity_data.name, sizeof(lastLocalPlayerName));
        currentRace = -1;
    }

    if (pendingChatVisualSync) {
        SyncChatVisual(game);
    }

    if (player->entity_data.race != static_cast<unsigned int>(currentRace)) {
        currentRace = player->entity_data.race;
        StaminaCost::Apply(player);
        ResetMechanicState();
    }
    Appearance::Apply(player);
    SwimBoost::Update(game, player);
    darkRest.Update(game, player);
    darkTime.Update(game, player);
    lifesteal.Update(game, player);
    bloodlust.Update(game, player);
    elfManaOnHit.Update(game, player);
    VampireFlightJump::Update(game, player);
}

void RaceSystem::ClearSessionChat(cube::Game* game) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    // Chat log is shared for the whole client session; wipe it on character leave/swap.
    auto& sections = game->gui.chat_widget->message_sections;
    for (auto& section : sections) {
        section.clear();
    }
    sections.clear();
    pendingChatVisualSync = true;
}

void RaceSystem::SyncChatVisual(cube::Game* game) {
    if (!game || !game->gui.chat_widget) {
        pendingChatVisualSync = false;
        return;
    }
    cube::ChatWidget* chat = game->gui.chat_widget;
    auto& sections = chat->message_sections;
    for (auto& section : sections) {
        section.clear();
    }
    sections.clear();

    // PrintMessage rebuilds the drawn log from the list. Empty nudge, then clear again + Draw
    // so the player does not keep seeing the previous character's lines until the next pickup.
    chat->PrintMessage(L"");
    for (auto& section : sections) {
        section.clear();
    }
    sections.clear();
    chat->Draw();
    pendingChatVisualSync = false;
}

void RaceSystem::OnGetKeyboardState(BYTE* diKeys) {
    darkRest.OnGetKeyboardState(diKeys);
    VampireFlightJump::OnKeyboard(diKeys);
}

void RaceSystem::OnHPCalculated(cube::Creature* creature, float* hp) {
    if (!IsPlayer(creature)) {
        return;
    }
    *hp *= RacialStats::Hp(creature->entity_data.race, creature->entity_data.classType);
    // Thirst is tracked only for the local Vampire — do not apply it to other players.
    if (FeatureConfig::Instance().Enabled(Feature::VampireBloodlust)
        && tickPlayer && creature == tickPlayer && IsVampire(creature->entity_data.race)) {
        *hp *= bloodlust.HpMult();
    }
}

void RaceSystem::OnArmorCalculated(cube::Creature* creature, float* armor) {
    if (IsPlayer(creature)) {
        *armor *= RacialStats::Armor(creature->entity_data.race);
    }
}

void RaceSystem::OnAttackPowerCalculated(cube::Creature* creature, float* power) {
    if (!IsPlayer(creature)) {
        return;
    }
    *power *= RacialStats::AttackPower(creature->entity_data.race);
    if (FeatureConfig::Instance().Enabled(Feature::DarkTime) && IsDarkRace(creature->entity_data.race)) {
        *power *= darkTime.CombatMult();
    }
    if (FeatureConfig::Instance().Enabled(Feature::VampireBloodlust)
        && tickPlayer && creature == tickPlayer && IsVampire(creature->entity_data.race)) {
        *power *= bloodlust.ApMult();
    }
}

void RaceSystem::OnSpellPowerCalculated(cube::Creature* creature, float* power) {
    if (!IsPlayer(creature)) {
        return;
    }
    const unsigned int race = creature->entity_data.race;
    const bool elf = IsElf(race);
    const bool frogman = race == (unsigned int)Race::FROGMAN || race == (unsigned int)Race::FROGMAN + 1;
    // Elf spell power is Mage-only; Frogman gets it on any class.
    if ((elf && creature->entity_data.classType == (unsigned char)Class::MAGE) || frogman) {
        *power *= RacialStats::SpellPower(race);
    }
    if (FeatureConfig::Instance().Enabled(Feature::DarkTime) && IsDarkRace(race)) {
        *power *= darkTime.CombatMult();
    }
}

void RaceSystem::OnCriticalCalculated(cube::Creature* creature, float* critical) {
    if (IsPlayer(creature)) {
        *critical *= RacialStats::Crit(creature->entity_data.race);
    }
}

void RaceSystem::OnHasteCalculated(cube::Creature* creature, float* haste) {
    if (!IsPlayer(creature)) {
        return;
    }
    *haste *= RacialStats::Haste(creature->entity_data.race);
    if (FeatureConfig::Instance().Enabled(Feature::DarkTime) && IsDarkRace(creature->entity_data.race)) {
        *haste *= darkTime.CombatMult();
    }
}

void RaceSystem::OnRegenerationCalculated(cube::Creature* creature, float* regen) {
    if (IsPlayer(creature)) {
        *regen *= RacialStats::Regen(creature->entity_data.race);
    }
}

void RaceSystem::OnManaGenerationCalculated(cube::Creature* creature, float* manaGen) {
    if (IsPlayer(creature)) {
        *manaGen *= RacialStats::ManaGen(creature->entity_data.race, creature->entity_data.classType);
    }
}

void RaceSystem::Initialize() {
    StaminaCost::Install();
    SwimBoost::Install();
    InitializeLampDiameterHook();
    InitializeDwarfGoldDropHook();
}
