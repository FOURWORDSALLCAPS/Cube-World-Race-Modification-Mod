#include "on_hit_resource.h"
#include "../config/feature_config.h"
#include "../enums/classes.h"
#include "../enums/races.h"
#include "loadout.h"

namespace OnHit {
namespace {

// Absolute MP ceiling until a real max-MP getter/field is confirmed.
constexpr float kMpAbsCeil = 1.0e5f;
constexpr float kManaRatio = 0.0075f;
constexpr std::uint32_t kHookSuppressMs = 200;

struct HookNote {
    std::int64_t id = 0;
    std::uint32_t tick = 0;
};

constexpr int kHookNotes = 16;
HookNote g_hookNotes[kHookNotes];
int g_hookNotePos = 0;
CRITICAL_SECTION g_hookNotesLock;
bool g_hookNotesReady = false;

bool LooksLikeCreature(cube::Creature* creature) {
    auto address = reinterpret_cast<std::uintptr_t>(creature);
    if (address < 0x10000 || (address & 0x7) != 0) {
        return false;
    }
    std::uintptr_t vtable = 0;
    std::memcpy(&vtable, creature, sizeof(vtable));
    auto base = reinterpret_cast<std::uintptr_t>(CWBase());
    if (vtable < base || vtable > base + 0x2000000) {
        return false;
    }
    const float hp = creature->entity_data.HP;
    if (!std::isfinite(hp) || hp < -1.f || hp > 1.0e8f) {
        return false;
    }
    return true;
}

bool CanReceiveMana(cube::Creature* creature) {
    if (!LooksLikeCreature(creature)) {
        return false;
    }
    const unsigned char classType = creature->entity_data.classType;
    if (classType >= 1 && classType <= 4) {
        return true;
    }
    // A guest body on the host sometimes fails the hostility check. Race is enough.
    return IsElf(creature->entity_data.race);
}

float HitMpRatio(cube::Creature* attacker) {
    if (!FeatureConfig::Instance().Enabled(Feature::ElfManaOnHit) || !IsElf(attacker->entity_data.race)) {
        return 0.f;
    }
    if (attacker->entity_data.classType == static_cast<unsigned char>(Class::MAGE)) {
        return 0.f;
    }
    if (VampireAttackFor(attacker) != VampireAttack::Melee) {
        return 0.f;
    }
    return kManaRatio;
}

void CopyMana(cube::Creature* source) {
    cube::Game* game = cube::GetGame();
    if (!game || !source) {
        return;
    }
    auto copyOnto = [&](cube::World* world) {
        cube::Creature* twin = FindCreature(world, source->id);
        if (!twin || twin == source) {
            return;
        }
        twin->entity_data.MP = source->entity_data.MP;
    };
    copyOnto(game->world);
    if (game->host.running) {
        copyOnto(&game->host.world);
    }
}

void MirrorMana(cube::World* mirrorWorld, cube::Creature* source) {
    if (!mirrorWorld || !source) {
        return;
    }
    cube::Creature* twin = FindCreature(mirrorWorld, source->id);
    if (!twin || twin == source) {
        return;
    }
    twin->entity_data.MP = source->entity_data.MP;
}

} // namespace

void InitSiphonHook() {
    if (g_hookNotesReady) {
        return;
    }
    InitializeCriticalSection(&g_hookNotesLock);
    g_hookNotesReady = true;
}

void NoteHooked(std::int64_t attackerId) {
    if (!g_hookNotesReady || attackerId == 0) {
        return;
    }
    EnterCriticalSection(&g_hookNotesLock);
    g_hookNotes[g_hookNotePos] = HookNote{attackerId, GetTickCount()};
    g_hookNotePos = (g_hookNotePos + 1) % kHookNotes;
    LeaveCriticalSection(&g_hookNotesLock);
}

bool RecentlyHooked(std::int64_t attackerId) {
    if (!g_hookNotesReady || attackerId == 0) {
        return false;
    }
    const std::uint32_t now = GetTickCount();
    bool found = false;
    EnterCriticalSection(&g_hookNotesLock);
    for (const HookNote& note : g_hookNotes) {
        if (note.id == attackerId && static_cast<std::uint32_t>(now - note.tick) < kHookSuppressMs) {
            found = true;
            break;
        }
    }
    LeaveCriticalSection(&g_hookNotesLock);
    return found;
}

void ApplySiphonFromHit(cube::Creature* victim, cube::Creature* fromR15, cube::Creature* fromRsi, float damage) {
    if (!(damage > 0.f) || !std::isfinite(damage) || damage > 1.0e7f) {
        return;
    }

    cube::Creature* attacker = nullptr;
    auto consider = [&](cube::Creature* candidate) {
        if (!candidate || candidate == victim || !CanReceiveMana(candidate)) {
            return;
        }
        const bool elf = IsElf(candidate->entity_data.race);
        const bool haveElf = attacker && IsElf(attacker->entity_data.race);
        if (!attacker || (elf && !haveElf)) {
            attacker = candidate;
        }
    };
    consider(fromR15);
    consider(fromRsi);
    if (!attacker) {
        return;
    }

    // On the host, the local player's hits still arrive in the list walk.
    // Skipping them here keeps that mana from being applied twice.
    // A guest's hits never reach that walk, and a guest machine has no host list,
    // so those are siphoned here.
    cube::Game* game = cube::GetGame();
    cube::Creature* local = game ? game->GetPlayer() : nullptr;
    if (game && game->host.running && local && local->id != 0 && attacker->id == local->id) {
        return;
    }

    const float mpRatio = HitMpRatio(attacker);
    if (!(mpRatio > 0.f)) {
        return;
    }

    const float nextMp = attacker->entity_data.MP + damage * mpRatio;
    if (std::isfinite(nextMp) && nextMp >= 0.f) {
        attacker->entity_data.MP = (nextMp < kMpAbsCeil) ? nextMp : kMpAbsCeil;
        CopyMana(attacker);
    }
    NoteHooked(attacker->id);
}

void ProcessManaList(
    cube::World* hitWorld,
    cube::World* mirrorWorld,
    std::list<cube::ServerUpdates::SU_HitPacket>& hits,
    std::size_t* cursor,
    std::deque<std::uint64_t>& recentKeys,
    RatioFor ratioFor,
    std::int64_t ownerId) {
    if (!hitWorld || !cursor || !ratioFor || ownerId == 0) {
        return;
    }

    const std::size_t size = hits.size();
    // List was cleared / rebuilt — start over.
    if (size < *cursor) {
        *cursor = 0;
    }

    std::size_t index = 0;
    for (const cube::ServerUpdates::SU_HitPacket& hit : hits) {
        if (index++ < *cursor) {
            continue;
        }

        if (hit.damage_from_guid != ownerId || hit.damage_to_guid == 0) {
            continue;
        }
        if (hit.some_hit_type_byte != kHitTypeNormal) {
            continue;
        }

        const float damage = PacketDamage(hit);
        if (!(damage > 0.f)) {
            continue;
        }

        cube::Creature* attacker = FindCreature(hitWorld, hit.damage_from_guid);
        if (!attacker) {
            attacker = FindCreature(mirrorWorld, hit.damage_from_guid);
        }
        if (!attacker || hit.damage_to_guid == attacker->id) {
            continue;
        }

        const float ratio = ratioFor(attacker);
        if (!(ratio > 0.f)) {
            continue;
        }

        const std::uint64_t key = MakeKey(hit);
        bool seen = false;
        for (std::uint64_t recent : recentKeys) {
            if (recent == key) {
                seen = true;
                break;
            }
        }
        if (seen) {
            continue;
        }
        recentKeys.push_back(key);
        while (recentKeys.size() > kMaxRecentHitKeys) {
            recentKeys.pop_front();
        }

        const float amount = damage * ratio;
        if (!(amount > 0.f)) {
            continue;
        }

        // This attacker was just siphoned inside the hit. The list must not add it again.
        if (RecentlyHooked(attacker->id)) {
            continue;
        }

        // No max-MP getter in the SDK yet; soft-cap until a real ceiling is confirmed.
        // Do not use float_184 as max MP — older layouts map that slot to block power.
        const float nextMp = attacker->entity_data.MP + amount;
        if (!std::isfinite(nextMp) || nextMp < 0.f) {
            continue;
        }
        attacker->entity_data.MP = (nextMp < kMpAbsCeil) ? nextMp : kMpAbsCeil;

        // The displayed creature and the host creature are often two objects.
        MirrorMana(mirrorWorld, attacker);
        if (hitWorld != mirrorWorld) {
            MirrorMana(hitWorld, attacker);
        }
    }

    *cursor = size;
}

} // namespace OnHit
