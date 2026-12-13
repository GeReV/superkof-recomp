# Stage 2: Game Logic Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The whole game runs in C, and its state and pixels match the original Pascal, update by update.

**Architecture:** All game state lives in one `struct game`, passed by pointer. Routines are translated one by one from the Pascal, split into small files. An instrumented copy of the Pascal, run unattended in DOSBox-X, plays key scripts and writes its state after every update. The C game plays the same scripts on a headless host, and a tool reports the first difference.

**Tech Stack:** C99, CMake, SDL 3, Python 3.11+ under uv, pytest. For the reference: Turbo Pascal 6 and DOSBox-X from `../superkof-re/toolchain`.

**Spec:** `docs/superpowers/specs/2026-12-12-superkof-c-port-design.md`, sections 4.1, 4.3, 4.4, 7 and 8.

## Global Constraints

- `../superkof-re` is **read-only**. Its tools are called with output folders inside this repository's `build/`.
- The EGA side of every `$IFDEF` is the reference: `EMONKEY.PAS`, `MONKEY.INC`, `M1..M5.INC`, `KBD.PAS`, `SOUND.PAS`.
- `game -> render -> host/host.h` and `game -> host/host.h`. No platform headers or host `#ifdef`s in `game/` or `render/`.
- C99 as accepted by `wcc386 -za99`, gcc, clang and MSVC 2022. No VLAs, no extensions, no floating point in `game/`.
- `snake_case`; enums for kinds, items, doors and sounds; braces on every body; each function that reproduces a Pascal routine names it in a comment.
- Objects keep the original numbering: 0 is the follower, 1 the player. Frames count from 1.
- Pascal's 8- and 16-bit wrapping is written as explicit casts.
- The order of effects and of random draws never changes.
- No game file, pixel dump or extracted art in git. Key scripts are committed; reference traces are generated.
- Tests that need `../superkof-re` or `MONKEY.RSC` skip with a message without them.

## Facts established before this plan

Measured on 2026-12-13 with a throwaway version of Task 1:

- An instrumented copy compiles in 6 s and runs 3,000 updates in 8 s with `-set cycles=max -set core=dynamic`. Runs at default and maximum speed gave the same bytes.
- `Random(n)`: `seed = seed * 0x08088405 + 1` in 32 bits, then `(seed >> 16) % n`. 200 of 200 draws and the final seed match the original.
- `Round(SavedDy * 0.9)` equals rounding `SavedDy * 9 / 10` half away from zero for all 256 values. `Round((1 - 1/n) * scroll)` equals the same rounding of `scroll * (n - 1) / n` for `n = 2`, the only count in use (sprite 4), for scroll 0..400. It differs for some other `n` (6 and 10), which is one reason frame counts are pinned in Task 2.

## Decisions made here

1. **A silent playable build ends this stage** (Task 8). The spec lists the playable SDL host under stage 3. The shared wait routine is needed now anyway, so a silent `superkof` program costs one small file and lets the owner play the game before sound work starts. Sound effects, tunes and their durations stay in stage 3.
2. **Frame counts are fixed.** Door and death animations last as long as their frame count, so art with another count would change the game. Start-up refuses it, naming the sprite. This also settles the stage 1 review's warning about a missing tile number.
3. **Leaving the program** from inside any wait is `exit(0)`, with `host_shutdown` registered through `atexit`. The original's `Halt` works the same way, and standard C does it on every host.

## Review Focus

1. The window is closed during a pause, a picture, a door animation or name entry: the program ends at once and cleanly. Ctrl+Q works where the original takes it, in rooms only (Tasks 4, 8).
2. `score.dat` is missing, short, read-only or full of garbage: the game starts with empty or safely drawn scores and never crashes (Task 3).
3. The computer sleeps, or the program is stopped for a minute, then goes on: play continues at normal speed, without a burst of updates (Task 4).
4. More than 16 keys are pressed during a pause: the oldest are dropped, as in the original, and nothing overflows (Task 2).
5. Edited art has an added or removed frame: start-up stops with a message naming the sprite (Task 2).

Each line has a test in the task named.

## Files

| file | content |
|---|---|
| `tools/pascal_ref/KBD.PAS`, `TRACE.INC` | scripted keyboard unit and trace writer for the Pascal copy |
| `tools/pascal_trace` | builds the copy and runs a script; caches by content |
| `tools/trace_compare` | reports the first difference between two traces |
| `tools/trace_format.py` | field names and offsets of a trace record; decoding of pixel dumps |
| `tools/make_trace_script` | makes a random key script from a seed and a level |
| `game/game.[ch]` | `struct game`, start-up, the outer loop |
| `game/types.h` | kinds, items, slots, doors, sounds, small structs |
| `game/random.[ch]`, `game/keys.[ch]`, `game/wait.[ch]` | random numbers; key state and ring; the one wait routine |
| `game/collision.[ch]`, `game/object.[ch]` | blocks and touch tests; spawn, delete, move, probe |
| `game/hud.[ch]`, `game/text.[ch]`, `game/scores.[ch]` | panel; 16x16 text; score table, file and name entry |
| `game/screens.[ch]`, `game/title.[ch]` | pictures, help, victory, map trail; title loop |
| `game/setup.[ch]`, `game/level_data.[ch]` | level set-up; placements, warps and other tables |
| `game/room.[ch]` | one stay in a room |
| `game/player.[ch]`, `game/enemies.[ch]`, `game/bosses.[ch]`, `game/fixtures.[ch]` | behaviour per kind |
| `game/projectiles.[ch]`, `game/spawn.[ch]` | shots; random enemies |
| `game/sound.[ch]` | sound switch, queue and current tune; silent until stage 3 |
| `host/headless/host_headless.[ch]` | no window, simulated time, queued events |
| `tests/c/trace_main.c` | runs the C game from a script and writes a trace |
| `tests/traces/*.txt` | key scripts |
| `app/main.c` | the `superkof` program |
| `docs/DEVIATIONS.md` | deliberate differences |

## Trace format

**Script:** first line the random seed. Then one command a line, sorted by update: `UPDATE COMMAND A B C`.

| command | effect at the start of that update |
|---|---|
| `D k`, `U k` | key down, key up (scan code) |
| `W k` | adds a key to the queue that answers key waits; an empty queue answers Enter (28) |
| `G level x y` | leave the room and enter that level there; only used inside a room |
| `S 1 n`, `S 2 n` | lives (drawn), score |
| `S 3 i n` | object `i` gets `n` hit points |
| `S 4 item` | gives an item with `hud_AddItem`, at the column and row the game uses for it |
| `S 5 i n`, `S 6 n` | present flag `i`; spawn rate |
| `S 7 n`, `S 8 n` | invincibility timer; super-jump timer |
| `P` | dump the shown page |
| `E` | end |

An update begins at each place the original waits for the clock: the room loop and the title scenes. The record is written first, then the commands of that update take effect.

**State record:** 529 bytes, exactly as the Pascal's memory holds it.

| offset | content |
|---|---|
| 0 | place: 0 room, 1 title |
| 1 | `g_objects`, 16 x 19 bytes |
| 305 | `map_ParallaxLayers`, 5 x 7 |
| 340 | `obj_Projectiles`, 5 x 7 |
| 375 | `game_EntryX` (`d598`) up to, not including, `game_LastBiosTick` (`d62c`) |
| 523 | `RandSeed` |
| 527 | draw page, shown page |

The comparison ignores variables the C does not have: `tile_Blit*`, `Unused_*`, `game_UnusedFlag`, `tile_LastIndex`, `coll_BlockCount` and `game_LoopIndex`. Unused object slots **are** compared: the original reuses stale values (a random enemy inherits its slot's old `Aux`), so the C must keep them.

**Pixel dump:** Pascal writes four 8,000-byte planes, the C 64,000 colour numbers. `trace_format.py` converts both to the same form.

---

### Task 1: Reference traces from the Pascal

**Files:** Create `tools/pascal_ref/KBD.PAS`, `tools/pascal_ref/TRACE.INC`, `tools/pascal_trace`, `tools/trace_format.py`, `tools/trace_compare`, `tests/tools/test_traces.py`, `tests/traces/lobby.txt`. Modify `Makefile` (export `SUPERKOF_RE ?= ../superkof-re`), `README.md`.

**Interfaces:**
- Produces: `tools/pascal_trace SCRIPT --out DIR` writes `STATE.BIN`, `PIX.BIN` and, if the game wrote one, `SCORE.DAT`. Option `--score FILE` supplies a starting score file. Exit 0 done, 1 build or run failed, 2 usage, 3 reference tools missing.
- Produces: `trace_format.RECORD_SIZE = 529`, `fields() -> list[Field(name, offset, size, signed, compared)]`, `records(path)`, `pages(path, planar: bool) -> list[bytes]` (64,000 bytes each).
- Produces: `tools/trace_compare REF_DIR C_DIR` prints `same: N updates, M pages`, or the first differing update with each field's name and both values. Exit 0 same, 1 different, 2 usage.

- [ ] **Step 1: Write failing tests** in `tests/tools/test_traces.py`:
  - `test_compare_reports_first_difference`: two synthetic traces that differ in object 3's `x` at update 7: exit 1, output contains `update 7` and `objects[3].x`.
  - `test_compare_ignores_unused_fields` and `test_compare_notices_length` (one trace is shorter: exit 1).
  - `test_planar_pages_decode`: plane bits 1, 0, 1, 1 for a pixel give colour 13.
  - `test_reference_is_deterministic` (skips without the tools): `lobby.txt` run twice without the cache gives the same bytes, and the last record's level is 2.
- [ ] **Step 2: Run:** `uv run --with pytest pytest tests/tools/test_traces.py -q`. Expected: failures, no such tools.
- [ ] **Step 3: Implement the instrumented copy.** `pascal_trace` copies the sources to `build/pascal/src`, applies the edits below with an exact-match check on each (a source that changed stops with a message), and compiles with `../superkof-re/scripts/pasbuild --out build/pascal/out`:
  - `EMONKEY.PAS`: remove `Randomize`; zero the program's variables from `hs_File` to the end of `vid_PictureBuffer` before `Rsc.Open`.
  - `MONKEY.INC`: before `{$I M1.INC}`, include `TRACE.INC`, which holds empty `Delay` and `SpeakerSweep` procedures and `TraceStep(Place)`.
  - `M4.INC`: the two-line clock wait becomes `TraceStep(0)`, followed by the exit for `G` (`game_EntryFrame := 1; game_EntryMode := 2; Exit`). `M3.INC`: the same wait becomes `TraceStep(1)`.
  - `KBD.PAS` is replaced, keeping the original's `ScanToAscii` by copying it from the source at build time. `RandSeed` comes from the script.
- [ ] **Step 4: Implement the runner.** It uses `dosrun`'s process handling with `-set cycles=max -set core=dynamic` added, a private copy of `MONKEY.RSC`, and a time limit of 300 s. Results are cached in `build/traces/ref/<hash of script, sources and score file>`.
- [ ] **Step 5: Write `lobby.txt`:** seed 12345; Enter at the title, walk to the first door, press Down, play level 2 for 200 updates, `P` in each place, end.
- [ ] **Step 6: Verify:** the tests pass; `git -C ../superkof-re status --short` is unchanged.
- [ ] **Step 7: Commit:** `test: reference traces from the instrumented Pascal game`.

### Task 2: State, random numbers, keys, objects and collision

**Files:** Create `game/types.h`, `game/game.h`, `game/random.[ch]`, `game/keys.[ch]`, `game/object.[ch]`, `game/collision.[ch]`, `tests/c/test_game_core.c`. Modify `game/level_data.[ch]` (kind points, original frame counts), `CMakeLists.txt`.

**Interfaces:**
- Consumes: `struct assets`, `struct renderer`.
- Produces, in `types.h`: `enum object_kind` (`KIND_DOOR` 0 .. `KIND_BOUNCING_FLYER` 28, the names in `MONKEY.INC`), `enum item`, `enum item_slot`, `enum door`, `enum sound_effect`, `enum collision_class {CLASS_NONE, CLASS_SOLID = 1, CLASS_ENEMY = 2, CLASS_PLAYER = 3, CLASS_PLATFORM = 4, CLASS_DEADLY = 5, CLASS_DOOR = 6, CLASS_ITEM = 7}`, and:

```c
struct object {
    int16_t x, y;
    uint8_t aux, hp, ground_block, sprite, frame;
    int8_t saved_dx, saved_dy, dx, dy;
    int16_t base_y;
    int8_t kind;
    bool persistent;
    uint8_t coll_class, ground_class;
};
struct shot { int16_t x, y; uint8_t image; int8_t dy, dx; };
struct block { int16_t left, top, right, bottom; uint8_t class_; };
```

- Produces, in `game.h`: `struct game` with the Pascal's globals as members without their prefixes where that is clear (`objects[16]`, `object_count`, `shots[5]`, `shot_count`, `blocks[40]`, `block_count`, `scroll_x`, `frame_counter`, `level`, `entry_x`, ...), `const struct assets *assets`, `struct renderer renderer`, `struct level_map map` (a copy: the level 8 boss changes it), `struct keys keys`, `uint32_t random_seed`.
- Produces: `uint16_t random_below(uint32_t *seed, uint16_t limit)`; `void keys_press(struct keys *, uint8_t scan)`, `keys_release`, `bool keys_pending(const struct keys *)`, `void keys_flush(struct keys *)`, `uint8_t keys_take(struct keys *)`; `const struct sprite_frame *game_sprite_frame(const struct game *, int sprite, int frame)`, which returns an empty frame for frame 0 or past the last; `bool game_check_assets(const struct assets *, char *error, size_t error_size)`.
- Produces: `obj_spawn(g, x, y, frame, sprite, kind, hp)`, `obj_delete(g, index)`, `obj_move_x_collide(g, obj)`, `obj_move_y_collide`, `obj_probe_ground`, `obj_hit_and_score(g, index, damage)`; `coll_build_object_blocks(g)`, `coll_add_map_blocks_around(g, index)`, `int coll_find_touched_enemy_or_item(g)`, `int coll_find_door_at_player(g)`, `bool coll_player_touches_deadly(g)`.

- [ ] **Step 1: Write failing tests** in `test_game_core.c`, with small hand-made assets:
  - `test_random`: seed 12345; `random_below(n)` for n = 1..200 against values copied from the original (Task 1's tools print them), then the final seed. `random_below(1)` still advances the seed.
  - `test_key_ring`: 17 presses without reading leave the last 15 in order. Ctrl, the Shifts, Alt, Caps, Num and Scroll Lock set `down` but are not queued. Scan codes 0 and 84..255 change nothing.
  - `test_move_left_is_pushed_right`: an object at x = 6 moving -2 into a solid block whose right edge is 4 ends with `dx = 1`, `x = 7` (defect 7 is kept).
  - `test_move_y_uses_first_frame_height`: landing uses frame 1's rows, not the current frame's.
  - `test_ceiling_limit`: `dy = -9` at `y = -5` gives `y = -10`.
  - `test_kill_pays_one_hit_extra`: 2 damage to a kind worth 40 with 25 hp adds 80; 4 damage to it with 3 hp left adds 160 and leaves hp 0 (defect 12 is kept).
  - `test_delete_keeps_stale_slot`: after deleting object 2 of 4, slot 4 still holds its values.
  - `test_delete_never_removes_player`: with only the player left, `obj_delete` on an already deleted slot leaves `object_count` at 1.
  - `test_map_column_past_the_end_is_empty`: an object at the right edge of a 201-column map adds no block beyond it.
  - `test_check_assets`: the original counts pass; sprite 17 with one frame less gives an error containing `spr17` and the expected count; a lobby tile set with 84 tiles gives one naming it.
- [ ] **Step 2: Run the build.** Expected: link errors for the missing functions.
- [ ] **Step 3: Implement.** The original sprite frame counts are, in order: 6 13 8 8 2 1 3 8 4 4 6 1 8 4 8 6 11 4 5 4 1 2 5 4 7 1 9 7 4 11 5 8 4 8 4 6 1 7 8 4 4 13 8 8. Tile counts: 47 44 19 85 37 51.
- [ ] **Step 4: Verify:** `make test`, `make test-asan`, `make dos-check` pass.
- [ ] **Step 5: Commit:** `feat: game state, random numbers, keys, movement and collision`.

### Task 3: Panel, text and high scores

**Files:** Modify `game/hud.[ch]`. Create `game/text.[ch]`, `game/scores.[ch]`, `tests/c/test_hud.c`, `tests/c/test_scores.c`.

**Interfaces:**
- Produces: `hud_draw_score(g)`, `hud_refill_energy_bar(g)`, `hud_drain_energy_bar(g, amount)`, `hud_clear_item_box(g)`, `hud_add_item(g, item, col, row)`, `hud_erase_item_on_page(g, col, row, page)`, `hud_set_lives(g, lives)`, `hud_lose_life(g)`, `p1_drain_energy(g, amount)`.
- Produces: `text_draw(g, col, row, font_set, const char *text)`, with CP862 bytes as in the original.
- Produces: `struct score_entry { char name[7]; int32_t score; }`, `SCORE_ENTRIES = 8`, `bool scores_load(struct score_entry table[], const char *path)`, `bool scores_save(const struct score_entry table[], const char *path)`, `int scores_rank(const struct score_entry table[], int32_t score)` (1..8, or 9 for none), `char scores_latin_to_hebrew(char c)`.

- [ ] **Step 1: Write failing tests:**
  - `test_erase_leaves_draw_page`: after `hud_erase_item_on_page(g, 0, 1, 0)` the draw page is 0 and the slot flag is still set; with page 1 the flag clears (defect 1 is kept).
  - `test_energy_bar_is_staggered`: segment `i` is at y `118 + abs(page - i % 2)` on each page.
  - `test_score_digits`: 250 draws `00250`; 123456 draws its first five digits.
  - `test_text_glyphs`: byte `0x80` in font set 1 draws tile 30 of the lobby set; a space draws tile 0; a digit draws from the digit sheet.
  - `test_score_file_round_trip`: saving gives exactly 88 bytes, each entry being a length byte 6, six name bytes and a little-endian 32-bit score; loading gives the same table.
  - `test_score_file_damaged`: a missing file, 87 bytes, and 0 bytes each load as eight blank names with score 0. 88 bytes of `0xFF` load without overrun: a length byte over 6 counts as 6.
  - `test_score_file_unwritable`: saving to a missing folder returns false and changes nothing.
  - `test_rank`: an empty table and score 0 give 9; score 1 gives 1; equal scores rank below the earlier entry.
  - `test_hebrew_map`: `A` gives `0x99`, `,` gives `0x9A`, `/` gives `.`, `5` gives `5`.
- [ ] **Step 2: Run the build.** Expected: link errors.
- [ ] **Step 3: Implement.** HUD drawing that the original does with `PutPlanes` is opaque, with `PutPlanesMasked` masked. Rank scanning must not read entry 0.
- [ ] **Step 4: Verify** with the three make targets. **Step 5: Commit:** `feat: panel, Hebrew text and the score file`.

### Task 4: The wait routine, the headless host and the title

**Files:** Create `game/wait.[ch]`, `game/sound.[ch]`, `game/screens.[ch]`, `game/title.[ch]`, `game/game.c`, `host/headless/host_headless.[ch]`, `tests/c/trace_main.c`, `tests/c/test_wait.c`, `tests/traces/title.txt`. Modify `tests/tools/test_traces.py`, `CMakeLists.txt`.

**Interfaces:**
- Produces, in `wait.h`:

```c
enum game_place { PLACE_ROOM, PLACE_TITLE };

struct game_hooks { /* used by the trace runner; all NULL in the real game */
    void *context;
    bool (*before_update)(struct game *g, enum game_place place, void *context); /* true: leave the room */
    void (*before_key_wait)(struct game *g, void *context);
};

bool wait_update(struct game *g, enum game_place place); /* until 2 clock ticks have passed */
void wait_ms(struct game *g, unsigned ms);
uint8_t wait_key(struct game *g);
```

- Produces: `struct game_options { uint32_t seed; const char *score_path; bool key_repeat; struct game_hooks hooks; }`, `void game_run(const struct assets *, const struct game_options *)` (returns only through `exit`), `void game_quit(void)`.
- Produces: `headless_push_key(uint8_t scan, bool down)`, `headless_push_quit(void)`, and simulated time that advances only in `host_sleep_ms`.
- Produces: `scr_scroll_in(g)`, `scr_show_picture_wait_key(g, picture, show_trail)`, `scr_show_help`, `scr_show_victory`, `hs_show_table(g, highlight)`, `hs_enter_name(g, rank)`, `attract_run_title_loop(g)`.
- Produces: the program `trace_main SCRIPT ASSETS OUT_DIR [SCORE_FILE]`, writing the same files as `pascal_trace`.

- [ ] **Step 1: Write failing tests** in `test_wait.c` on the headless host:
  - `test_update_pace`: 91 updates take 10.0 s of simulated time, give or take 0.12 s.
  - `test_no_burst_after_a_long_stop`: after time jumps by 60 s, the next two updates are at least one tick apart.
  - `test_pace_wraps`: the comparison is on single bytes: last 255 and now 1 counts as passed.
  - `test_key_repeat`: a held key is pressed again after 500 ms and then every 91 ms; another key takes over; releasing it stops; with the option off there is none.
  - `test_wait_key_returns_queued_key_first`.
  - `test_quit_in_every_wait`: in a child process, a quit event during each of the three waits ends it with exit code 0 and `host_shutdown` called once.
- [ ] **Step 2: Add the trace test.** `test_trace_matches[script]` in `test_traces.py` runs every `tests/traces/*.txt` through `pascal_trace` and `trace_main` and compares. Write `title.txt`: no keys for 400 updates, which passes all eight scenes and starts again, with `P` every 20 updates. Expected: FAIL.
- [ ] **Step 3: Implement.** `wait_*` is the only code that reads the clock or takes events. Each wait presents the shown page when it starts and every 50 ms. Constants `SCROLL_IN_STEP_MS = 15` and `DOOR_STEP_MS = 200` sit together in `wait.h`; stage 3 tunes the first. `before_update` runs before events are taken. `game_run` follows `EMONKEY.PAS`; room play may return at once until Task 5.
- [ ] **Step 4: Verify:** `title.txt` matches in state and pixels. The three make targets pass.
- [ ] **Step 5: Commit:** `feat: wait routine, headless host and title scenes, matching the original`.

### Task 5: The player, rooms, doors and items

**Files:** Create `game/setup.[ch]`, `game/room.[ch]`, `game/player.[ch]`, `game/projectiles.[ch]`, `tests/traces/{items,doors,scores,help}.txt`. Modify `game/level_data.[ch]` (placements, warps, spawn rates, map trail).

**Interfaces:**
- Produces: `lvl_setup_level(g)`, `lvl_enter_door(g, index)`, `game_play_room(g)`, `bool player_update(g)` (true: the room ends), `p1_draw_companion(g)`, `p1_reset_follower_trail(g)`, `p1_update_follower(g)`, `obj_update_projectiles(g)`.
- Produces, in `level_data.h`: `struct placement { uint8_t level, flag; int16_t x, y; uint8_t frame, sprite, kind, hp, aux; int16_t base_y; }`, a table in the original's order (level 11 places its items before its octopus). `flag` 0 means always, otherwise a present flag: items use their own id, bosses 1..4.

- [ ] **Step 1: Write the scripts.** `lobby.txt` already exists. `items.txt` visits each item kind with `G` and takes it: the potion both at full energy with 5 lives and below full energy, and both timed items until they run out. `doors.txt` uses doors 1 and 5 to 19, and doors 16 and 18 also while still locked. `scores.txt` reaches the board through door 3, then dies with a score of 4,321 and enters a name with letters, the arrow keys, an unusable key and Enter, starting from a supplied score file. `help.txt` uses F1, Ctrl+P, Ctrl+S and Ctrl+Q in a level. Each dumps pages in every distinct picture or panel state. Expected: FAIL.
- [ ] **Step 2: Implement** `game_play_room` as the sequence in `PROGRAM.md` section 4, each step a `static` function. Keep: the object loop runs from the count at its start down to 1; the pointer stays on the slot after a deletion (defect 4); keys are polled once per object (defect 10); the trail slot is chosen once, before it moves on. Kinds not yet written stop with an assertion naming the kind.
- [ ] **Step 3: Verify:** the five scripts match in state and pixels, and `SCORE.DAT` is byte-identical after `scores.txt`. The three make targets pass.
- [ ] **Step 4: Commit:** `feat: player, rooms, doors, items and follower, matching the original`.

### Task 6: Enemies and fixtures

**Files:** Create `game/enemies.[ch]`, `game/fixtures.[ch]`, `game/spawn.[ch]`, `tools/make_trace_script`, `tests/traces/level02.txt` to `level19.txt` (not 8, 12 or 16).

**Interfaces:**
- Produces: `enemy_update(g, index)` for kinds 4, 8, 9, 12 to 16, 18, 19 and 28; `fixture_update(g, index)` for kinds 6, 10, 11, 17 and 20; `obj_try_spawn_random_enemy(g)`.
- Produces: `tools/make_trace_script --seed N --level L --updates N [--x X --y Y]` prints a script. It warps to the level, gives the fireball, moves mostly right with random turns, jumps and shots, restores energy and lives every 50 updates, and dumps a page every 100. The same arguments always give the same script.

- [ ] **Step 1: Generate one script of 2,000 updates per level**, with the level number as the seed, and commit them. Expected: the trace tests FAIL on the first unwritten kind.
- [ ] **Step 2: Implement** each kind as its own `static` function. Keep the order of random draws, and defect 5 (the bomber writes `dy` into the last object even when no bomb was placed). The ball's bounce uses the integer rounding given above.
- [ ] **Step 3: Verify:** all scripts match in state and pixels; the three make targets pass.
- [ ] **Step 4: Commit:** `feat: enemies, fixtures and random spawning, matching the original`.

### Task 7: Bosses, the ending and coverage

**Files:** Create `game/bosses.[ch]`, `tests/traces/{boss08,boss12,boss16,boss20,gameover}.txt`, `tests/tools/test_trace_coverage.py`, `docs/DEVIATIONS.md`.

**Interfaces:** Produces `boss_update(g, index)` for kinds 7 and 21 to 27.

- [ ] **Step 1: Write the scripts.** Each boss script fights for 500 updates, lowers the boss's hit points with `S 3`, kills it with shots, and leaves and re-enters the level to show it stays dead. `boss20.txt` goes on to the victory picture and back to the lobby. `gameover.txt` loses all six lives, both by falling and by energy.
- [ ] **Step 2: Write `test_trace_coverage.py`** over the reference traces of all scripts together. Required: all 20 levels; every object kind except 3 (never used); every kind that can die seen dying; all 11 items taken; both places; all five shot slots in use at once; 15 objects at once; all four boss flags cleared. The failure message lists what is missing.
- [ ] **Step 3: Run.** Expected: the boss traces FAIL; coverage names its gaps. Add scripts until coverage passes.
- [ ] **Step 4: Implement** the bosses, including the map patch on level 8.
- [ ] **Step 5: Write `docs/DEVIATIONS.md`** from spec section 7.2, one row each with the C function that holds it, plus two from this plan: a score file of the wrong size counts as none, and frame counts are fixed.
- [ ] **Step 6: Soak test.** Run 20 more generated scripts of 3,000 updates with other seeds, one per level, without committing them. All must match. A script that triggers a listed deviation is noted and replaced.
- [ ] **Step 7: Verify and commit:** `feat: bosses and the ending; every level and object kind matches the original`.

### Task 8: A silent playable build

**Files:** Create `app/main.c`, `app/find_assets.[ch]` (moved out of `viewer/main.c`, used by both), `tests/tools/test_app.py`. Modify `viewer/main.c`, `CMakeLists.txt`, `README.md`.

**Interfaces:** Produces the program `superkof [--assets DIR]`.

- [ ] **Step 1: Write failing tests** in `test_app.py`, with the dummy video driver:
  - Without assets: exit 1, and the message says where it looked.
  - With an assets folder in which sprite 17 lost a frame: exit 1, message names `spr17`.
  - With good assets: still running after 3 s.
  - An unknown option: exit 2 with the usage line.
- [ ] **Step 2: Implement.** Load and check the assets, register `host_shutdown` with `atexit`, open the window, and call `game_run` with a seed from the clock, `score.dat` in the current folder and key repeat on.
- [ ] **Step 3: Update the README:** how to play, the key table from `PROGRAM.md` section 5, where `score.dat` goes, that there is no sound yet, and how to run the trace tests.
- [ ] **Step 4: Verify** with the three make targets. **Step 5: Commit:** `feat: silent playable game`.
- [ ] **Step 6: Owner check.** In WSL and on Windows: play from the title to level 3; hold Space to keep firing; type a name; press Ctrl+P and wait; close the window from a picture, a pause and the title; judge the speed of play and of the scroll-in.
