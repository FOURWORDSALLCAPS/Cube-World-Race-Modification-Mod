# Changelog

## [Unreleased]
- Lizardman / Frogman swim speed (movement hook `0x2BE3F2`, water blocks, boat gated by `anim_id == 64`)
- Undead / Vampire: block bed sleep (`anim_id == 56`); forbid innkeeper dialog (`InnKeeper=132`, Use block + `EndTalk`)
- Vampire: 15% lifesteal from physical melee hits via `server_updates.hit_packet_list`
- Docs: `docs/RE_FINDINGS.md` (CE/IDA memory bank for future work)

## [0.0.1] - 2026-05-22
- Adding mod
