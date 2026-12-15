#include "vampire_lifesteal.h"
#include "../config/feature_config.h"
#include "../enums/races.h"

namespace {

constexpr float kFurySeconds = 8.f;
constexpr float kFuryRefreshAt = 3.f;
constexpr std::uint32_t kFuryRetryMs = 1000;
// Horizontal reach in blocks. Vertical band is shorter so overhead birds do not arm forever.
constexpr int kThreatBlocks = 12;
constexpr int kThreatVerticalBlocks = 8;
constexpr std::uint32_t kThreatLingerMs = 3000;
constexpr int64_t kThreatReach = static_cast<int64_t>(kThreatBlocks) * cube::DOTS_PER_BLOCK;
constexpr int64_t kThreatHeight = static_cast<int64_t>(kThreatVerticalBlocks) * cube::DOTS_PER_BLOCK;

bool IsVampireBody(cube::Creature* creature) {
    if (!creature) {
        return false;
    }
    const unsigned char classType = creature->entity_data.classType;
    if (classType < 1 || classType > 4) {
        return false;
    }
    return IsVampire(creature->entity_data.race);
}

// hostility_type: 0 player, 1 hostile, 2 passive, 6 pet (MegaMod EntityBehaviour).
constexpr char kHostilityHostile = 1;

// Owner → live pet id (CWSDK pet_id; was raw +0x9D8 / CWTCore pet_guid).
std::int64_t OwnedPetId(cube::Creature* owner) {
    if (!owner) {
        return 0;
    }
    return owner->pet_id;
}

bool IsThreat(cube::Creature* creature, std::int64_t ignorePetId) {
    if (!creature) {
        return false;
    }
    if (creature->entity_data.HP <= 0.f) {
        return false;
    }
    if (ignorePetId != 0 && creature->id == ignorePetId) {
        return false;
    }
    // Pets / passive / town NPCs must not arm the leech buff.
    return creature->entity_data.hostility_type == kHostilityHostile;
}

bool InThreatRange(const LongVector3& from, const LongVector3& to) {
    const int64_t dx = to.x - from.x;
    const int64_t dy = to.y - from.y;
    const int64_t dz = to.z - from.z;
    if (dz > kThreatHeight || dz < -kThreatHeight) {
        return false;
    }
    if (dx > kThreatReach || dx < -kThreatReach || dy > kThreatReach || dy < -kThreatReach) {
        return false;
    }
    return dx * dx + dy * dy <= kThreatReach * kThreatReach;
}

bool WorldHasThreat(cube::World* world, cube::Creature* vampire) {
    if (!world || !vampire) {
        return false;
    }
    const LongVector3& origin = vampire->entity_data.position;
    const std::int64_t petId = OwnedPetId(vampire);
    auto consider = [&](cube::Creature* other) {
        if (!other || other == vampire || other->id == vampire->id) {
            return false;
        }
        return IsThreat(other, petId) && InThreatRange(origin, other->entity_data.position);
    };
    if (consider(world->local_creature)) {
        return true;
    }
    for (cube::Creature* other : world->creatures) {
        if (consider(other)) {
            return true;
        }
    }
    return false;
}

// Remember the last moment a hostile was in range, so one step out of reach
// does not drop the heal in the middle of a swing.
bool ThreatIsFresh(std::int64_t id, bool threatenedNow) {
    struct Mark {
        std::int64_t id = 0;
        std::uint32_t tick = 0;
    };
    static Mark marks[32] = {};
    const std::uint32_t now = GetTickCount();
    Mark* slot = nullptr;
    Mark* empty = nullptr;
    for (Mark& mark : marks) {
        if (mark.id == id) {
            slot = &mark;
            break;
        }
        if (!empty && mark.id == 0) {
            empty = &mark;
        }
    }
    if (!slot) {
        slot = empty ? empty : &marks[static_cast<std::size_t>(id) % 32];
        slot->id = id;
        slot->tick = 0;
    }
    if (threatenedNow) {
        slot->tick = now;
        return true;
    }
    return slot->tick != 0 && static_cast<std::uint32_t>(now - slot->tick) < kThreatLingerMs;
}

bool RefreshFury(cube::Creature* creature) {
    bool found = false;
    for (cube::Creature::Buff& buff : creature->buffs) {
        if (buff.type != cube::Creature::Buff::AuraWarFrenzy) {
            continue;
        }
        if (buff.time_remaining < kFuryRefreshAt) {
            buff.time_remaining = kFurySeconds;
        }
        found = true;
    }
    return found;
}

void StripFury(cube::Creature* creature) {
    auto& buffs = creature->buffs;
    for (auto it = buffs.begin(); it != buffs.end();) {
        if (it->type == cube::Creature::Buff::AuraWarFrenzy) {
            it = buffs.erase(it);
        } else {
            ++it;
        }
    }
}

bool RecentlyArmed(std::int64_t id) {
    struct Attempt {
        std::int64_t id = 0;
        std::uint32_t tick = 0;
    };
    static Attempt attempts[16] = {};
    static int next = 0;
    const std::uint32_t now = GetTickCount();
    for (const Attempt& attempt : attempts) {
        if (attempt.id == id && static_cast<std::uint32_t>(now - attempt.tick) < kFuryRetryMs) {
            return true;
        }
    }
    attempts[next] = Attempt{id, now};
    next = (next + 1) % 16;
    return false;
}

// Without this buff the game never reaches the heal add, so a joined player gets nothing.
void ArmFury(cube::Creature* creature, cube::World* publishWorld) {
    if (RefreshFury(creature)) {
        return;
    }

    cube::Creature::Buff buff{};
    buff.type = cube::Creature::Buff::AuraWarFrenzy;
    buff.unk = 1.f;
    buff.time_remaining = kFurySeconds;
    creature->buffs.push_back(buff);

    // One packet per id. The displayed creature and the host creature are often two objects;
    // both need the local buff, but the host list should carry the packet once.
    if (!publishWorld || RecentlyArmed(creature->id)) {
        return;
    }
    cube::ServerUpdates::SU_BuffPacket packet{};
    packet.from_guid = creature->id;
    packet.target_guid = creature->id;
    packet.buff = buff;
    packet.apply_regardless_if_1 = 1;
    publishWorld->server_updates.buff_packet_list.push_back(packet);
}

void UpdateVampire(cube::Creature* creature, cube::World* world, cube::World* publishWorld) {
    const bool fresh = ThreatIsFresh(creature->id, WorldHasThreat(world, creature));
    if (fresh) {
        ArmFury(creature, publishWorld);
    } else {
        StripFury(creature);
    }
}

void UpdateWorld(cube::World* world, cube::World* publishWorld) {
    if (!world) {
        return;
    }
    if (IsVampireBody(world->local_creature)) {
        UpdateVampire(world->local_creature, world, publishWorld);
    }
    for (cube::Creature* creature : world->creatures) {
        if (IsVampireBody(creature)) {
            UpdateVampire(creature, world, publishWorld);
        }
    }
}

void UpdateBattleFury(cube::Game* game) {
    cube::World* displayed = game->world;
    cube::World* hostWorld = game->host.running ? &game->host.world : nullptr;
    cube::World* publish = hostWorld ? hostWorld : nullptr;
    UpdateWorld(displayed, publish);
    if (hostWorld && hostWorld != displayed) {
        UpdateWorld(hostWorld, publish);
    }
}

} // namespace

void VampireLifesteal::Reset() {
}

void VampireLifesteal::Update(cube::Game* game, cube::Creature* player) {
    (void)player;
    if (!FeatureConfig::Instance().Enabled(Feature::VampireLifesteal)) {
        return;
    }
    if (!game) {
        return;
    }
    UpdateBattleFury(game);
}
