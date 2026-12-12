#include "stamina_cost.h"
#include "../../CWSDK/cwsdk.h"
#include "../config/feature_config.h"
#include "../enums/races.h"
#include "../memory_helper.h"

namespace {

// Ork pays half for climb, roll, and dive. Every other race keeps the vanilla cost.
float OrkHalf(unsigned int race) {
    switch ((Race)race) {
    case Race::ORK:
    case (Race)((unsigned int)Race::ORK + 1):
        return 0.5f;
    default:
        return 1.0f;
    }
}

} // namespace

namespace StaminaCost {

void Install() {
    uint64_t base = MemoryHelper::GetCubeBase();

    // These two sites normally hard-code how roll / dive stamina is loaded.
    // We rewrite the movss instructions so they pull from float constants that
    // Apply can overwrite per race (see addresses below).
    // Bytes are: movss xmm13/xmm11, [rip+disp] — only the displacement differs.
    unsigned char rollBytes[] = { 0xF3, 0x44, 0x0F, 0x10, 0x2D, 0x31, 0x2D, 0x19, 0x00 };
    void* rollAddr = (void*)(base + 0x2DF4CE);
    MemoryHelper::PatchMemory(rollAddr, rollBytes, sizeof(rollBytes));

    unsigned char diveBytes[] = { 0xF3, 0x44, 0x0F, 0x10, 0x1D, 0x01, 0x2C, 0x19, 0x00 };
    void* diveAddr = (void*)(base + 0x2DF616);
    MemoryHelper::PatchMemory(diveAddr, diveBytes, sizeof(diveBytes));
}

void Apply(cube::Creature* player) {
    if (!player) {
        return;
    }
    uint64_t base = MemoryHelper::GetCubeBase();

    // The patched instructions always read these floats. Off writes the vanilla
    // baselines (climb 0.00025, roll 0.25, dive 0.001) instead of skipping the store.
    const bool enabled = FeatureConfig::Instance().Enabled(Feature::OrkStaminaCost);
    const float mult = enabled ? OrkHalf(player->entity_data.race) : 1.0f;

    float* costAddr = (float*)(base + 0x472208);
    MemoryHelper::PatchMemory(costAddr, 0.00025f * mult);

    float* rollCostAddr = (float*)(base + 0x4AC95C);
    MemoryHelper::PatchMemory(rollCostAddr, 0.25f * mult);

    float* diveCostAddr = (float*)(base + 0x472220);
    MemoryHelper::PatchMemory(diveCostAddr, 0.001f * mult);
}

} // namespace StaminaCost
