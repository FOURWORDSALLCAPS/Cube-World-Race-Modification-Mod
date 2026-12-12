#include "race_system.h"
#include "../memory_helper.h"
#include "../hooks/on_swim_movement.h"
#include "../hooks/on_lamp_diameter.h"
#include "../hooks/on_dwarf_gold_drop.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>

cube::Creature* g_swimPlayer = nullptr;
float g_swimMult = 1.0f;

namespace {
constexpr float kVampireMeleeLifestealRatio = 0.15f;
constexpr float kVampireRangedLifestealRatio = 0.05f;
constexpr float kElfManaOnHitRatio = 0.015f;
constexpr std::size_t kMaxRecentHitKeys = 64;
constexpr std::size_t kMaxRecentKillGuids = 32;
// Absolute MP ceiling until a real max-MP getter/field is confirmed.
constexpr float kMpAbsCeil = 1.0e5f;
// Hit type 0 = connected strike. Other values cover block / miss / absorb and should not restore.
constexpr uint8_t kHitTypeNormal = 0;

// World clock: one day = 24h of GetTime() milliseconds (see SetTime(hour, minute)).
constexpr float kMsPerDay = 86400000.f;
// World-time span to fill thirst from 0 to 1. Shrink (e.g. /24) for faster playtests.
constexpr float kBloodlustFullMs = kMsPerDay;
constexpr float kBloodlustKillRelief = 0.25f;
constexpr float kBloodlustHpPenalty = 0.4f;
constexpr float kBloodlustApPenalty = 0.2f;
// Keep max-HP mult away from zero so thirst cannot soft-lock the character.
constexpr float kBloodlustMultFloor = 0.05f;
constexpr float kBloodlustChatHalf = 0.5f;
constexpr float kBloodlustChatHigh = 0.85f;
constexpr float kBloodlustChatFull = 1.0f;
// Town / service NPCs use classType from this value upward — not valid Bloodlust prey.
constexpr unsigned char kTownNpcClassMin = 128;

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

// The packet field is typed as int32, but some paths store a float in the same 4 bytes.
// Prefer a sane float decode; otherwise treat the bits as a plain integer.
float HitPacketDamage(const cube::ServerUpdates::SU_HitPacket& hit) {
    float asFloat = 0.f;
    std::memcpy(&asFloat, &hit.damage_value, sizeof(asFloat));
    if (std::isfinite(asFloat) && std::fabs(asFloat) >= 0.01f && std::fabs(asFloat) < 1.0e6f) {
        return asFloat;
    }
    return static_cast<float>(hit.damage_value);
}

// Hash attacker/target/damage/position so we can ignore duplicate packets in the queue.
std::uint64_t MakeHitKey(const cube::ServerUpdates::SU_HitPacket& hit) {
    std::uint64_t h = static_cast<std::uint64_t>(hit.damage_from_guid);
    h ^= static_cast<std::uint64_t>(hit.damage_to_guid) * 0x9E3779B97F4A7C15ULL;
    h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(hit.damage_value)) << 1;
    h ^= static_cast<std::uint64_t>(hit.some_pos.x) * 0xC2B2AE3D27D4EB4FULL;
    h ^= static_cast<std::uint64_t>(hit.some_pos.y) << 7;
    h ^= static_cast<std::uint64_t>(hit.some_pos.z) << 13;
    return h;
}

float WorldAbsMs(cube::World* world) {
    if (!world) {
        return 0.f;
    }
    return static_cast<float>(world->state.day) * kMsPerDay + world->GetTime();
}
} // namespace

bool IsPlayer(cube::Creature* creature);

void RaceSystem::OnNoLocalPlayer(cube::Game* game) {
    tickGame = game;
    tickPlayer = nullptr;
    if (!hasLocalPlayer) {
        return;
    }
    ClearSessionChat(game);
    hasLocalPlayer = false;
    lastLocalPlayerId = 0;
    std::memset(lastLocalPlayerName, 0, sizeof(lastLocalPlayerName));
    currentRace = -1;
    hasTimeSample = false;
    hostHitListCursor = 0;
    clientHitListCursor = 0;
    recentHitKeys.clear();
    ResetBloodlustState();
    darkTimePhase = DarkTimePhase::Unknown;
    darkTimeCombatMult = 1.f;
}

void RaceSystem::Update(cube::Game* game, cube::Creature* player) {
    tickGame = game;
    tickPlayer = player;
    blockInnkeeperUseKey = false;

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

    if (player->entity_data.race != currentRace) {
        currentRace = player->entity_data.race;
        ApplyStaminaCostPatch(player);
        hasTimeSample = false;
        hostHitListCursor = 0;
        clientHitListCursor = 0;
        recentHitKeys.clear();
        ResetBloodlustState();
        darkTimePhase = DarkTimePhase::Unknown;
        darkTimeCombatMult = 1.f;
    }
    ApplyAppearance(player);
    UpdateSwimMovementBoost(game, player);
    BlockTimeSkipIfDark(game, player);
    ForbidInnKeeperDialogIfDark(game, player);
    UpdateDarkTimeCombat(game, player);
    UpdateVampireLifesteal(game, player);
    UpdateVampireBloodlust(game, player);
    UpdateElfManaOnHit(game, player);
}

// Animation id used while lying in a bed / bedroll. (Boat uses 64 — keep them distinct.)
static constexpr int kSleepAnimationStateId = 56;
// How close the player must be to an innkeeper NPC before we treat Use as "talk to inn".
static constexpr int64_t kInnKeeperBlockRangeDots = 4 * (int64_t)cube::DOTS_PER_BLOCK;

bool RaceSystem::IsSleeping(cube::Creature* player) const {
    if (!player) return false;
    return player->animation_state.current_animation_state_id == kSleepAnimationStateId;
}

bool RaceSystem::IsInteractingWithInnKeeper(cube::Game* game) const {
    if (!game) return false;
    // field_1EA0 holds the NPC class of the open shop / dialog (innkeeper = 132).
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

void RaceSystem::PrintInnKeeperRefuseMessage(cube::Game* game) {
    if (!game || !game->gui.chat_widget) return;
    game->PrintMessage(L"You are not of this world, traveler. Go away.", 200, 80, 80);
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

float RaceSystem::GetDarkTimeCombatMult() const {
    return darkTimeCombatMult;
}

void RaceSystem::NotifyDarkTimePhase(cube::Game* game, DarkTimePhase phase) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    switch (phase) {
    case DarkTimePhase::Morning:
        game->PrintMessage(L"Morning weakens you (-10% combat).", 160, 100, 80);
        break;
    case DarkTimePhase::Day:
        game->PrintMessage(L"Day weakens you (-25% combat).", 180, 80, 60);
        break;
    case DarkTimePhase::Evening:
        game->PrintMessage(L"Evening strengthens you (+10% combat).", 140, 80, 160);
        break;
    case DarkTimePhase::Night:
        game->PrintMessage(L"Night strengthens you (+25% combat).", 120, 60, 180);
        break;
    default:
        break;
    }
}

void RaceSystem::UpdateDarkTimeCombat(cube::Game* game, cube::Creature* player) {
    if (!game || !player) {
        return;
    }
    if (!IsDarkRace(player->entity_data.race) || !game->world) {
        darkTimeCombatMult = 1.f;
        darkTimePhase = DarkTimePhase::Unknown;
        return;
    }

    int hour = static_cast<int>(game->world->GetTime() / kMsPerHour);
    if (hour < 0) {
        hour = 0;
    } else if (hour > 23) {
        hour = 23;
    }

    DarkTimePhase phase = DarkTimePhase::Night;
    float mult = kDarkNightCombatMult;
    if (hour >= kDarkMorningStartHour && hour < kDarkDayStartHour) {
        phase = DarkTimePhase::Morning;
        mult = kDarkMorningCombatMult;
    } else if (hour >= kDarkDayStartHour && hour < kDarkEveningStartHour) {
        phase = DarkTimePhase::Day;
        mult = kDarkDayCombatMult;
    } else if (hour >= kDarkEveningStartHour && hour < kDarkNightStartHour) {
        phase = DarkTimePhase::Evening;
        mult = kDarkEveningCombatMult;
    }

    darkTimeCombatMult = mult;
    if (phase != darkTimePhase) {
        darkTimePhase = phase;
        NotifyDarkTimePhase(game, phase);
    }
}

void RaceSystem::ForbidInnKeeperDialogIfDark(cube::Game* game, cube::Creature* player) {
    if (!game || !player || !IsDarkRace(player->entity_data.race)) {
        return;
    }

    // Before the dialog opens: mark Use so OnGetKeyboardState can clear it this frame.
    if (game->looking_at_creature && IsNearInnKeeper(game, player)) {
        blockInnkeeperUseKey = true;
    }

    if (!IsInteractingWithInnKeeper(game)) {
        innkeeperDialogRefusePrinted = false;
        return;
    }

    // Dialog already open: close it, refuse once in chat, restore the clock if payment already advanced time.
    if (!innkeeperDialogRefusePrinted) {
        PrintInnKeeperRefuseMessage(game);
        innkeeperDialogRefusePrinted = true;
    }
    player->interactions.push_back(cube::Interaction(cube::Interaction::EndTalk));
    game->field_1EA0 = 0;
    game->field_1E98 = 0;

    if (hasTimeSample && game->world) {
        game->world->state.day = lastWorldDay;
        game->world->SetTime(lastWorldTimeMs);
    }
}

void RaceSystem::OnGetKeyboardState(BYTE* diKeys) {
    if (!blockInnkeeperUseKey || !diKeys || !tickGame) {
        prevInnkeeperUsePressed = false;
        return;
    }

    // DirectInput: bit 0x80 means "pressed".
    auto isPressed = [&](int32_t dik) {
        return dik >= 0 && dik < 256 && (diKeys[dik] & 0x80) != 0;
    };
    const bool usePressed =
        isPressed(tickGame->controls.button_use) || isPressed(tickGame->controls.button_use_2);

    // Rising edge only — holding Use must not flood the chat.
    if (usePressed && !prevInnkeeperUsePressed) {
        PrintInnKeeperRefuseMessage(tickGame);
    }
    prevInnkeeperUsePressed = usePressed;

    // Clear Use so the game never opens the inn dialog.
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
        // Cancel the sleep pose and rewind time to the sample from before lying down.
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

    // No weapons equipped → fists count as physical melee.
    if (right.category == 0 && left.category == 0) {
        return true;
    }

    if (right.category == WeaponCategory::Weapons) {
        if (IsPhysicalMeleeWeaponId(right.id)) {
            return true;
        }
        // Shield in the main hand with a melee weapon off-hand still counts.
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

bool RaceSystem::IsPhysicalRangedLoadout(cube::Creature* player) const {
    if (!player) {
        return false;
    }

    const cube::Item& right = player->entity_data.equipment.weapon_right;
    const cube::Item& left = player->entity_data.equipment.weapon_left;

    if (right.category == WeaponCategory::Weapons && IsPhysicalRangedWeaponId(right.id)) {
        return true;
    }
    if (left.category == WeaponCategory::Weapons && IsPhysicalRangedWeaponId(left.id)) {
        return true;
    }
    return false;
}

float RaceSystem::GetVampireLifestealRatio(cube::Creature* player) const {
    if (!player) {
        return 0.f;
    }
    // Melee stays the strong drain; bow/crossbow/boomerang get a weaker siphon; magic waits.
    if (IsPhysicalMeleeLoadout(player)) {
        return kVampireMeleeLifestealRatio;
    }
    if (IsPhysicalRangedLoadout(player)) {
        return kVampireRangedLifestealRatio;
    }
    return 0.f;
}

void RaceSystem::UpdateVampireLifesteal(cube::Game* game, cube::Creature* player) {
    if (!game || !player || !IsVampire(player->entity_data.race)) {
        return;
    }
    const float ratio = GetVampireLifestealRatio(player);
    if (!(ratio > 0.f)) {
        return;
    }

    // Single-player combat is driven from the host world; the client list is a backup mirror.
    ProcessOnHitResourceList(
        player,
        game->host.world.server_updates.hit_packet_list,
        &hostHitListCursor,
        OnHitResource::Health,
        ratio);
    if (game->world) {
        ProcessOnHitResourceList(
            player,
            game->world->server_updates.hit_packet_list,
            &clientHitListCursor,
            OnHitResource::Health,
            ratio);
    }
}

void RaceSystem::ResetBloodlustState() {
    bloodlustThirst = 0.f;
    bloodlustHasAbsSample = false;
    bloodlustLastAbsMs = 0.f;
    bloodlustHostHitCursor = 0;
    bloodlustClientHitCursor = 0;
    recentBloodlustHitKeys.clear();
    recentKillGuids.clear();
    bloodlustLastReportedDecile = 0;
    bloodlustChatHalf = false;
    bloodlustChatHigh = false;
    bloodlustChatFull = false;
}

float RaceSystem::GetBloodlustHpMult() const {
    const float mult = 1.f - bloodlustThirst * kBloodlustHpPenalty;
    return (mult > kBloodlustMultFloor) ? mult : kBloodlustMultFloor;
}

float RaceSystem::GetBloodlustApMult() const {
    const float mult = 1.f - bloodlustThirst * kBloodlustApPenalty;
    return (mult > kBloodlustMultFloor) ? mult : kBloodlustMultFloor;
}

bool RaceSystem::IsBloodlustFeedTarget(cube::Creature* target) const {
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

void RaceSystem::NotifyBloodlustFeed(cube::Game* game, float thirstBefore) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    wchar_t buf[96];
    std::swprintf(
        buf,
        sizeof(buf) / sizeof(buf[0]),
        L"Thirst eases: %d%% -> %d%%",
        ThirstPercent(thirstBefore),
        ThirstPercent(bloodlustThirst));
    game->PrintMessage(buf, 180, 40, 40);
}

void RaceSystem::SyncBloodlustDecileAfterFeed() {
    bloodlustLastReportedDecile = ThirstDecile(bloodlustThirst);
}

void RaceSystem::NotifyBloodlustDeciles(cube::Game* game) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    const int decile = ThirstDecile(bloodlustThirst);
    while (bloodlustLastReportedDecile < decile) {
        ++bloodlustLastReportedDecile;
        if (bloodlustLastReportedDecile < 1) {
            continue;
        }
        wchar_t buf[64];
        std::swprintf(
            buf,
            sizeof(buf) / sizeof(buf[0]),
            L"Thirst: %d%%",
            bloodlustLastReportedDecile * 10);
        game->PrintMessage(buf, 160, 70, 70);
    }
}

void RaceSystem::NotifyBloodlustThresholds(cube::Game* game) {
    if (!game || !game->gui.chat_widget) {
        return;
    }
    if (!bloodlustChatHalf && bloodlustThirst >= kBloodlustChatHalf) {
        game->PrintMessage(L"A dull hunger stirs in your veins.", 160, 60, 60);
        bloodlustChatHalf = true;
    }
    if (!bloodlustChatHigh && bloodlustThirst >= kBloodlustChatHigh) {
        game->PrintMessage(L"Bloodlust gnaws at your strength.", 180, 40, 40);
        bloodlustChatHigh = true;
    }
    if (!bloodlustChatFull && bloodlustThirst >= kBloodlustChatFull) {
        game->PrintMessage(L"You are parched. Hunt, or weaken.", 200, 30, 30);
        bloodlustChatFull = true;
    }
}

void RaceSystem::AdvanceBloodlustThirst(cube::Game* game) {
    if (!game || !game->world) {
        return;
    }

    const float absNow = WorldAbsMs(game->world);
    if (!bloodlustHasAbsSample) {
        bloodlustHasAbsSample = true;
        bloodlustLastAbsMs = absNow;
        return;
    }

    // Sleep/inn rewind can make abs time jump backward; ignore negative dt so thirst does not spike.
    const float dt = absNow - bloodlustLastAbsMs;
    bloodlustLastAbsMs = absNow;
    if (!(dt > 0.f)) {
        return;
    }

    bloodlustThirst += dt / kBloodlustFullMs;
    if (bloodlustThirst > 1.f) {
        bloodlustThirst = 1.f;
    }
}

void RaceSystem::ProcessBloodlustKillList(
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
        if (hit.some_hit_type_byte != kHitTypeNormal) {
            continue;
        }

        const float damage = HitPacketDamage(hit);
        if (!(damage > 0.f)) {
            continue;
        }

        const std::uint64_t key = MakeHitKey(hit);
        bool seenHit = false;
        for (std::uint64_t recent : recentBloodlustHitKeys) {
            if (recent == key) {
                seenHit = true;
                break;
            }
        }
        if (seenHit) {
            continue;
        }
        recentBloodlustHitKeys.push_back(key);
        while (recentBloodlustHitKeys.size() > kMaxRecentHitKeys) {
            recentBloodlustHitKeys.pop_front();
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
        if (!IsBloodlustFeedTarget(target)) {
            continue;
        }

        // Overkill / host+client mirrors can deliver several packets for one corpse.
        bool seenKill = false;
        for (std::int64_t recentGuid : recentKillGuids) {
            if (recentGuid == hit.damage_to_guid) {
                seenKill = true;
                break;
            }
        }
        if (seenKill) {
            continue;
        }
        recentKillGuids.push_back(hit.damage_to_guid);
        while (recentKillGuids.size() > kMaxRecentKillGuids) {
            recentKillGuids.pop_front();
        }

        const float thirstBefore = bloodlustThirst;
        bloodlustThirst -= kBloodlustKillRelief;
        if (bloodlustThirst < 0.f) {
            bloodlustThirst = 0.f;
        }
        // Feeding below a flavor threshold should allow that line again on the next climb.
        if (bloodlustThirst < kBloodlustChatHalf) {
            bloodlustChatHalf = false;
        }
        if (bloodlustThirst < kBloodlustChatHigh) {
            bloodlustChatHigh = false;
        }
        if (bloodlustThirst < kBloodlustChatFull) {
            bloodlustChatFull = false;
        }
        SyncBloodlustDecileAfterFeed();
        NotifyBloodlustFeed(game, thirstBefore);
    }

    *cursor = size;
}

void RaceSystem::UpdateVampireBloodlust(cube::Game* game, cube::Creature* player) {
    if (!game || !player || !IsVampire(player->entity_data.race)) {
        return;
    }

    AdvanceBloodlustThirst(game);

    ProcessBloodlustKillList(
        game,
        player,
        &game->host.world,
        game->host.world.server_updates.hit_packet_list,
        &bloodlustHostHitCursor);
    if (game->world) {
        ProcessBloodlustKillList(
            game,
            player,
            game->world,
            game->world->server_updates.hit_packet_list,
            &bloodlustClientHitCursor);
    }

    // Thirst can lower GetMaxHP(); without a clamp current HP stays above the new max.
    const float maxHp = player->GetMaxHP();
    if (player->entity_data.HP > maxHp) {
        player->entity_data.HP = maxHp;
    }

    NotifyBloodlustDeciles(game);
    NotifyBloodlustThresholds(game);
}

void RaceSystem::UpdateElfManaOnHit(cube::Game* game, cube::Creature* player) {
    if (!game || !player || !IsElf(player->entity_data.race)) {
        return;
    }
    // Mage keeps Spell Power + Mana Gen instead of mana-on-hit.
    if (player->entity_data.classType == (unsigned char)Class::MAGE) {
        return;
    }
    if (!IsPhysicalMeleeLoadout(player)) {
        return;
    }

    ProcessOnHitResourceList(
        player,
        game->host.world.server_updates.hit_packet_list,
        &hostHitListCursor,
        OnHitResource::Mana,
        kElfManaOnHitRatio);
    if (game->world) {
        ProcessOnHitResourceList(
            player,
            game->world->server_updates.hit_packet_list,
            &clientHitListCursor,
            OnHitResource::Mana,
            kElfManaOnHitRatio);
    }
}

void RaceSystem::ProcessOnHitResourceList(
    cube::Creature* player,
    std::list<cube::ServerUpdates::SU_HitPacket>& hits,
    std::size_t* cursor,
    OnHitResource resource,
    float ratio) {
    if (!player || !cursor) return;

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
        for (std::uint64_t recent : recentHitKeys) {
            if (recent == key) {
                seen = true;
                break;
            }
        }
        if (seen) {
            continue;
        }
        recentHitKeys.push_back(key);
        while (recentHitKeys.size() > kMaxRecentHitKeys) {
            recentHitKeys.pop_front();
        }

        const float amount = damage * ratio;
        if (amount <= 0.f) {
            continue;
        }

        if (resource == OnHitResource::Health) {
            // Never heal past max HP.
            const float maxHp = player->GetMaxHP();
            const float nextHp = player->entity_data.HP + amount;
            player->entity_data.HP = (nextHp < maxHp) ? nextHp : maxHp;
            continue;
        }

        // No max-MP getter in the SDK yet; soft-cap until a real ceiling is confirmed.
        // Do not use float_184 as max MP — older layouts map that slot to block power.
        const float nextMp = player->entity_data.MP + amount;
        if (!std::isfinite(nextMp) || nextMp < 0.f) {
            continue;
        }
        player->entity_data.MP = (nextMp < kMpAbsCeil) ? nextMp : kMpAbsCeil;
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

    // Position is the body center, not the feet.
    // Swimming: the center block (or one above) is water.
    // On a boat the center is often in air, so we do not use "water below" alone.
    cube::Block atCenter = game->world->GetBlockInterpolated(LongVector3(bx, by, bz));
    if (isWaterType(atCenter.type)) return true;

    cube::Block above = game->world->GetBlockInterpolated(LongVector3(bx, by, bz + 1));
    return isWaterType(above.type);
}

bool RaceSystem::IsPlayerOnBoat(cube::Game* game, cube::Creature* player) {
    if (!player) return false;

    // Animation 64 is the reliable "on boat" signal (swim / land use 0).
    if (player->animation_state.current_animation_state_id == 64) {
        return true;
    }

    // Secondary flag observed on some boat sessions; anim 64 is still the primary check.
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
    const unsigned int race = player->entity_data.race;

    if (race == (unsigned int)Race::ORK || race == (unsigned int)Race::ORK + 1) {
        if (player->entity_data.appearance.graphics_scale != 1.5f) {
            player->entity_data.appearance.graphics_scale = 1.5f;
            player->entity_data.appearance.hitbox_scale = 1.5f;
            player->entity_data.appearance.physics_scale = 3.3f;
        }
        return;
    }

    if (race == (unsigned int)Race::GOBLIN || race == (unsigned int)Race::GOBLIN + 1) {
        if (player->entity_data.appearance.graphics_scale != 0.7f) {
            player->entity_data.appearance.graphics_scale = 0.7f;
            player->entity_data.appearance.hitbox_scale = 0.7f;
            player->entity_data.appearance.physics_scale = 1.555f;
        }
    }
}

bool IsPlayer(cube::Creature* creature) {
    return creature->entity_data.classType >= 1 &&
        creature->entity_data.classType <= 4 &&
        creature->entity_data.hostility_type == 0;
}

float RaceSystem::GetHpMult(unsigned int race, unsigned char classType) {
    switch ((Race)race) {
    case Race::ELF:
    case (Race)((unsigned int)Race::ELF + 1):
        return (classType == 3) ? 1.0f : 0.85f;
    case Race::HUMAN:
    case (Race)((unsigned int)Race::HUMAN + 1):
        return 1.1f;
    case Race::GOBLIN:
    case (Race)((unsigned int)Race::GOBLIN + 1):
        return 0.5f;
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 1.3f;
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 0.75f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetArmorMult(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:
    case (Race)((unsigned int)Race::GOBLIN + 1):
        return 0.8f;
    case Race::DWARF:
    case (Race)((unsigned int)Race::DWARF + 1):
        return 1.3f;
    case Race::FROGMAN:
    case (Race)((unsigned int)Race::FROGMAN + 1):
        return 0.85f;
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 0.75f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetAttackPowerMult(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:
    case (Race)((unsigned int)Race::GOBLIN + 1):
        return 0.8f;
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 1.4f;
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 1.2f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetSpellPowerMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ELF:
    case (Race)((unsigned int)Race::ELF + 1):
    case Race::FROGMAN:
    case (Race)((unsigned int)Race::FROGMAN + 1):
        return 1.3f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetCritMult(unsigned int race) {
    switch ((Race)race) {
    case Race::LIZARDMAN:
    case (Race)((unsigned int)Race::LIZARDMAN + 1):
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 1.2f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetHasteMult(unsigned int race) {
    switch ((Race)race) {
    case Race::GOBLIN:
    case (Race)((unsigned int)Race::GOBLIN + 1):
        return 1.3f;
    case Race::DWARF:
    case (Race)((unsigned int)Race::DWARF + 1):
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 0.8f;
    case Race::UNDEAD:
    case (Race)((unsigned int)Race::UNDEAD + 1):
        return 1.2f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetRegenMult(unsigned int race) {
    switch ((Race)race) {
    case Race::HUMAN:
    case (Race)((unsigned int)Race::HUMAN + 1):
        return 1.2f;
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 0.7f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetManaGenMult(unsigned int race, unsigned char classType) {
    switch ((Race)race) {
    case Race::ELF:
    case (Race)((unsigned int)Race::ELF + 1):
        // Non-Mage Elves get mana-on-hit instead of passive Mana Gen.
        return (classType == (unsigned char)Class::MAGE) ? 1.5f : 1.0f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetSwimSpeedMult(unsigned int race) {
    // Female playable ids are male id + 1 — include both.
    switch ((Race)race) {
    case Race::LIZARDMAN:
    case (Race)((unsigned int)Race::LIZARDMAN + 1):
        return 2.0f;
    case Race::FROGMAN:
    case (Race)((unsigned int)Race::FROGMAN + 1):
        return 2.5f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetClimbSpeedMult(unsigned int race) {
    // Reserved: climbing skill field is display-only for movement today (no physics hook yet).
    (void)race;
    return 1.0f;
}

float RaceSystem::GetClimbStaminaCostMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 0.5f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetRollStaminaCostMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 0.5f;
    default:
        return 1.0f;
    }
}

float RaceSystem::GetDiveStaminaCostMult(unsigned int race) {
    switch ((Race)race) {
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 0.5f;
    default:
        return 1.0f;
    }
}

void RaceSystem::OnHPCalculated(cube::Creature* creature, float* hp) {
    if (!IsPlayer(creature)) {
        return;
    }
    *hp *= GetHpMult(creature->entity_data.race, creature->entity_data.classType);
    // Thirst is tracked only for the local Vampire — do not apply it to other players.
    if (tickPlayer && creature == tickPlayer && IsVampire(creature->entity_data.race)) {
        *hp *= GetBloodlustHpMult();
    }
}

void RaceSystem::OnArmorCalculated(cube::Creature* creature, float* armor) {
    if (IsPlayer(creature)) {
        *armor *= GetArmorMult(creature->entity_data.race);
    }
}

void RaceSystem::OnAttackPowerCalculated(cube::Creature* creature, float* power) {
    if (!IsPlayer(creature)) {
        return;
    }
    *power *= GetAttackPowerMult(creature->entity_data.race);
    if (IsDarkRace(creature->entity_data.race)) {
        *power *= GetDarkTimeCombatMult();
    }
    if (tickPlayer && creature == tickPlayer && IsVampire(creature->entity_data.race)) {
        *power *= GetBloodlustApMult();
    }
}

void RaceSystem::OnSpellPowerCalculated(cube::Creature* creature, float* power) {
    if (!IsPlayer(creature)) {
        return;
    }
    const unsigned int race = creature->entity_data.race;
    const bool elf = race == (unsigned int)Race::ELF || race == (unsigned int)Race::ELF + 1;
    const bool frogman = race == (unsigned int)Race::FROGMAN || race == (unsigned int)Race::FROGMAN + 1;
    // Elf spell power is Mage-only; Frogman gets it on any class.
    if ((elf && creature->entity_data.classType == 3) || frogman) {
        *power *= GetSpellPowerMult(race);
    }
    if (IsDarkRace(race)) {
        *power *= GetDarkTimeCombatMult();
    }
}

void RaceSystem::OnCriticalCalculated(cube::Creature* creature, float* critical) {
    if (IsPlayer(creature)) {
        *critical *= GetCritMult(creature->entity_data.race);
    }
}

void RaceSystem::OnHasteCalculated(cube::Creature* creature, float* haste) {
    if (!IsPlayer(creature)) {
        return;
    }
    *haste *= GetHasteMult(creature->entity_data.race);
    if (IsDarkRace(creature->entity_data.race)) {
        *haste *= GetDarkTimeCombatMult();
    }
}

void RaceSystem::OnRegenerationCalculated(cube::Creature* creature, float* regen) {
    if (IsPlayer(creature)) {
        *regen *= GetRegenMult(creature->entity_data.race);
    }
}

void RaceSystem::OnManaGenerationCalculated(cube::Creature* creature, float* manaGen) {
    if (IsPlayer(creature)) {
        *manaGen *= GetManaGenMult(creature->entity_data.race, creature->entity_data.classType);
    }
}

void RaceSystem::Initialize() {
    uint64_t base = MemoryHelper::GetCubeBase();

    // These two sites normally hard-code how roll / dive stamina is loaded.
    // We rewrite the movss instructions so they pull from float constants that
    // ApplyStaminaCostPatch can overwrite per race (see addresses below).
    // Bytes are: movss xmm13/xmm11, [rip+disp] — only the displacement differs.
    unsigned char rollBytes[] = { 0xF3, 0x44, 0x0F, 0x10, 0x2D, 0x31, 0x2D, 0x19, 0x00 };
    void* rollAddr = (void*)(base + 0x2DF4CE);
    MemoryHelper::PatchMemory(rollAddr, rollBytes, sizeof(rollBytes));

    unsigned char diveBytes[] = { 0xF3, 0x44, 0x0F, 0x10, 0x1D, 0x01, 0x2C, 0x19, 0x00 };
    void* diveAddr = (void*)(base + 0x2DF616);
    MemoryHelper::PatchMemory(diveAddr, diveBytes, sizeof(diveBytes));

    InitializeSwimMovementHook();
    InitializeLampDiameterHook();
    InitializeDwarfGoldDropHook();
}

void RaceSystem::ApplyStaminaCostPatch(cube::Creature* player) {
    uint64_t base = MemoryHelper::GetCubeBase();

    // Overwrite the float constants the game reads for climb / roll / dive stamina drain.
    // Vanilla baselines: climb 0.00025, roll 0.25, dive 0.001 — scaled by race multipliers.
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
