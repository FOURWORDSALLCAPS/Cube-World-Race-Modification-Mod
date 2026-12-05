# Note: dark-race-sleep-ban

- **Date:** 2026-12-05
- **Goal:** Forbid Undead/Vampire bed sleep and innkeeper time-skip.
- **Game build:** 1.0.0-1
- **Status:** Sleep `anim_id = 56`; inn dialog forbidden for dark races (`InnKeeper = 132`).

## Rejected approach

Global “abnormal clock” + fake `DIK_W` wake — **rejected**. Closes menus / fights UI every tick. Do not restore.

## Current approach

| Path | Gate | Action for dark race |
|------|------|----------------------|
| Bed / bedroll | `animation_state_id == 56` | Set anim → 0, restore day/time sample |
| Innkeeper | `classType == 132` / `field_1EA0 == 132` | Block Use near innkeeper; if open → `EndTalk` + clear fields + restore clock |

`kSleepAnimationStateId = **56**` (CE, bed).

NPC class ids: [`src/enums/npc_class_types.h`](../src/enums/npc_class_types.h) from [gijsgroenewegen/CWSDK](https://github.com/gijsgroenewegen/CWSDK) `Creature::ClassType`.

---

## CE: find sleep `anim_id` (click-by-click)

Same field as boat (`64`). Offset from Creature base: **`+0xC44`** (`current_animation_state_id`, 4 Bytes).

### A) Find Creature base

1. Launch game → enter world (use **Human** so sleep works).
2. Cheat Engine → attach to `cubeworld.exe`. Prefer **VEH Debugger**.
3. Scan HP (Float with decimals):
   - Value Type: **Float**
   - Scan Type: **Unknown initial value** → First Scan
   - Take damage → **Decreased value** → Next Scan (repeat)
   - Narrow with **Value between** around current HP
4. Confirm: change candidate to `200` → in-game HP updates.
5. **Creature base = HP address − `0x180`** (hex).
6. Verify: add `base + 0x10` as **8 Bytes** (`posX`) — value changes when you walk. If `?`, base is stale → re-find HP.

### B) Watch animation id

1. In CE Memory View / address list, add:
   - Address: `base + C44`
   - Type: **4 Bytes**
   - Description: `anim_id`
2. Optional companions (same session table):
   - `base + 5C` → `flags` (4 Bytes)
   - `base + 128` → `binary_toggles` (2 Bytes)

### C) Capture sleep vs land

1. Stand on land → note `anim_id` (expect **0**, like swim/land in boat tests).
2. Press **E** on a bed or bedroll → enter sleep (time should speed up).
3. **While still asleep**, read `anim_id`. That value is the candidate (must be **≠ 0** and **≠ 64**).
4. Get up → confirm `anim_id` returns to **0** (or previous).
5. Repeat once on bedroll if different furniture type; expect the **same** id.

### D) Sanity checks

| State | Expected `anim_id` |
|-------|-------------------|
| Land / walk | 0 (typical) |
| Boat | **64** (confirmed) |
| Sleep | **56** (CE confirmed) |
| After wake | back to 0 |

If sleep stays `0`: anim is not the gate — also record `flags` / `binary_toggles` before/during/after and send that table instead.

### E) Send back

Fill and paste (or update this file):

| Item | Value |
|------|--------|
| Land anim | |
| Sleep anim | |
| Wake anim | |
| flags land / sleep | |
| toggles land / sleep | |
| Screenshot | CE address list while asleep |

Then agent sets `kSleepAnimationStateId` and you rebuild.

---

## CE: verify innkeeper class (optional)

1. With NPC dialog / inn UI open, find Game object is harder; easier path after rebuild: playtest Undead vs Human at inn.
2. Reference: gijs `ClassType::InnKeeper = 132`, exposed as `game->field_1EA0` while interacting.

---

## Playtest matrix (after sleep id wired)

| Race | Bed | Innkeeper |
|------|-----|-----------|
| Human | sleeps, time accelerates | skip to morning |
| Undead / Vampire | cannot stay asleep; clock unchanged | no dialog (Use blocked / EndTalk) |

## Conclusion

- Menu-breaking wake: **rejected**
- InnKeeper **132** + `field_1EA0`: **in code**, needs playtest
- Sleep: **blocked on CE anim_id**
