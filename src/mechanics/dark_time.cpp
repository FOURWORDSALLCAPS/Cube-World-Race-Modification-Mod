#include "dark_time.h"
#include "../config/feature_config.h"
#include "../enums/races.h"

namespace {

// Dark-race combat phases from world clock hour (not wall clock).
constexpr int kDarkMorningStartHour = 5;
constexpr int kDarkDayStartHour = 9;
constexpr int kDarkEveningStartHour = 17;
constexpr int kDarkNightStartHour = 21;
constexpr float kDarkMorningCombatMult = 0.9f;
constexpr float kDarkDayCombatMult = 0.75f;
constexpr float kDarkEveningCombatMult = 1.1f;
constexpr float kDarkNightCombatMult = 1.25f;
constexpr float kMsPerHour = 3600000.f;

} // namespace

void DarkTime::Reset() {
    phase_ = Phase::Unknown;
    combatMult_ = 1.f;
}

float DarkTime::CombatMult() const {
    return combatMult_;
}

void DarkTime::Notify(cube::Game* game, Phase phase) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    switch (phase) {
    case Phase::Morning:
        game->PrintMessage(L"Morning weakens you (-10% combat).", 160, 100, 80);
        break;
    case Phase::Day:
        game->PrintMessage(L"Day weakens you (-25% combat).", 180, 80, 60);
        break;
    case Phase::Evening:
        game->PrintMessage(L"Evening strengthens you (+10% combat).", 140, 80, 160);
        break;
    case Phase::Night:
        game->PrintMessage(L"Night strengthens you (+25% combat).", 120, 60, 180);
        break;
    default:
        break;
    }
}

void DarkTime::Update(cube::Game* game, cube::Creature* player) {
    // Stat callbacks read this scale, so a disabled mechanic has to stay at 1.
    if (!FeatureConfig::Instance().Enabled(Feature::DarkTime)) {
        combatMult_ = 1.f;
        return;
    }
    if (!game || !player) {
        return;
    }
    // One scale for every dark-race creature this process simulates.
    // Zeroing it when the local player is human dropped the other player's night bonus.
    cube::World* clock = game->host.running ? &game->host.world : game->world;
    if (!clock) {
        return;
    }

    int hour = static_cast<int>(clock->GetTime() / kMsPerHour);
    if (hour < 0) {
        hour = 0;
    } else if (hour > 23) {
        hour = 23;
    }

    Phase phase = Phase::Night;
    float mult = kDarkNightCombatMult;
    if (hour >= kDarkMorningStartHour && hour < kDarkDayStartHour) {
        phase = Phase::Morning;
        mult = kDarkMorningCombatMult;
    } else if (hour >= kDarkDayStartHour && hour < kDarkEveningStartHour) {
        phase = Phase::Day;
        mult = kDarkDayCombatMult;
    } else if (hour >= kDarkEveningStartHour && hour < kDarkNightStartHour) {
        phase = Phase::Evening;
        mult = kDarkEveningCombatMult;
    }

    combatMult_ = mult;
    if (!IsDarkRace(player->entity_data.race)) {
        phase_ = phase;
        return;
    }
    if (phase != phase_) {
        phase_ = phase;
        Notify(game, phase);
    }
}
