#include "vampire_bloodlust.h"
#include "../config/feature_config.h"
#include "../enums/races.h"
#include "on_hit_resource.h"
#include "player.h"
#include <cwchar>

namespace {

constexpr float kMsPerDay = 86400000.f;
// World-time span to fill thirst from 0 to 1.
constexpr float kFullMs = kMsPerDay;
constexpr float kKillRelief = 0.25f;
constexpr float kHpPenalty = 0.4f;
constexpr float kApPenalty = 0.2f;
// Keep max-HP mult away from zero so thirst cannot soft-lock the character.
constexpr float kMultFloor = 0.05f;
constexpr float kChatHalf = 0.5f;
constexpr float kChatHigh = 0.85f;
constexpr float kChatFull = 1.0f;
constexpr std::size_t kMaxRecentKillGuids = 32;
// Town / service NPCs use classType from this value upward — not valid prey.
constexpr unsigned char kTownNpcClassMin = 128;

int ThirstPercent(float thirst01) {
    if (thirst01 <= 0.f) {
        return 0;
    }
    if (thirst01 >= 1.f) {
        return 100;
    }
    return static_cast<int>(thirst01 * 100.f + 0.5f);
}

int ThirstDecile(float thirst01) {
    if (thirst01 <= 0.f) {
        return 0;
    }
    if (thirst01 >= 1.f) {
        return 10;
    }
    return static_cast<int>(thirst01 * 10.f + 1e-5f);
}

float WorldAbsMs(cube::World* world) {
    if (!world) {
        return 0.f;
    }
    return static_cast<float>(world->state.day) * kMsPerDay + world->GetTime();
}

} // namespace

void VampireBloodlust::Reset() {
    records_.clear();
    hostCursor_ = 0;
    clientCursor_ = 0;
    recentHitKeys_.clear();
    recentKillGuids_.clear();
}

float VampireBloodlust::HpMultFrom(float thirst) {
    const float mult = 1.f - thirst * kHpPenalty;
    return (mult > kMultFloor) ? mult : kMultFloor;
}

float VampireBloodlust::ApMultFrom(float thirst) {
    const float mult = 1.f - thirst * kApPenalty;
    return (mult > kMultFloor) ? mult : kMultFloor;
}

float VampireBloodlust::HpMultFor(cube::Creature* creature) const {
    if (!creature || !IsVampire(creature->entity_data.race)) {
        return 1.f;
    }
    auto it = records_.find(creature->id);
    if (it == records_.end()) {
        return 1.f;
    }
    return HpMultFrom(it->second.thirst);
}

float VampireBloodlust::ApMultFor(cube::Creature* creature) const {
    if (!creature || !IsVampire(creature->entity_data.race)) {
        return 1.f;
    }
    auto it = records_.find(creature->id);
    if (it == records_.end()) {
        return 1.f;
    }
    return ApMultFrom(it->second.thirst);
}

bool VampireBloodlust::IsFeedTarget(cube::Creature* target) const {
    if (!target) {
        return false;
    }
    if (IsPlayer(target)) {
        return false;
    }
    if (target->entity_data.classType >= kTownNpcClassMin) {
        return false;
    }
    return true;
}

void VampireBloodlust::NotifyFeed(cube::Game* game, const Record& record, float thirstBefore) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    wchar_t buf[96];
    std::swprintf(
        buf,
        sizeof(buf) / sizeof(buf[0]),
        L"Thirst eases: %d%% -> %d%%",
        ThirstPercent(thirstBefore),
        ThirstPercent(record.thirst));
    game->PrintMessage(buf, 180, 40, 40);
}

void VampireBloodlust::SyncDecileAfterFeed(Record& record) {
    record.lastReportedDecile = ThirstDecile(record.thirst);
}

void VampireBloodlust::NotifyDeciles(cube::Game* game, Record& record) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    const int decile = ThirstDecile(record.thirst);
    while (record.lastReportedDecile < decile) {
        ++record.lastReportedDecile;
        if (record.lastReportedDecile < 1) {
            continue;
        }
        wchar_t buf[64];
        std::swprintf(
            buf,
            sizeof(buf) / sizeof(buf[0]),
            L"Thirst: %d%%",
            record.lastReportedDecile * 10);
        game->PrintMessage(buf, 160, 70, 70);
    }
}

void VampireBloodlust::NotifyThresholds(cube::Game* game, Record& record) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    if (!record.chatHalf && record.thirst >= kChatHalf) {
        game->PrintMessage(L"A dull hunger stirs in your veins.", 160, 60, 60);
        record.chatHalf = true;
    }
    if (!record.chatHigh && record.thirst >= kChatHigh) {
        game->PrintMessage(L"Bloodlust gnaws at your strength.", 180, 40, 40);
        record.chatHigh = true;
    }
    if (!record.chatFull && record.thirst >= kChatFull) {
        game->PrintMessage(L"You are parched. Hunt, or weaken.", 200, 30, 30);
        record.chatFull = true;
    }
}

void VampireBloodlust::NoteVampires(cube::Creature* local, cube::World* world) {
    auto note = [this](cube::Creature* creature) {
        if (!creature || !IsPlayer(creature) || !IsVampire(creature->entity_data.race)) {
            return;
        }
        records_.emplace(creature->id, Record{});
    };
    note(local);
    if (!world) {
        return;
    }
    note(world->local_creature);
    for (cube::Creature* creature : world->creatures) {
        note(creature);
    }
}

void VampireBloodlust::AdvanceAll(cube::World* clockWorld) {
    if (!clockWorld) {
        return;
    }
    const float absNow = WorldAbsMs(clockWorld);
    for (auto& entry : records_) {
        Record& record = entry.second;
        if (!record.hasAbsSample) {
            record.hasAbsSample = true;
            record.lastAbsMs = absNow;
            continue;
        }
        // Sleep/inn rewind can make abs time jump backward; ignore negative dt so thirst does not spike.
        const float dt = absNow - record.lastAbsMs;
        record.lastAbsMs = absNow;
        if (!(dt > 0.f)) {
            continue;
        }
        record.thirst += dt / kFullMs;
        if (record.thirst > 1.f) {
            record.thirst = 1.f;
        }
    }
}

void VampireBloodlust::ProcessKillList(
    cube::Game* game,
    cube::World* world,
    std::list<cube::ServerUpdates::SU_HitPacket>& hits,
    std::size_t* cursor,
    std::int64_t localId) {
    if (!game || !world || !cursor) {
        return;
    }

    const std::size_t size = hits.size();
    if (size < *cursor) {
        *cursor = 0;
    }

    std::size_t index = 0;
    for (const cube::ServerUpdates::SU_HitPacket& hit : hits) {
        if (index++ < *cursor) {
            continue;
        }

        if (hit.damage_to_guid == 0) {
            continue;
        }
        if (hit.some_hit_type_byte != OnHit::kHitTypeNormal) {
            continue;
        }

        const float damage = OnHit::PacketDamage(hit);
        if (!(damage > 0.f)) {
            continue;
        }

        cube::Creature* attacker = OnHit::FindCreature(world, hit.damage_from_guid);
        if (!attacker || !IsPlayer(attacker) || !IsVampire(attacker->entity_data.race)) {
            continue;
        }
        if (hit.damage_to_guid == attacker->id) {
            continue;
        }

        const std::uint64_t key = OnHit::MakeKey(hit);
        bool seenHit = false;
        for (std::uint64_t recent : recentHitKeys_) {
            if (recent == key) {
                seenHit = true;
                break;
            }
        }
        if (seenHit) {
            continue;
        }
        recentHitKeys_.push_back(key);
        while (recentHitKeys_.size() > OnHit::kMaxRecentHitKeys) {
            recentHitKeys_.pop_front();
        }

        // Guid gone from the map is usually unload/despawn, not a confirmed finishing blow.
        cube::Creature* target = OnHit::FindCreature(world, hit.damage_to_guid);
        if (!target || !(target->entity_data.HP <= 0.f)) {
            continue;
        }
        if (!IsFeedTarget(target)) {
            continue;
        }

        // Overkill / host+client mirrors can deliver several packets for one corpse.
        bool seenKill = false;
        for (std::int64_t recentGuid : recentKillGuids_) {
            if (recentGuid == hit.damage_to_guid) {
                seenKill = true;
                break;
            }
        }
        if (seenKill) {
            continue;
        }
        recentKillGuids_.push_back(hit.damage_to_guid);
        while (recentKillGuids_.size() > kMaxRecentKillGuids) {
            recentKillGuids_.pop_front();
        }

        Record& record = records_[attacker->id];
        const float thirstBefore = record.thirst;
        record.thirst -= kKillRelief;
        if (record.thirst < 0.f) {
            record.thirst = 0.f;
        }
        // A kill at 0% still matches a corpse, but the chat line would read "0% -> 0%".
        if (!(record.thirst < thirstBefore)) {
            continue;
        }
        // Feeding below a flavor threshold should allow that line again on the next climb.
        if (record.thirst < kChatHalf) {
            record.chatHalf = false;
        }
        if (record.thirst < kChatHigh) {
            record.chatHigh = false;
        }
        if (record.thirst < kChatFull) {
            record.chatFull = false;
        }
        SyncDecileAfterFeed(record);
        // The host also feeds remote vampires. Only the local player should see the line.
        if (attacker->id == localId && ThirstPercent(thirstBefore) != ThirstPercent(record.thirst)) {
            NotifyFeed(game, record, thirstBefore);
        }
    }

    *cursor = size;
}

void VampireBloodlust::ClampCreature(cube::Creature* creature) {
    if (!creature || records_.find(creature->id) == records_.end()) {
        return;
    }
    // Thirst can lower GetMaxHP(); without a clamp current HP stays above the new max.
    const float maxHp = creature->GetMaxHP();
    if (creature->entity_data.HP > maxHp) {
        creature->entity_data.HP = maxHp;
    }
}

void VampireBloodlust::ClampWorld(cube::World* world) {
    if (!world) {
        return;
    }
    ClampCreature(world->local_creature);
    for (cube::Creature* creature : world->creatures) {
        if (creature && IsPlayer(creature) && IsVampire(creature->entity_data.race)) {
            ClampCreature(creature);
        }
    }
}

void VampireBloodlust::Update(cube::Game* game, cube::Creature* player) {
    if (!FeatureConfig::Instance().Enabled(Feature::VampireBloodlust)) {
        return;
    }
    if (!game || !player) {
        return;
    }

    // Host clock is the one other players share. A guest still tracks thirst for its own bar.
    const bool authority = game->host.running;
    cube::World* clockWorld = authority ? &game->host.world : game->world;
    cube::World* displayed = game->world;

    NoteVampires(player, displayed);
    if (authority && clockWorld && clockWorld != displayed) {
        NoteVampires(nullptr, clockWorld);
    }
    AdvanceAll(clockWorld);

    if (clockWorld) {
        ProcessKillList(
            game,
            clockWorld,
            clockWorld->server_updates.hit_packet_list,
            &hostCursor_,
            player->id);
    }
    if (displayed && displayed != clockWorld) {
        ProcessKillList(
            game,
            displayed,
            displayed->server_updates.hit_packet_list,
            &clientCursor_,
            player->id);
    }

    if (authority) {
        ClampWorld(clockWorld);
        if (displayed && displayed != clockWorld) {
            ClampWorld(displayed);
        }
    } else if (IsVampire(player->entity_data.race)) {
        ClampCreature(player);
    }

    auto local = records_.find(player->id);
    if (local != records_.end() && IsVampire(player->entity_data.race)) {
        NotifyDeciles(game, local->second);
        NotifyThresholds(game, local->second);
    }
}
