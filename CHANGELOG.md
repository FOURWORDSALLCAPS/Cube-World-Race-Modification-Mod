# Changelog

## [Unreleased]

## [0.2.0] - 2026-12-15
- Toolchain: CWSDK **7.3** ([gijsgroenewegen/CWSDK](https://github.com/gijsgroenewegen/CWSDK) `@4709b77`) and Mod Launcher **`1.0.0-1_7_3`** (replace older `CubeModLoader.fip`)
- Optional `RaceModificationMod.ini` beside the DLL. The release file has every mechanic `on`; a missing file does the same. Set a line to `off` and restart to disable that mechanic
- Lizardman / Frogman swim speed (movement hook `0x2BE3F2`, water blocks, boat gated by `anim_id == 64`)
- Undead / Vampire: block bed sleep (`anim_id == 56`) on the host clock as well as the local view, including another player's bed, and keep that clock through the wake frame. Innkeeper night skip is allowed
- Undead / Vampire: day/night combat mult on AP / Spell Power / Haste (Morning −10%, Day −25%, Evening +10%, Night +25%); phase chat. The scale follows the host clock for every dark-race player, not only the local one
- Multiplayer: vampire heal still goes through the red leech buff, because that is what reaches the game's own HP add. The buff turns on while a hostile creature is within 12 blocks and drops about 3 seconds after the last one leaves. A hook on that add crashed and was removed
- Vampire: 15% lifesteal from physical melee hits via `server_updates.hit_packet_list`
- Vampire: 9% lifesteal from bow / crossbow / boomerang
- Vampire Bloodlust: thirst 0…1 over ~1 in-game day; scales Max HP / Attack Power; finishing blows (−0.25 thirst); session-only
- Clear session chat when leaving the world to the menu / character select, and force chat UI rebuild on next world enter
- Removed Elf mana-on-hit; Mage Elf still keeps Mana Gen +50%
- Vampire ninja / scout: Shift+Space flip keeps half its upward speed while flying (`kFlipUpScale`, movement step at `0x2BE3F2`)
- Vampire in the air: walk/Ctrl descends faster (`kDescendBlocks`); on the ground it still walks
- Dwarf: lamp diameter ×2.5 (hook RVA `0x5F6E0` → Creature `+0x198`; skill `+0xB74` alone is UI input only)
- Dwarf: 20% chance doubled coin drops only (DropLoot `0x2A6860`, coin value imm `0x2A7602+4`; gear/special untouched)

## [0.1.0] - 2026-05-24
- Ork: half stamina cost for climb and roll (memory patches for the game's stamina float loads)

## [0.0.1] - 2026-05-22
- Adding mod
