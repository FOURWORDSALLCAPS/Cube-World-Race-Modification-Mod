# Note: vampire-lifesteal

- **Date:** 2026-12-05
- **Goal:** Vampire heals 15% of damage dealt by physical melee hits only
- **Hypothesis:** `host.world.server_updates.hit_packet_list` receives `SU_HitPacket` for player melee hits each tick; weapon category/id can gate physical melee; writing `entity_data.HP` heals
- **Game build:** 1.0.0-1 (confirm if different)
- **Mods loaded:** RaceModificationMod only preferred for first test

## Setup

- Race / class / character: Vampire (male or female), melee class (Warrior / Rogue preferred)
- Tool: in-game playtest first; CE if heal amount looks wrong

## Playtest checklist

1. Build `x64-Clang-Release`, copy DLL to `Mods`, start game with mods **Yes**.
2. Vampire + sword/axe/mace/dagger/fist: fight a mob — HP should rise ~15% of floating damage numbers (cap at max HP).
3. Same character with **bow / staff / wand / boomerang**: hits should **not** heal.
4. Empty hands punch (if available): should heal.
5. Non-Vampire race: no heal from hits.
6. Optional CE: while fighting, watch player HP float (`base + 0x180`) tick up on melee connect.

## Findings

| Item | Value |
|------|--------|
| RVA / address | (none yet — CWSDK list poll) |
| Offset from Creature (if known) | HP `+0x180` |
| Behavior before | Vampire: sleep/inn ban only |
| Behavior after | (fill after playtest) |

## If no heal

1. Confirm Vampire race id 97/98 in CE (`base + 0x64`).
2. Check whether `hit_packet_list` is empty every frame (host clears before `OnGameTick`) → need ASM damage hook.
3. MegaMod reference RVAs (1.0.0-1): gold-on-hit `0x29E486`, death `0x29E494` — candidate area for a dedicated hit hook.
4. If heal amount is tiny/huge: `damage_value` may be int vs float-bits — note observed numbers here.

## Conclusion

- Hypothesis confirmed / rejected / unclear
- Next step for agent:
- If durable: update `docs/RE_FINDINGS.md`
