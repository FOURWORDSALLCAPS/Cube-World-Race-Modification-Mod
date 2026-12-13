# Cube-World-Race-Modification-Mod

A mod for Cube World that adds racial traits to characters.
Each race receives unique bonuses and penalties to their stats.

**Target game:** Cube World Steam **1.0.0-1**. Hardcoded memory addresses (RVAs), instruction patches, and animation ids assume that build; other versions need those addresses re-checked.

## Installing

The DLL alone is the full mod. Every mechanic is on. You do not need an extra file to play.

1. Install [Cube World Mod Launcher](https://github.com/ChrisMiuchiz/Cube-World-Mod-Launcher)
2. Download `RaceModificationMod.dll` from [releases](https://github.com/FOURWORDSALLCAPS/Cube-World-Race-Modification-Mod/releases)
3. Place the `.dll` in the `Mods` folder
4. Launch the game

## Racial Traits

Percentages below are relative to the vanilla base (e.g. `×1.3` → **+30%**). Female playable characters use race id + 1 and get the same traits.

| Race | Bonuses | Penalties |
|------|---------|-----------|
| **Human** | +10% Max HP, +20% Stamina Regeneration | — |
| **Elf (Mage)** | +30% Spell Power, +50% Mana Generation | — |
| **Elf (Other)** | 0.75% mana restore from physical melee hits | -15% Max HP |
| **Dwarf** | +30% Armor, +150% Lamp diameter, 20% chance doubled coin drops | -20% Attack Speed |
| **Ork** | +40% Attack Power, +30% Max HP, +50% Size, half climb/roll/dive stamina cost | -30% Stamina Regeneration, -20% Attack Speed |
| **Goblin** | +30% Attack Speed, -30% Size | -50% Max HP, -20% Attack Power, -20% Armor |
| **Lizardman** | +100% Swimming Speed, +20% Critical Chance | — |
| **Undead** | +20% Attack Speed, +20% Attack Power, +20% Critical Chance; night/evening combat bonus | -25% Max HP, -25% Armor; cannot sleep / inn time-skip; morning/day combat penalty |
| **Vampire** | 15% lifesteal melee / 9% bow·crossbow·boomerang; night/evening combat bonus | Cannot sleep / inn time-skip; morning/day combat penalty; Bloodlust (thirst over ~1 in-game day → up to −40% Max HP / −20% Attack Power; kills ease thirst); no staff/wand on-hit yet |
| **Frogman** | +150% Swimming Speed, +30% Spell Power | -15% Armor |

## How It Works

- Most combat stats use the game’s calculation callbacks (Max HP, Armor, Attack Power, Spell Power, Critical Chance, Attack Speed / haste, Stamina Regeneration, Mana Generation).
- **Size** (Ork / Goblin) is applied each tick via appearance scale.
- **Swim speed** (Lizardman / Frogman) uses a movement hook — the swimming skill field alone does not change physics. Boat movement is not boosted.
- **Ork** climb / roll / dive stamina costs are halved by patching the game’s stamina float constants.
- **Undead / Vampire** cannot sleep on beds and cannot open innkeeper dialog (no time skip); innkeeper replies with a refuse chat line.
- **Undead / Vampire** day cycle (Attack Power, Spell Power, Attack Speed): Morning 5–9 −10%, Day 9–17 −25%, Evening 17–21 +10%, Night 21–5 +25%. Chat announces each phase change. Does not change Max HP (Vampire Bloodlust still can).
- **Vampire** heals for 15% of damage from physical melee hits, or 9% from bow / crossbow / boomerang. Staff / wand have no on-hit drain yet.
- **Vampire** ninja and scout (town subclass) keep half of the Shift+Space flip's upward speed (`kFlipUpScale`). The race already flies, so the full impulse was launching them. Warrior spin-jump is unchanged.
- **Vampire** in the air drops faster while the walk key (Ctrl) is held (`kDescendBlocks`). On the ground that key still walks.
- **Vampire Bloodlust** (session-only): thirst rises over ~1 in-game day without kills (up to −40% Max HP and −20% Attack Power). Finishing blows by the player ease thirst (−0.25 each; town NPCs / other players do not count). Chat shows thirst % every 10% and on feed. Resets on logout / race change.
- **Chat** is session-wide; leaving a world to the menu / character select clears the chat log so previous notices do not stick on the next character.
- **Elf (non-Mage)** restores mana for 0.75% of damage dealt by the same physical melee hits (replaces Mana Generation; Mage keeps Spell Power + Mana Gen instead).
- **Dwarf** lamp diameter is ×2.5 via hook on the diameter formula (`sub` at RVA `0x5F6E0`); result is stored at Creature `+0x198` each tick (UI radius = diameter/2).
- **Dwarf** has a 20% chance to double **coin** value on creature loot drops (DropLoot RVA `0x2A6860`, coin imm at `0x2A7602+4`); gear and other loot are unchanged.

## Turning a mechanic off

Skip this section if you only want to play. With no ini, every mechanic stays on.

The release includes [`RaceModificationMod.ini`](RaceModificationMod.ini). Every line in that file is `on`. To disable something:

1. Download `RaceModificationMod.ini` from the same [release](https://github.com/FOURWORDSALLCAPS/Cube-World-Race-Modification-Mod/releases) as the DLL
2. Change the lines you want from `on` to `off`
3. Put the file in `Mods`, next to `RaceModificationMod.dll`
4. Restart the game

Deleting the ini, or leaving a line as `on`, turns that mechanic back on. Values are only `on` or `off` (`true` / `false`, `1` / `0`). Anything else is ignored and the mechanic stays on. Racial stat percentages are not in this file.

- `dark_time` — Undead and Vampire deal more or less damage as the day turns to night.
- `dark_rest` — Undead and Vampire cannot sleep in a bed or skip time at an inn.
- `vampire_lifesteal` — Vampire heals from melee hits, and a little from bows, crossbows, and boomerangs.
- `vampire_bloodlust` — Vampire grows thirsty without kills and loses Max HP and Attack Power until they feed.
- `elf_mana_on_hit` — Elves who are not Mages restore mana when a physical melee hit lands.
- `dwarf_lamp` — Dwarf lamp light reaches farther.
- `dwarf_gold` — Dwarf sometimes gets coin drops worth twice as much.
- `swim_speed` — Lizardman and Frogman swim faster; boats are unchanged.
- `appearance_scale` — Ork is larger and Goblin is smaller.
- `ork_stamina_cost` — Ork spends less stamina to climb, roll, and dive.
