# Cube-World-Race-Modification-Mod

A mod for Cube World that adds racial traits to characters.
Each race receives unique bonuses and penalties to their stats.

**Current release:** **0.2.0**

**Target game:** Cube World Steam **1.0.0-1**. Hardcoded memory addresses (RVAs), instruction patches, and animation ids assume that build; other versions need those addresses re-checked.

## Installing

The DLL alone is the full mod. Every mechanic is on. You do not need an extra file to play.

1. Install [Cube World Mod Launcher `1.0.0-1_7_3`](https://github.com/gijsgroenewegen/Cube-World-Mod-Launcher/releases/tag/1.0.0-1_7_3) (`CubeModLoader.fip` next to `cubeworld.exe`)
2. Download `RaceModificationMod.dll` from [releases](https://github.com/FOURWORDSALLCAPS/Cube-World-Race-Modification-Mod/releases)
3. Place the `.dll` in the `Mods` folder
4. Launch the game

## Racial Traits

Percentages below are relative to the vanilla base (e.g. `×1.3` → **+30%**). Female playable characters use race id + 1 and get the same traits.

| Race | Bonuses | Penalties |
|------|---------|-----------|
| **Human** | +10% Max HP, +20% Stamina Regeneration | — |
| **Elf (Mage)** | +30% Spell Power, +50% Mana Generation | — |
| **Elf (Other)** | — | -15% Max HP |
| **Dwarf** | +30% Armor, +150% Lamp diameter, 20% chance doubled coin drops | -20% Attack Speed |
| **Ork** | +40% Attack Power, +30% Max HP, +50% Size, half climb/roll/dive stamina cost | -30% Stamina Regeneration, -20% Attack Speed |
| **Goblin** | +30% Attack Speed, -30% Size | -50% Max HP, -20% Attack Power, -20% Armor |
| **Lizardman** | +100% Swimming Speed, +20% Critical Chance | — |
| **Undead** | +20% Attack Speed, +20% Attack Power, +20% Critical Chance; night/evening combat bonus | -25% Max HP, -25% Armor; cannot sleep in a bed; morning/day combat penalty |
| **Vampire** | 15% lifesteal melee / 9% bow·crossbow·boomerang; night/evening combat bonus | Cannot sleep in a bed; morning/day combat penalty; Bloodlust (thirst over ~1 in-game day → up to −40% Max HP / −20% Attack Power; kills ease thirst); no staff/wand on-hit yet |
| **Frogman** | +150% Swimming Speed, +30% Spell Power | -15% Armor |

## How It Works

Most combat stats go through the game’s calculation callbacks. A few traits need extra paths:

- **Size / swim / Ork stamina** — appearance scale each tick; movement hook for swim (boats unchanged); patched stamina floats for climb, roll, and dive.
- **Undead / Vampire** — beds do not sleep or skip time; an innkeeper still can. Day and night scale Attack Power, Spell Power, and Attack Speed (morning −10%, day −25%, evening +10%, night +25%).
- **Vampire** — heals from melee and bow hits while a short combat buff is up near hostiles. Bloodlust grows without kills and eases on finishing blows. Ninja/scout flip launch is softened; Ctrl drops faster in the air.
- **Dwarf** — farther lamp light; sometimes doubled coin drops.
- **Chat** — cleared when leaving a world so lines do not stick on the next character.

## Turning a mechanic off

Skip this section if you only want to play. With no ini, every mechanic stays on.

The release includes [`RaceModificationMod.ini`](RaceModificationMod.ini). Every line in that file is `on`. To disable something:

1. Download `RaceModificationMod.ini` from the same [release](https://github.com/FOURWORDSALLCAPS/Cube-World-Race-Modification-Mod/releases) as the DLL
2. Change the lines you want from `on` to `off`
3. Put the file in `Mods`, next to `RaceModificationMod.dll`
4. Restart the game

Deleting the ini, or leaving a line as `on`, turns that mechanic back on. Values are only `on` or `off` (`true` / `false`, `1` / `0`). Anything else is ignored and the mechanic stays on. Racial stat percentages are not in this file.

- `dark_time` — Undead and Vampire deal more or less damage as the day turns to night.
- `dark_rest` — Undead and Vampire cannot sleep in a bed. Innkeeper night skip stays available.
- `vampire_lifesteal` — Vampire heals from melee hits, and a little from bows, crossbows, and boomerangs.
- `vampire_bloodlust` — Vampire grows thirsty without kills and loses Max HP and Attack Power until they feed.
- `dwarf_lamp` — Dwarf lamp light reaches farther.
- `dwarf_gold` — Dwarf sometimes gets coin drops worth twice as much.
- `swim_speed` — Lizardman and Frogman swim faster; boats are unchanged.
- `appearance_scale` — Ork is larger and Goblin is smaller.
- `ork_stamina_cost` — Ork spends less stamina to climb, roll, and dive.

## Acknowledgments

- [AbsoluteHawk](https://github.com/AbsoluteHawk) — thank you for testing and helping catch issues before release
- The [Cube World Discord](https://discord.gg/cubeworld) community — thank you for the support and help spreading the word
