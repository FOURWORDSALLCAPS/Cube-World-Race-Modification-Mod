#include "race_system.h"
#include "../memory_helper.h"
#include "../hooks/on_swim_movement.h"

cube::Creature* g_swimPlayer = nullptr;
float g_swimMult = 1.0f;


void RaceSystem::Update(cube::Game* game, cube::Creature* player) {
    if (player->entity_data.race != currentRace) {
        currentRace = player->entity_data.race;
        ApplyStaminaCostPatch(player);
    }
    ApplyAppearance(player);
    UpdateSwimMovementBoost(game, player);
}


bool RaceSystem::IsPlayerInWater(cube::Game* game, cube::Creature* player) {
    if (!game || !game->world || !player) return false;

    const auto& pos = player->entity_data.position;
    int64_t bx = pydiv(pos.x, cube::DOTS_PER_BLOCK);
    int64_t by = pydiv(pos.y, cube::DOTS_PER_BLOCK);
    int64_t bz = pydiv(pos.z, cube::DOTS_PER_BLOCK);

    auto isWaterType = [](cube::Block::Type type) {
        return type == cube::Block::Water || type == cube::Block::Wet;
    };

    // entity_data.position is the body center, not feet.
    // Surface swim / dive: center (or just above) is in water.
    // Boat: center sits in air above the water; only the cell below is water.
    cube::Block atCenter = game->world->GetBlockInterpolated(LongVector3(bx, by, bz));
    if (isWaterType(atCenter.type)) return true;

    cube::Block above = game->world->GetBlockInterpolated(LongVector3(bx, by, bz + 1));
    return isWaterType(above.type);
}

bool RaceSystem::IsPlayerOnBoat(cube::Game* game, cube::Creature* player) {
    if (!player) return false;

    // CE 1.0.0-1: current_animation_state_id is 64 on boat, 0 when swimming / on land.
    if (player->animation_state.current_animation_state_id == 64) {
        return true;
    }

    if ((player->entity_data.binary_toggles & 0x2000) != 0) {
        return true;
    }

    return false;
}

void RaceSystem::UpdateSwimMovementBoost(cube::Game* game, cube::Creature* player) {
    g_swimPlayer = player;

    float mult = GetSwimSpeedMult(player->entity_data.race);
    if (mult != 1.0f && IsPlayerInWater(game, player) && !IsPlayerOnBoat(game, player)) {
        g_swimMult = mult;
    } else {
        g_swimMult = 1.0f;
    }
}

void RaceSystem::ApplyAppearance(cube::Creature* player) {
    Race race = (Race)currentRace;

    switch (race) {
        case Race::ORK:
            if (player->entity_data.appearance.graphics_scale != 1.5f) {
                player->entity_data.appearance.graphics_scale = 1.5f;
                player->entity_data.appearance.hitbox_scale = 1.5f;
                player->entity_data.appearance.physics_scale = 3.3f;
            }
            break;

        case Race::GOBLIN:
            if (player->entity_data.appearance.graphics_scale != 0.7f) {
                player->entity_data.appearance.graphics_scale = 0.7f;
                player->entity_data.appearance.hitbox_scale = 0.7f;
                player->entity_data.appearance.physics_scale = 1.555f;
            }
            break;

        default:
            break;
    }
}

bool IsPlayer(cube::Creature* creature) {
    return creature->entity_data.classType >= 1 &&
        creature->entity_data.classType <= 4 &&
        creature->entity_data.hostility_type == 0;
}

float RaceSystem::GetHpMult(unsigned int race, unsigned char classType) {
    switch ((Race)race) {
    case Race::ELF:     return (classType == 3) ? 1.0f : 0.85f;
    case Race::HUMAN:   return 1.1f;
    case Race::GOBLIN:  return 0.5f;
    case Race::LIZARDMAN: return 1.0f;
    case Race::DWARF:   return 1.0f;
    case Race::ORK:     return 1.3f;
    case Race::FROGMAN: return 1.0f;
    case Race::UNDEAD:  return 0.75f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetArmorMult(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:  return 0.8f;
    case Race::DWARF:   return 1.3f;
    case Race::FROGMAN: return 0.85f;
    case Race::UNDEAD:  return 0.75f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetAttackPowerMult(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:  return 0.8f;
    case Race::ORK:     return 1.4f;
    case Race::UNDEAD:  return 1.2f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetSpellPowerMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ELF:     return 1.3f;
    case Race::FROGMAN: return 1.3f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetCritMult(unsigned int race) {
    switch ((Race)race) {
    case Race::LIZARDMAN: return 1.2f;
    case Race::UNDEAD:    return 1.2f;
    default:              return 1.0f;
    }
}

float RaceSystem::GetHasteMult(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:  return 1.3f;
    case Race::DWARF:   return 0.8f;
    case Race::ORK:     return 0.8f;
    case Race::UNDEAD:  return 1.2f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetRegenMult(unsigned int race) {
    switch ((Race)race) {
    case Race::HUMAN:   return 1.2f;
    case Race::ORK:     return 0.7f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetManaGenMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ELF:     return 1.5f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetSwimSpeedMult(unsigned int race) {
    // Female variants use base race id + 1.
    switch ((Race)race) {
    case Race::LIZARDMAN:
    case (Race)((unsigned int)Race::LIZARDMAN + 1):
        return 2.0f;   // +100% swim speed
    case Race::FROGMAN:
    case (Race)((unsigned int)Race::FROGMAN + 1):
        return 2.5f;   // +150% swim speed
    default:
        return 1.0f;
    }
}

float RaceSystem::GetClimbSpeedMult(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:  return 1.5f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetClimbStaminaCostMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ORK:     return 0.5f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetRollStaminaCostMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ORK:     return 0.5f;
    default:            return 1.0f;
    }
}

float RaceSystem::GetDiveStaminaCostMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ORK:     return 0.5f;
    default:            return 1.0f;
    }
}

void RaceSystem::OnHPCalculated(cube::Creature* creature, float* hp) {
    if (IsPlayer(creature)) {
        *hp *= GetHpMult(creature->entity_data.race, creature->entity_data.classType);
    }
}

void RaceSystem::OnArmorCalculated(cube::Creature* creature, float* armor) {
    if (IsPlayer(creature)) {
        *armor *= GetArmorMult(creature->entity_data.race);
    }
}

void RaceSystem::OnAttackPowerCalculated(cube::Creature* creature, float* power) {
    if (IsPlayer(creature)) {
        *power *= GetAttackPowerMult(creature->entity_data.race);
    }
}

void RaceSystem::OnSpellPowerCalculated(cube::Creature* creature, float* power) {
    if (IsPlayer(creature)) {
        if (creature->entity_data.classType == 3 || creature->entity_data.race == 13) {
            *power *= GetSpellPowerMult(creature->entity_data.race);
        }
    }
}

void RaceSystem::OnCriticalCalculated(cube::Creature* creature, float* critical) {
    if (IsPlayer(creature)) {
        *critical *= GetCritMult(creature->entity_data.race);
    }
}

void RaceSystem::OnHasteCalculated(cube::Creature* creature, float* haste) {
    if (IsPlayer(creature)) {
        *haste *= GetHasteMult(creature->entity_data.race);
    }
}

void RaceSystem::OnRegenerationCalculated(cube::Creature* creature, float* regen) {
    if (IsPlayer(creature)) {
        *regen *= GetRegenMult(creature->entity_data.race);
    }
}

void RaceSystem::OnManaGenerationCalculated(cube::Creature* creature, float* manaGen) {
    if (IsPlayer(creature)) {
        *manaGen *= GetManaGenMult(creature->entity_data.race);
    }
}

void RaceSystem::Initialize() {
    uint64_t base = MemoryHelper::GetCubeBase();

    unsigned char rollBytes[] = { 0xF3, 0x44, 0x0F, 0x10, 0x2D, 0x31, 0x2D, 0x19, 0x00 };
    void* rollAddr = (void*)(base + 0x2DF4CE);
    MemoryHelper::PatchMemory(rollAddr, rollBytes, sizeof(rollBytes));

    unsigned char diveBytes[] = { 0xF3, 0x44, 0x0F, 0x10, 0x1D, 0x01, 0x2C, 0x19, 0x00 };
    void* diveAddr = (void*)(base + 0x2DF616);
    MemoryHelper::PatchMemory(diveAddr, diveBytes, sizeof(diveBytes));

    // Movement position delta hook — Cubeworld 1.0.0-1 RVA only.
    InitializeSwimMovementHook();
}

void RaceSystem::ApplyStaminaCostPatch(cube::Creature* player) {
    uint64_t base = MemoryHelper::GetCubeBase();

    float* costAddr = (float*)(base + 0x472208);
    float newClimbCost = 0.00025f * GetClimbStaminaCostMult(player->entity_data.race);
    MemoryHelper::PatchMemory(costAddr, newClimbCost);

    float* rollCostAddr = (float*)(base + 0x4AC95C);
    float newRollCost = 0.25f * GetRollStaminaCostMult(player->entity_data.race);
    MemoryHelper::PatchMemory(rollCostAddr, newRollCost);

    float* diveCostAddr = (float*)(base + 0x472220);
    float newDiveCost = 0.001f * GetDiveStaminaCostMult(player->entity_data.race);
    MemoryHelper::PatchMemory(diveCostAddr, newDiveCost);
}
