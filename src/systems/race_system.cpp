#include "race_system.h"
#include "../memory_helper.h"
#include "../hooks/on_swim_movement.h"
#include <cmath>
#include <cstring>

cube::Creature* g_swimPlayer = nullptr;
float g_swimMult = 1.0f;

namespace {
constexpr float kVampireLifestealRatio = 0.15f;
constexpr std::size_t kMaxRecentLifestealKeys = 64;
// Alpha/cuwo hit types: HIT_NORMAL=0, HIT_BLOCK=1, HIT_MISS=3, HIT_ABSORB=5.
constexpr uint8_t kHitTypeNormal = 0;

float HitPacketDamage(const cube::ServerUpdates::SU_HitPacket& hit) {
    float asFloat = 0.f;
    std::memcpy(&asFloat, &hit.damage_value, sizeof(asFloat));
    if (std::isfinite(asFloat) && std::fabs(asFloat) >= 0.01f && std::fabs(asFloat) < 1.0e6f) {
        return asFloat;
    }
    return static_cast<float>(hit.damage_value);
}

std::uint64_t MakeHitKey(const cube::ServerUpdates::SU_HitPacket& hit) {
    // Cheap fingerprint — enough to skip re-processing the same queued packet.
    std::uint64_t h = static_cast<std::uint64_t>(hit.damage_from_guid);
    h ^= static_cast<std::uint64_t>(hit.damage_to_guid) * 0x9E3779B97F4A7C15ULL;
    h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(hit.damage_value)) << 1;
    h ^= static_cast<std::uint64_t>(hit.some_pos.x) * 0xC2B2AE3D27D4EB4FULL;
    h ^= static_cast<std::uint64_t>(hit.some_pos.y) << 7;
    h ^= static_cast<std::uint64_t>(hit.some_pos.z) << 13;
    return h;
}
} // namespace

void RaceSystem::Update(cube::Game* game, cube::Creature* player) {
    tickGame = game;
    tickPlayer = player;
    blockInnkeeperUseKey = false;

    if (player->entity_data.race != currentRace) {
        currentRace = player->entity_data.race;
        ApplyStaminaCostPatch(player);
        hasTimeSample = false;
        hostHitListCursor = 0;
        clientHitListCursor = 0;
        recentLifestealKeys.clear();
    }
    ApplyAppearance(player);
    UpdateSwimMovementBoost(game, player);
    BlockTimeSkipIfDark(game, player);
    ForbidInnKeeperDialogIfDark(game, player);
    UpdateVampireLifesteal(game, player);
}

// CE 1.0.0-1: bed/bedroll sleep pose. Boat is 64 — do not collide.
static constexpr int kSleepAnimationStateId = 56;
static constexpr int64_t kInnKeeperBlockRangeDots = 4 * (int64_t)cube::DOTS_PER_BLOCK;

bool RaceSystem::IsSleeping(cube::Creature* player) const {
    if (!player) return false;
    return player->animation_state.current_animation_state_id == kSleepAnimationStateId;
}

bool RaceSystem::IsInteractingWithInnKeeper(cube::Game* game) const {
    if (!game) return false;
    // gijsgroenewegen/CWSDK Game.h: field_1EA0 = class type of shopkeeper.
    return game->field_1EA0 == (int)NpcClassType::InnKeeper;
}

bool RaceSystem::IsNearInnKeeper(cube::Game* game, cube::Creature* player) const {
    if (!game || !game->world || !player) return false;

    const auto& ppos = player->entity_data.position;
    for (cube::Creature* creature : game->world->creatures) {
        if (!creature) continue;
        if (creature->entity_data.classType != (unsigned char)NpcClassType::InnKeeper) {
            continue;
        }
        const auto& cpos = creature->entity_data.position;
        const int64_t dx = cpos.x - ppos.x;
        const int64_t dy = cpos.y - ppos.y;
        const int64_t dz = cpos.z - ppos.z;
        if (dx <= kInnKeeperBlockRangeDots && dx >= -kInnKeeperBlockRangeDots
            && dy <= kInnKeeperBlockRangeDots && dy >= -kInnKeeperBlockRangeDots
            && dz <= kInnKeeperBlockRangeDots && dz >= -kInnKeeperBlockRangeDots) {
            return true;
        }
    }
    return false;
}

void RaceSystem::ForbidInnKeeperDialogIfDark(cube::Game* game, cube::Creature* player) {
    if (!game || !player || !IsDarkRace(player->entity_data.race)) {
        return;
    }

    // Prevent opening: suppress Use while looking at a creature near an innkeeper.
    if (game->looking_at_creature && IsNearInnKeeper(game, player)) {
        blockInnkeeperUseKey = true;
    }

    if (!IsInteractingWithInnKeeper(game)) {
        return;
    }

    // Dialog already open — force close and undo any time skip from payment.
    player->interactions.push_back(cube::Interaction(cube::Interaction::EndTalk));
    game->field_1EA0 = 0;
    game->field_1E98 = 0;

    if (hasTimeSample && game->world) {
        game->world->state.day = lastWorldDay;
        game->world->SetTime(lastWorldTimeMs);
    }
}

void RaceSystem::OnGetKeyboardState(BYTE* diKeys) {
    if (!blockInnkeeperUseKey || !diKeys || !tickGame) return;

    auto clearKey = [&](int32_t dik) {
        if (dik >= 0 && dik < 256) {
            diKeys[dik] &= (BYTE)~0x80;
        }
    };
    clearKey(tickGame->controls.button_use);
    clearKey(tickGame->controls.button_use_2);
}

void RaceSystem::BlockTimeSkipIfDark(cube::Game* game, cube::Creature* player) {
    if (!game || !game->world || !player) return;

    const int day = game->world->state.day;
    const float timeMs = game->world->GetTime();

    if (!IsDarkRace(player->entity_data.race)) {
        hasTimeSample = true;
        lastWorldDay = day;
        lastWorldTimeMs = timeMs;
        return;
    }

    if (!hasTimeSample) {
        hasTimeSample = true;
        lastWorldDay = day;
        lastWorldTimeMs = timeMs;
        return;
    }

    if (IsSleeping(player)) {
        player->animation_state.current_animation_state_id = 0;
        player->animation_state.current_animation_state_timer = 0;
        game->world->state.day = lastWorldDay;
        game->world->SetTime(lastWorldTimeMs);
        return;
    }

    lastWorldDay = day;
    lastWorldTimeMs = timeMs;
}

bool RaceSystem::IsPhysicalMeleeLoadout(cube::Creature* player) const {
    if (!player) return false;

    const cube::Item& right = player->entity_data.equipment.weapon_right;
    const cube::Item& left = player->entity_data.equipment.weapon_left;

    // Empty hands — vanilla punch / unarmed.
    if (right.category == 0 && left.category == 0) {
        return true;
    }

    if (right.category == WeaponCategory::Weapons) {
        if (IsPhysicalMeleeWeaponId(right.id)) {
            return true;
        }
        // Sword-and-board style: shield in main slot, melee in offhand.
        if (right.id == WeaponId::Shield && left.category == WeaponCategory::Weapons) {
            return IsPhysicalMeleeWeaponId(left.id);
        }
        return false;
    }

    if (left.category == WeaponCategory::Weapons) {
        return IsPhysicalMeleeWeaponId(left.id);
    }

    return false;
}

void RaceSystem::UpdateVampireLifesteal(cube::Game* game, cube::Creature* player) {
    if (!game || !player || !IsVampire(player->entity_data.race)) {
        return;
    }
    if (!IsPhysicalMeleeLoadout(player)) {
        return;
    }

    // Host world owns combat simulation in single-player; client world may mirror packets.
    ProcessVampireHitList(player, game->host.world.server_updates.hit_packet_list, &hostHitListCursor);
    if (game->world) {
        ProcessVampireHitList(player, game->world->server_updates.hit_packet_list, &clientHitListCursor);
    }
}

void RaceSystem::ProcessVampireHitList(
    cube::Creature* player,
    std::list<cube::ServerUpdates::SU_HitPacket>& hits,
    std::size_t* cursor) {
    if (!player || !cursor) return;

    const std::size_t size = hits.size();
    if (size < *cursor) {
        *cursor = 0;
    }

    std::size_t index = 0;
    for (const cube::ServerUpdates::SU_HitPacket& hit : hits) {
        if (index++ < *cursor) {
            continue;
        }

        if (hit.damage_from_guid != player->id) {
            continue;
        }
        if (hit.damage_to_guid == 0 || hit.damage_to_guid == player->id) {
            continue;
        }
        if (hit.some_hit_type_byte != kHitTypeNormal) {
            continue;
        }

        const float damage = HitPacketDamage(hit);
        if (!(damage > 0.f)) {
            continue;
        }

        const std::uint64_t key = MakeHitKey(hit);
        bool seen = false;
        for (std::uint64_t recent : recentLifestealKeys) {
            if (recent == key) {
                seen = true;
                break;
            }
        }
        if (seen) {
            continue;
        }
        recentLifestealKeys.push_back(key);
        while (recentLifestealKeys.size() > kMaxRecentLifestealKeys) {
            recentLifestealKeys.pop_front();
        }

        const float heal = damage * kVampireLifestealRatio;
        if (heal <= 0.f) {
            continue;
        }

        // Avoid Windows min() macro clash with std::min (minwindef.h).
        const float maxHp = player->GetMaxHP();
        const float nextHp = player->entity_data.HP + heal;
        player->entity_data.HP = (nextHp < maxHp) ? nextHp : maxHp;
    }

    *cursor = size;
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
