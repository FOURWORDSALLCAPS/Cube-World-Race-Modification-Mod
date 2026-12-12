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
    thirst_ = 0.f;
    hasAbsSample_ = false;
    lastAbsMs_ = 0.f;
    hostCursor_ = 0;
    clientCursor_ = 0;
    recentHitKeys_.clear();
    recentKillGuids_.clear();
    lastReportedDecile_ = 0;
    chatHalf_ = false;
    chatHigh_ = false;
    chatFull_ = false;
}

float VampireBloodlust::HpMult() const {
    const float mult = 1.f - thirst_ * kHpPenalty;
    return (mult > kMultFloor) ? mult : kMultFloor;
}

float VampireBloodlust::ApMult() const {
    const float mult = 1.f - thirst_ * kApPenalty;
    return (mult > kMultFloor) ? mult : kMultFloor;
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

void VampireBloodlust::NotifyFeed(cube::Game* game, float thirstBefore) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    wchar_t buf[96];
    std::swprintf(
        buf,
        sizeof(buf) / sizeof(buf[0]),
        L"Thirst eases: %d%% -> %d%%",
        ThirstPercent(thirstBefore),
        ThirstPercent(thirst_));
    game->PrintMessage(buf, 180, 40, 40);
}

void VampireBloodlust::SyncDecileAfterFeed() {
    lastReportedDecile_ = ThirstDecile(thirst_);
}

void VampireBloodlust::NotifyDeciles(cube::Game* game) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    const int decile = ThirstDecile(thirst_);
    while (lastReportedDecile_ < decile) {
        ++lastReportedDecile_;
        if (lastReportedDecile_ < 1) {
            continue;
        }
        wchar_t buf[64];
        std::swprintf(
            buf,
            sizeof(buf) / sizeof(buf[0]),
            L"Thirst: %d%%",
            lastReportedDecile_ * 10);
        game->PrintMessage(buf, 160, 70, 70);
    }
}

void VampireBloodlust::NotifyThresholds(cube::Game* game) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    if (!chatHalf_ && thirst_ >= kChatHalf) {
        game->PrintMessage(L"A dull hunger stirs in your veins.", 160, 60, 60);
        chatHalf_ = true;
    }
    if (!chatHigh_ && thirst_ >= kChatHigh) {
        game->PrintMessage(L"Bloodlust gnaws at your strength.", 180, 40, 40);
        chatHigh_ = true;
    }
    if (!chatFull_ && thirst_ >= kChatFull) {
        game->PrintMessage(L"You are parched. Hunt, or weaken.", 200, 30, 30);
        chatFull_ = true;
    }
}

void VampireBloodlust::AdvanceThirst(cube::Game* game) {
    if (!game || !game->world) {
        return;
    }

    const float absNow = WorldAbsMs(game->world);
    if (!hasAbsSample_) {
        hasAbsSample_ = true;
        lastAbsMs_ = absNow;
        return;
    }

    // Sleep/inn rewind can make abs time jump backward; ignore negative dt so thirst does not spike.
    const float dt = absNow - lastAbsMs_;
    lastAbsMs_ = absNow;
    if (!(dt > 0.f)) {
        return;
    }

    thirst_ += dt / kFullMs;
    if (thirst_ > 1.f) {
        thirst_ = 1.f;
    }
}

void VampireBloodlust::ProcessKillList(
    cube::Game* game,
    cube::Creature* player,
    cube::World* world,
    std::list<cube::ServerUpdates::SU_HitPacket>& hits,
    std::size_t* cursor) {
    if (!game || !player || !world || !cursor) {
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

        if (hit.damage_from_guid != player->id) {
            continue;
        }
        if (hit.damage_to_guid == 0 || hit.damage_to_guid == player->id) {
            continue;
        }
        if (hit.some_hit_type_byte != OnHit::kHitTypeNormal) {
            continue;
        }

        const float damage = OnHit::PacketDamage(hit);
        if (!(damage > 0.f)) {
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
        auto it = world->id_to_creature_map.find(static_cast<uint64_t>(hit.damage_to_guid));
        if (it == world->id_to_creature_map.end()) {
            continue;
        }
        cube::Creature* target = it->second;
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

        const float thirstBefore = thirst_;
        thirst_ -= kKillRelief;
        if (thirst_ < 0.f) {
            thirst_ = 0.f;
        }
        // A kill at 0% still matches a corpse, but the chat line would read "0% -> 0%".
        if (!(thirst_ < thirstBefore)) {
            continue;
        }
        // Feeding below a flavor threshold should allow that line again on the next climb.
        if (thirst_ < kChatHalf) {
            chatHalf_ = false;
        }
        if (thirst_ < kChatHigh) {
            chatHigh_ = false;
        }
        if (thirst_ < kChatFull) {
            chatFull_ = false;
        }
        SyncDecileAfterFeed();
        if (ThirstPercent(thirstBefore) != ThirstPercent(thirst_)) {
            NotifyFeed(game, thirstBefore);
        }
    }

    *cursor = size;
}

void VampireBloodlust::Update(cube::Game* game, cube::Creature* player) {
    if (!FeatureConfig::Instance().Enabled(Feature::VampireBloodlust)) {
        return;
    }
    if (!game || !player || !IsVampire(player->entity_data.race)) {
        return;
    }

    AdvanceThirst(game);

    ProcessKillList(
        game,
        player,
        &game->host.world,
        game->host.world.server_updates.hit_packet_list,
        &hostCursor_);
    if (game->world) {
        ProcessKillList(
            game,
            player,
            game->world,
            game->world->server_updates.hit_packet_list,
            &clientCursor_);
    }

    // Thirst can lower GetMaxHP(); without a clamp current HP stays above the new max.
    const float maxHp = player->GetMaxHP();
    if (player->entity_data.HP > maxHp) {
        player->entity_data.HP = maxHp;
    }

    NotifyDeciles(game);
    NotifyThresholds(game);
}
