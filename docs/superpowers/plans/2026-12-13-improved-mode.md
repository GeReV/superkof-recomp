# Improved Mode Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Two modes, switchable at any moment of play: Original, which matches the 1991 game exactly, and Improved, whose features can be switched one by one and may change the rules.

**Architecture:** The trial on this branch (`e24b722`) already has the modes, the switches and fast movement; the owner tried it and it feels right. This plan keeps that movement as it is and finishes what the trial left rough: a sign on the screen, touching things where the player is seen, the follower, and tests for the risky places.

**Tech Stack:** C99, the headless host, the existing trace tools.

**Spec:** `docs/superpowers/specs/2026-12-12-superkof-c-port-design.md`, sections 2, 6 and 7, which Task 5 updates. Where they differ from this plan, the owner's decisions below are newer.

## Global Constraints

- In Original, state and picture traces stay identical to the Pascal's, and nothing of `game/quick.c` runs.
- Zeroed `game_options` mean: no improvements. Traces and older tests rely on it.
- The feel the owner approved does not change: `STEPS` 4, 2 pixels a step, the jump's speeds, the glide to the next column, the first step at the key press, the camera's rules. `tests/c/test_quick.c` pins them.
- `object.x` stays in columns. Pixels beside the column live in `struct quick`.
- `game -> render -> host/host.h`; no host `#ifdef`s in `game/` or `render/`; `wcc386 -za99 -wx -we`; integers only; lines up to 120.
- `../superkof-re` is read-only. Stage files by name. Nothing is merged without the owner's word.

## Decisions

The owner's:

1. Two modes, switched in the middle of play; only Improved may differ from the original.
2. Each improvement has its own switch.
3. The frame rate is 30 unless given, and a key switches between 30 and 60 in play.

Made here:

4. **Keys:** F9 the mode, F7 fast movement, F8 smooth motion, F6 the frame rate: from 60 to 30, from anything else to 60.
   In Original, F6 to F8 change nothing and show that it is Original. Improved with both on is the start; `--original` starts in Original. Choices are not saved between runs.
5. **Smooth motion without fast movement** keeps its look-ahead, and so its sliding back. It is there for who switches fast movement off on purpose.
6. **Shots and doors stay on the updates.** The look-ahead shows a shot at once already, and a tap on Down is never lost. Moving them would change what was approved and gain nothing visible.
7. **Touching stays on the updates too, but uses the player's true pixels.** A player 16 pixels wide moves 8 in an update, so nothing is passed unnoticed.
8. **A short jump stays 6 to 8 pixels higher than the original's.** It is part of what was approved.
9. **The follower's fine path is only a picture.** Its object still moves by the original's rules, so switching modes needs no repair.

## Review Focus

1. F7, F8 or F9 in a jump, between two columns, while dying, during a door, the scroll-in, help, pause, the title: no crash, no leap, no stuck player (Task 4).
2. Landing on a monster's edge, on two monsters, on one just killed: one bounce, one hit (Task 3).
3. A jump the original makes is possible in Improved, and a gap that catches the player there does so here (Task 3).
4. The last boss's arena, where the camera follows other rules, and levels 8, 12 and 16 (Task 4).
5. An item or a monster beside the player by a few pixels: it counts when it looks like a touch, and never twice (Task 1).

## Files

| file | change |
|---|---|
| `game/collision.[ch]`, `game/player.c` | touching in pixels |
| `game/quick.[ch]`, `game/game.h` | the follower's path |
| `game/notice.[ch]` | new: the sign on the screen |
| `game/motion.c`, `game/wait.c`, `host/` | show the sign; `host_set_title` goes away again |
| `tests/c/test_quick.c`, `test_notice.c`, `trace_main.c`, `tests/tools/test_traces.py` | tests |
| `README.md`, `docs/DEVIATIONS.md`, the spec | documents |

### Task 0: 30 pictures a second, or 60 with F6

**Files:** Modify `game/game.[ch]`, `game/motion.[ch]`, `game/wait.c`, `game/types.h`, `app/main.c`, `README.md`. Test: `tests/c/test_wait.c`, `tests/c/test_quick.c`.

**Interfaces:**
- `DEFAULT_FPS` 30, `FASTER_FPS` 60, `SCAN_F6` 64.
- `void motion_set_frame_rate(struct game *g, unsigned fps)`: asks the host and starts the pacer anew. `game_run` uses it too.

- [ ] **Step 1: Write the failing tests:** F6 takes the pacer from 30 to 60 and back, from 144 to 60, does nothing in Original, and never reaches the game; F6 in a walk on a 60 Hz display makes no picture step over 5 pixels and none backwards, and the rate seen changes.
- [ ] **Step 2: Run** them. Expected: fail.
- [ ] **Step 3: Implement**, run `make test`, and commit "feat: 30 pictures a second, 60 with F6".

### Task 1: Touch what the player is seen to touch

**Files:** Modify `game/collision.[ch]`, `game/quick.[ch]`. Test: `tests/c/test_quick.c`.

**Interfaces:**
- Produces: `int quick_pixels_beside(const struct game *g)`: `g->quick.beside` while fast movement runs, else 0.
- `touches_player` in `collision.c` compares in pixels: the player's body is 16 x 19 at `x * COLUMN_W + quick_pixels_beside(g)`. With 0 it gives what it gives today.

- [ ] **Step 1: Write the failing tests** `test_touching_by_pixels` in `test_quick.c`. Place an item (`KIND_ITEM`, `ITEM_RUBY`, hp 1) at column 8, call `coll_build_object_blocks` and `coll_find_touched_enemy_or_item` with the player at column 6, `quick.running` true and `quick.beside` set:
  - `beside` 0, -2, -4: not touched. `beside` 2: touched (this one fails today).
  - The same from the other side: player at column 10, `beside` -2: touched; 0 and 2: not.
  - `quick.running` false and `beside` 2: not touched.
  - `coll_player_touches_deadly` with a `CLASS_DEADLY` block: the same five results.
- [ ] **Step 2: Write** `test_item_counts_once`: walk over a ruby with fast movement at key delays 0 to 100 ms in steps of 20; the score is 1000 each time.
- [ ] **Step 3: Run** `build/test_quick`. Expected: `test_touching_by_pixels` fails, `test_item_counts_once` passes.
- [ ] **Step 4: Implement**, then run `make test`. Expected: all pass, traces included.
- [ ] **Step 5: Commit** "feat: fast movement touches things by the pixel".

### Task 2: The follower on the player's path

**Files:** Modify `game/game.h`, `game/quick.[ch]`, `game/player.[ch]`. Test: `tests/c/test_quick.c`.

**Interfaces:**
- `struct quick` gains a ring of the last `FOLLOWER_STEPS + 1` = 9 places, each with x, y and the player's frame. A step adds one only if the player's x or y changed. The original's follower is two updates of movement behind, which is 8 steps.
- `player.h` exports `uint8_t player_follower_frame(uint8_t player_frame)`, today's static `follower_frame`.
- `quick_place_player` also places `ID_FOLLOWER`: between the ring's two oldest places by the same progress as the player, 3 pixels lower, with the follower sprite's frame for the older place. The ring starts filled with the player's place when fast movement starts, and when the follower is picked up.

- [ ] **Step 1: Write the failing tests:**
  - `test_follower_walks_evenly`: follower on, walk right for 10 updates at 30 on 60 Hz. Its picture steps are 2 or 3 pixels, never backwards, and it ends 64 pixels behind the player.
  - `test_follower_takes_the_players_path`: walk and jump. Each place where the follower is seen, less the 3 pixels, is within 2 pixels of one where the player was seen.
  - `test_follower_after_switching`: F9 in the walk: no step over 16 pixels.

  Give the follower's sprite a colour of its own in the test's `start`, so it can be told apart.
- [ ] **Step 2: Run** `build/test_quick`. Expected: the first two fail.
- [ ] **Step 3: Implement**, then run `make test`. Expected: all pass.
- [ ] **Step 4: Commit** "feat: the follower keeps to the player's path".

### Task 3: Jumps, platforms and monsters

**Files:** Test: `tests/c/test_quick.c`. Modify `game/quick.c` only if a test finds a mistake.

No behaviour is planned here; a test that fails is either a mistake to fix or, if fixing it would change the approved feel, a ruling to report.

- [ ] **Step 1: Write** these tests. "Both" means played with the original's rules and with fast movement, at key delays 0 to 100 ms in steps of 20.
  - `test_reach`, both: a full running jump from a ledge over gaps of 1 to 8 tiles and up steps of 1 to 3 tiles. Every one that any delay of the original makes, some delay of fast movement makes; and fast movement makes no gap more than one tile wider.
  - `test_platform_from_below`, both: jumping up through a `CLASS_PLATFORM` tile lands on it, and one jump gives one jump: the height with Up released in the air is never more than one full jump.
  - `test_platform_edge`, both: walking off falls; landing with 2 pixels of the body over the edge stands.
  - `test_low_ceiling`, both: a jump under a ceiling one tile above the head ends at the ceiling and comes down; the player is never inside a solid tile (checked at every step in pixels).
  - `test_stomp`: falling on a `KIND_SLOW_WALKER` of hp 4 at -6 to +6 pixels beside its edge: hp falls by 2 for each bounce, the player loses no energy and rises again.
  - `test_stomp_on_two`: two monsters side by side: one bounce, one of them hit.
  - `test_monster_runs_into_player`: energy is taken once, as much as in the original.
  - `test_monsters_keep_pace`: the player walks to and fro next to a patrolling monster at 30 on 60 Hz: the monster's picture steps stay within 1 pixel of each other.
- [ ] **Step 2: Run** `build/test_quick`. For each failure, first check the test against the original's rules, then fix or rule.
- [ ] **Step 3: Check that the tests can fail:** with `way_after` rounding down instead of up, and with `meet_ground` also called on the way up, at least one test each must fail. Restore.
- [ ] **Step 4: Run** `make test`, then commit "test: jumps, platforms and monsters with fast movement".

### Task 4: Switching anywhere

**Files:** Modify `tests/c/trace_main.c`, `tests/tools/test_traces.py`, `Makefile` if needed; `game/` only for what is found.

**Interfaces:**
- `trace_main --switch SEED`: plays like `--quick` and presses F6, F7, F8 or F9 at random delays, on average every fourth update, also before key waits and on the title. At every picture it checks:
  - the player's pixel place and the camera are inside the level;
  - without a room change, death or a switch to Original since the last picture, the player moved by at most 8 pixels sideways;
  - in Original for more than 2 updates: `quick.running` is false and `quick.beside` is 0.

- [ ] **Step 1: Write** `--switch` and `test_switching_survives`, each script with seeds 1 to 3.
- [ ] **Step 2: Run** it. Fix what it finds, each with a small test in `test_quick.c` that fails first.
- [ ] **Step 3: Write** `test_original_after_switching`: F9 twice in the lobby, before the script's first key, with `--original`: the state trace equals the one without switching.
- [ ] **Step 4: Run** `make test` and `make test-asan`. Expected: all pass.
- [ ] **Step 5: Commit** "test: switch modes at any moment".

### Task 5: The sign on the screen, and the documents

**Files:** Create `game/notice.[ch]`, `tests/c/test_notice.c`. Modify `game/motion.[ch]`, `game/wait.c`, `game/game.h`, `host/host.h` and both hosts, `CMakeLists.txt`, `README.md`, `docs/DEVIATIONS.md`, the spec.

**Interfaces:**
- `void notice_show(struct game *g, const char *text)`: shows `text` for `NOTICE_MS` = 1500, replacing an older one.
- `void notice_draw(const struct game *g, uint8_t *pixels)`: draws it, if its time is not over, into a 320x200 picture: 5x7 letters at twice their size, white with a black edge, centred in the playfield, its top at pixel 24. The font is ours, in `notice.c`: the game's has only Hebrew letters and digits.
- It is drawn into the picture on its way to `host_present`, never into the game's two pages.
- Texts: `ORIGINAL`, `IMPROVED`, `30 FPS`, `60 FPS`, `FAST MOVEMENT ON`, `FAST MOVEMENT OFF`, `SMOOTH ON`, `SMOOTH OFF`. `motion_show_mode` and `host_set_title` are removed, and the window is called "Super Kof" again.

- [ ] **Step 1: Write the failing tests** in `test_notice.c`: the sign changes pixels of the picture and none of the game's pages; it is gone after 1500 ms, in a room, in a picture that waits for a key, and in Original; a second text replaces the first; every text fits into 192 pixels; F7 in Original shows `ORIGINAL` and changes no switch.
- [ ] **Step 2: Run** it. Expected: does not build; after adding empty functions, fails.
- [ ] **Step 3: Implement**, then look at each text in a real picture written by the headless host.
- [ ] **Step 4: Update the documents:**
  - Spec section 2 and 6: the two modes and the decisions above, with the date. Section 7: fidelity is about Original.
  - `DEVIATIONS.md`: split into "in both modes" and "only in Improved": fast movement, higher short jumps, touching by the pixel, the tap that counts, smooth motion. `--original` instead of `--classic`.
  - `README.md`: drop "It is a trial" and the window's title; describe the modes.
- [ ] **Step 5: Run** `make test`, `make test-asan`, `make dos-check`. Expected: all pass.
- [ ] **Step 6: Commit** "feat: show the mode on the screen".

### After the tasks

One fresh reviewer over `main..improved-trial`, with this plan's Review Focus; one pass of fixes; then the owner tries it in WSL and on Windows and decides about merging.
