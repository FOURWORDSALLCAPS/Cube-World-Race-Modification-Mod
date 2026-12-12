#include "mod.h"
#include "config/feature_config.h"

void Mod::Initialize() {
    // Flags are read before any hook runs, so a disabled mechanic never applies on the first frame.
    FeatureConfig::Instance().Load();

    if (!raceSystem) {
        raceSystem = new RaceSystem();
    }
    raceSystem->Initialize();

    if (!raceExpansionSystem) {
        raceExpansionSystem = new RaceExpansionSystem();
    }
    raceExpansionSystem->Initialize();
}

Mod::Mod()
    : raceSystem(nullptr)
    , raceExpansionSystem(nullptr) {
}

Mod::~Mod() {
    delete raceSystem;
    delete raceExpansionSystem;
}

void Mod::OnGameTick(cube::Game* game) {
    if (!game || !raceSystem) return;
    cube::Creature* player = game->GetPlayer();
    if (!player) {
        raceSystem->OnNoLocalPlayer(game);
        return;
    }
    raceSystem->Update(game, player);
}

void Mod::OnGetKeyboardState(BYTE* diKeys) {
    if (!raceSystem) return;
    raceSystem->OnGetKeyboardState(diKeys);
}

void Mod::OnCreatureHPCalculated(cube::Creature* creature, float* hp) {
    if (!raceSystem) return;
    raceSystem->OnHPCalculated(creature, hp);
}

void Mod::OnCreatureManaGenerationCalculated(cube::Creature* creature, float* manaGeneration) {
    if (!raceSystem) return;
    raceSystem->OnManaGenerationCalculated(creature, manaGeneration);
}

void Mod::OnCreatureAttackPowerCalculated(cube::Creature* creature, float* power) {
    if (!raceSystem) return;
    raceSystem->OnAttackPowerCalculated(creature, power);
}

void Mod::OnCreatureCriticalCalculated(cube::Creature* creature, float* critical) {
    if (!raceSystem) return;
    raceSystem->OnCriticalCalculated(creature, critical);
}

void Mod::OnCreatureHasteCalculated(cube::Creature* creature, float* haste) {
    if (!raceSystem) return;
    raceSystem->OnHasteCalculated(creature, haste);
}

void Mod::OnCreatureArmorCalculated(cube::Creature* creature, float* armor) {
    if (!raceSystem) return;
    raceSystem->OnArmorCalculated(creature, armor);
}

void Mod::OnCreatureSpellPowerCalculated(cube::Creature* creature, float* power) {
    if (!raceSystem) return;
    raceSystem->OnSpellPowerCalculated(creature, power);
}

void Mod::OnCreatureRegenerationCalculated(cube::Creature* creature, float* regen) {
    if (!raceSystem) return;
    raceSystem->OnRegenerationCalculated(creature, regen);
}
