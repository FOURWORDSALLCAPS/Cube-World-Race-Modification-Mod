#pragma once
#include "cwsdk.h"
#include "../hooks.h"
#include "../memory_helper.h"
#include "../config/feature_config.h"
#include "../enums/races.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {
// DropLoot (RVA 0x2A6860): builds ground loot for a dead creature.
// Coin value is a 16-bit immediate at 0x2A7602+4.
// Gear / special drops use other sites — leave those alone.
constexpr std::size_t kDropLootRva = 0x2A6860;
constexpr std::size_t kGoldCoinValueImmRva = 0x2A7602 + 0x04;
constexpr int kDwarfGoldDoubleChancePercent = 20;
constexpr std::size_t kDropLootStolenBytes = 14;

using DropLootFn = void (*)(void*, cube::Creature*);

unsigned char g_dropLootStolen[kDropLootStolenBytes];
bool g_dropLootHookReady = false;

uint16_t ReadGoldCoinValueImm() {
    auto* p = reinterpret_cast<unsigned char*>(CWBase()) + kGoldCoinValueImmRva;
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

void WriteGoldCoinValueImm(uint16_t value) {
    char* p = reinterpret_cast<char*>(CWBase()) + kGoldCoinValueImmRva;
    WriteByte(p, static_cast<char>(value & 0xFF));
    WriteByte(p + 1, static_cast<char>((value >> 8) & 0xFF));
}

bool ShouldTryDwarfGoldDouble() {
    cube::Game* game = cube::GetGame();
    if (!game) {
        return false;
    }
    cube::Creature* player = game->GetPlayer();
    if (!player || !IsDwarf(player->entity_data.race)) {
        return false;
    }
    // Off leaves the coin immediate untouched. Check before the roll so a disabled dwarf does not consume it.
    if (!FeatureConfig::Instance().Enabled(Feature::DwarfGold)) {
        return false;
    }
    return (std::rand() % 100) < kDwarfGoldDoubleChancePercent;
}
} // namespace

__attribute__((naked)) void ASMOnDropLoot();

// Temporarily unhooks DropLoot, optionally doubles coin value for this call only, then rehooks.
extern "C" void HookedDropLoot(void* dropCtx, cube::Creature* creature) {
    void* target = CWOffset(kDropLootRva);
    if (!g_dropLootHookReady) {
        reinterpret_cast<DropLootFn>(target)(dropCtx, creature);
        return;
    }

    // Run the real prologue (stolen bytes), not our far jmp.
    MemoryHelper::PatchMemory(target, g_dropLootStolen, kDropLootStolenBytes);

    const uint16_t originalValue = ReadGoldCoinValueImm();
    bool boosted = false;
    if (ShouldTryDwarfGoldDouble()) {
        uint32_t doubled = static_cast<uint32_t>(originalValue) * 2u;
        if (doubled > 0xFFFFu) {
            doubled = 0xFFFFu;
        }
        if (doubled < 2u) {
            doubled = 2u;
        }
        WriteGoldCoinValueImm(static_cast<uint16_t>(doubled));
        boosted = true;
    }

    reinterpret_cast<DropLootFn>(target)(dropCtx, creature);

    if (boosted) {
        WriteGoldCoinValueImm(originalValue);
    }

    WriteFarJMP(target, reinterpret_cast<void*>(&ASMOnDropLoot));
}

__attribute__((naked)) void ASMOnDropLoot() {
    asm(".intel_syntax noprefix \n"
        // rcx = drop context, rdx = Creature* (game __fastcall into DropLoot).
        PREPARE_STACK
        "call HookedDropLoot \n"
        RESTORE_STACK
        "ret \n"
        ".att_syntax \n");
}

inline void InitializeDwarfGoldDropHook() {
    void* target = CWOffset(kDropLootRva);
    std::memcpy(g_dropLootStolen, target, kDropLootStolenBytes);
    WriteFarJMP(target, reinterpret_cast<void*>(&ASMOnDropLoot));
    g_dropLootHookReady = true;
}
