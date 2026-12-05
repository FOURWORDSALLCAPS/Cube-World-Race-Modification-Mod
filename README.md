# Cube-World-Race-Modification-Mod

A mod for Cube World that adds racial traits to characters.
Each race receives unique bonuses and penalties to their stats.

**Target game:** Cube World Steam **1.0.0-1**. Hardcoded memory addresses (RVAs), instruction patches, and animation ids assume that build. Other versions need those addresses re-checked — see [`docs/RE_FINDINGS.md`](docs/RE_FINDINGS.md).

## Installing

1. Install [Cube World Mod Launcher](https://github.com/ChrisMiuchiz/Cube-World-Mod-Launcher)
2. Download `RaceModificationMod.dll` from [releases](https://github.com/FOURWORDSALLCAPS/Cube-World-Race-Modification-Mod/releases)
3. Place `.dll` in `Mods` folder
4. Launch the game

## Racial Traits

| Race | Bonuses | Penalties |
|------|---------|-----------|
| **Human** | +10% Max HP, +20% Stamina Regeneration | — |
| **Elf (Mage)** | +30% Spell Power, +50% Mana Generation | — |
| **Elf (Other)** | +30% Mana on Hit | -15% Max HP |
| **Dwarf** | +30% Armor, +50% Lamp Radius | -20% Attack Speed |
| **Ork** | +40% Attack Power, +30% Max HP, +30% Size | -30% Stamina Regen, -20% Attack Speed |
| **Goblin** | +30% Attack Speed, +50% Climbing Speed, -30% Size | -20% Attack Power, -20% Armor |
| **Lizardman** | +100% Swimming Speed, +20% Critical Chance | — |
| **Undead** | +20% Attack Speed, +20% Attack Power, +20% Critical Chance | -25% Max HP, -25% Armor; cannot sleep / inn time-skip |
| **Vampire** | 15% lifesteal from physical melee hits | Cannot sleep / inn time-skip |
| **Frogman** | +150% Swimming Speed, +30% Spell Power | -15% Armor |

## How It Works

- Bonuses and penalties are applied as percentage multipliers to base stats.
- Changes take effect immediately upon entering the game with a character.
- Stats affected: Max HP, Armor, Attack Power, Spell Power, Critical Chance, Attack Speed, Stamina Regeneration, Mana Generation, Size, Swimming Speed, Climbing Speed, Lamp Radius.
- Elf bonuses depend on class: Mage receives Spell Power and Mana Generation bonuses; other classes receive Mana on Hit but suffer HP penalty.
- Most stats use the game's calculation callbacks; **swim speed** is applied via a movement hook (skill field is UI-only) — see `docs/RE_FINDINGS.md`.
- **Undead / Vampire** cannot sleep on beds and cannot open innkeeper dialog (no time skip).
- **Vampire** heals for 15% of damage dealt by physical melee hits (fists / swords / axes / maces / daggers / great-weapons; not bow / staff / wand / boomerang).

## Dev / agent context

Collaboration is **Mode A** (agent codes; you build/playtest on Windows):

- [`docs/COLLAB_PLAYBOOK.md`](docs/COLLAB_PLAYBOOK.md) — workflow, build, CE/IDA checklists  
- [`docs/RE_FINDINGS.md`](docs/RE_FINDINGS.md) — Creature offsets, movement RVA, swim/boat lessons (read first on RE tasks)  
- [`notes/`](notes/) — per-feature session notes
