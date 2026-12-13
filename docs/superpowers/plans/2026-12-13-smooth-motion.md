# Smooth Motion Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** In rooms, the camera and all sprites slide between the game's updates, at the display's rate, without changing the game.

**Architecture:** While an update draws its classic page, the renderer also records a *scene*: the camera position and an ordered list of sprite draws, each with an identity. During the wait for the next update, the playfield is redrawn from the last two scenes with every position part of the way between them, on a page of its own. The game never reads scenes.

**Tech Stack:** C99, SDL 3 (vertical sync), pytest, the existing trace tools.

**Spec:** `docs/superpowers/specs/2026-12-12-superkof-c-port-design.md`, section 6. This was stage 5 and is now done before sound and DOS, as the owner asked. Only the SDL host shows it for now; the shared code must still pass `make dos-check`.

## Global Constraints

- The rules still run about 9 times a second. State traces are the same with smooth motion on and off.
- It covers play in a room. Title scenes, door animation, scroll-in and full-screen pictures keep the original stepping.
- Only the playfield, 192x160 at 16,16, is recomposed. The panel and frame always come from the classic page.
- Motion shows up to one update (about 0.11 s) late. Animation frames change at the original rate.
- `game -> render -> host/host.h`; no host `#ifdef`s in `game/` or `render/`; `wcc386 -za99`; integers only, no floating point.
- `../superkof-re` is read-only. Stage files by name.

## Decisions made here

1. **On by default.** F9 switches it while playing, and `superkof --classic` starts with it off. The design had it off with a `-smooth` option; the owner wants it, and one key brings the original look back.
2. **How far along:** `(now - end of the last update's wait) * 256 / 110 ms`, at most 256. At 256 the composed picture must equal the classic page, pixel for pixel. That is the main test: anything drawn but not recorded shows up there.
3. **Snap, don't slide:** a sprite with identity 0, one whose identity was not in the previous scene, one that moved more than 24 pixels on either axis (shots move 16, the fastest falls about 20), and everything in the first scene after a reset.
4. **Scenes are reset** when a room starts and when help, pause or any other picture has been shown, since the shown page is then no longer the last scene.
5. **The level map is copied into the scene** (2,010 bytes): the level 8 boss changes the map after it has been drawn.
6. **Drawing offsets do not slide.** The player's shooting pose (2 columns left or 10 rows up) and the companion are recorded as the player's position plus an offset. Only the position slides.
7. **The growing fixture has identity 0.** Its top edge moves because it grows from the floor, not because it travels.
8. **Clouds need no special picture handling.** Measured: the cloud's second frame is the first moved 4 pixels left, so on level 3 it moves an even 4 pixels per camera column. Their position is recorded in pixels as `base_x * 8 + scroll_x * 8 * (frames - 1) / frames`.

## Review Focus

1. An object is deleted and the last one moves into its slot: neither sprite may streak across the screen (Task 2).
2. F9 is pressed at the title, in a picture that waits for any key, and during name entry: it must not count as a key there (Task 3).
3. The window is slow, hidden or dragged, or the computer sleeps: the game's speed does not change and nothing catches up in a burst (Task 3).
4. The player dies, leaves through an edge or a door, or is warped: the next room starts without a slide from the old one (Task 2).
5. A display faster than 60 Hz, or one without vertical sync: no busy loop, no slower game (Task 3).

## Files

| file | change |
|---|---|
| `render/scene.[ch]` | new: recording and composing |
| `render/render.[ch]` | a third page for the composed picture; pixel-positioned internals shared with `scene.c` |
| `game/types.h`, `object.c`, `spawn.c`, `projectiles.c`, `player.c` | identities for objects and shots |
| `game/room.c`, `player.c`, `projectiles.c`, `screens.c` | record what is drawn; reset |
| `game/wait.c`, `game/game.[ch]` | in-between pictures; F9 |
| `host/sdl/host_sdl.c`, `app/main.c` | vertical sync; `--classic` |
| `tests/c/test_scene.c`, `test_wait.c`, `trace_main.c`, `tests/tools/test_traces.py`, `test_app.py` | tests |

---

### Task 1: Scenes in the renderer

**Files:** Create `render/scene.h`, `render/scene.c`, `tests/c/test_scene.c`. Modify `render/render.[ch]`, `CMakeLists.txt`.

**Interfaces:**
- Produces, in `render/scene.h`:
  - `enum { SLIDE_END = 256, MAX_SLIDE_PIXELS = 24, MAX_SCENE_SPRITES = 48 }`
  - `struct scene_sprite { uint32_t id; const struct sprite_frame *frame; int32_t x, y; int16_t offset_x, offset_y; }`, all in level pixels
  - `struct scene { const struct tile_set *set; struct level_map map; unsigned frame_counter; int32_t scroll_x; struct scene_sprite sprites[MAX_SCENE_SPRITES]; int count; }`, `scroll_x` in pixels
  - `struct scene_recorder { struct scene scenes[2]; uint8_t current; uint8_t complete; }`, `complete` = how many finished scenes in a row, 0 to 2
  - `void scene_reset(struct scene_recorder *s)` forgets finished scenes; one being recorded goes on (Ctrl+P pauses in the middle of an update)
  - `void scene_begin(struct scene_recorder *s, const struct tile_set *set, const struct level_map *map, int scroll_col, unsigned frame_counter)`
  - `void scene_add(struct scene_recorder *s, const struct scene_sprite *sprite)`; a full scene ignores it
  - `void scene_end(struct scene_recorder *s)`. A scene begun but not ended is thrown away by the next `scene_begin`.
  - `const uint8_t *scene_compose(struct scene_recorder *s, struct renderer *r, int progress)`; the shown page when no scene is complete
- Produces, in `render/render.h`: `struct renderer.pages[PAGE_COUNT + 1]`, the last being `COMPOSED_PAGE`; `render_sprite_at(r, frame, screen_x, screen_y)` and `render_playfield_at(r, set, map, scroll_pixels, frame_counter)`, which the existing column functions now call.

- [ ] **Step 1: Write the failing tests** in `test_scene.c`, with a one-tile-set map and one 8x8 sprite:
  - `scroll_x` 16 then 24 px: at progress 0, 128, 256 the tiles are at camera 16, 20, 24.
  - A sprite with id 5 at x 40 then 48: drawn at level x 40, 44, 48. One moving left, 48 then 40: 48, 44, 40.
  - Camera and sprite both move 8 px: the sprite's screen position is the same at every progress from 0 to 256.
  - Id 0, an id missing from the previous scene, and a move of 25 px are drawn at the new place at progress 0. A move of 24 px slides.
  - `offset_x` -16 in the new scene only: drawn at the slid position minus 16 at once.
  - The list changes order between scenes (ids 5, 6 then 6, 5): each slides from its own place, and the new order decides which is on top.
  - After `scene_reset` and one scene: progress 0 equals progress 256. With no scene: the result is `render_shown_pixels(r)`.
  - `scene_begin`, `scene_add`, then `scene_begin` again without `scene_end`: the unfinished scene leaves no trace.
  - `scene_reset` between `scene_begin` and `scene_end`: that scene is kept and is the only one.
  - The 49th sprite is ignored. Pixels outside the playfield equal the shown page. `draw_page` and `shown_page` are unchanged.
- [ ] **Step 2: Run** `make build`. Expected: `render/scene.h` not found.
- [ ] **Step 3: Implement.** A slid value is `new + (old - new) * (256 - progress) / 256`, with C's rounding towards zero, the same for camera and sprites, so equal moves stay together.
- [ ] **Step 4: Run** `make test`, `make test-asan`, `make dos-check`. Expected: pass; all trace tests still match, which covers the changed `render_sprite` and `render_playfield`.
- [ ] **Step 5: Commit:** `feat: renderer records scenes and draws pictures between them`.

### Task 2: The game records its scenes

**Files:** Modify `game/types.h`, `game/game.h`, `game/object.c`, `game/spawn.c`, `game/projectiles.c`, `game/player.[ch]`, `game/room.c`, `game/screens.c`, `game/wait.c`, `tests/c/trace_main.c`, `tests/c/test_game_core.c`, `tests/tools/test_traces.py`.

**Interfaces:**
- Consumes: Task 1.
- Produces: `uint32_t id` in `struct object` and `struct shot`; `uint32_t next_id` and `struct scene_recorder scenes` in `struct game`; `enum scene_id { ID_NONE, ID_PLAYER, ID_COMPANION, ID_FOLLOWER, ID_PARALLAX /* to +4 */, ID_FIRST_FREE = 16 }`; `uint32_t game_new_id(struct game *g)`, which never returns an id below `ID_FIRST_FREE`, also after wrapping around.
- Produces: `trace_main --smooth SCRIPT ASSETS OUT`.

- [ ] **Step 1: Write the failing tests.**
  - `test_game_core.c`: two objects spawned in turn have different ids of at least 16. After `obj_delete` of the first of three, its slot holds the third's id. A new object in a used slot gets a new id. `game_new_id` from `UINT32_MAX` goes on at 16.
  - `trace_main --smooth`: before each room update it composes at 0, 85, 170 and 256. If 256 differs from the shown page it stops with exit code 5, naming the update and the first differing pixel. If nothing was ever composed from two scenes, it stops with code 5 too. It writes the same output files as without the option.
  - `test_traces.py`: `test_smooth_motion_changes_nothing`, for every script: exit 0, and `STATE.BIN`, `PIX.BIN` and `SCORE.DAT` equal those of a run without `--smooth`.
- [ ] **Step 2: Run** `make test`. Expected: the new tests fail, the old ones pass.
- [ ] **Step 3: Implement.** One helper, `game_draw_sprite(g, id, frame, x, y, offset_col, offset_y)`, draws the classic sprite and records it. Everything drawn between the playfield and the end of an update goes through it: doors, shots, clouds, objects, player, companion, follower. Clouds record their position in pixels instead (decision 8). `scene_end` comes right before the page is shown. `start_room` and every `wait_key` reset. Door animation and title scenes keep calling `render_sprite`.
- [ ] **Step 4: Check that the test can fail:** leave out the clouds' recording, then the follower's. `level03` and `extras` must each stop with exit code 5. Restore.
- [ ] **Step 5: Verify** with the three make targets. **Step 6: Commit:** `feat: rooms record scenes; identities for objects and shots`.

### Task 3: Show it

**Files:** Modify `game/wait.c`, `game/game.[ch]`, `game/types.h`, `host/sdl/host_sdl.c`, `host/headless/host_headless.[ch]`, `app/main.c`, `tests/c/test_wait.c`, `tests/tools/test_app.py`, `README.md`, `docs/DEVIATIONS.md`, the design (sections 6 and 9).

**Interfaces:**
- Produces: `bool smooth` in `struct game_options` and `struct game`; `SCAN_F9 = 67`; `superkof [--classic] [--assets DIR]`; `const uint8_t *headless_last_pixels(void)`.

- [ ] **Step 1: Write the failing tests.**
  - `test_wait.c`, with two recorded scenes 8 px apart and smooth on: during one `wait_update(g, PLACE_ROOM)` the host gets at least 8 pictures, their positions never go backwards, and the last one is within 1 px of the end.
  - Smooth off, or `PLACE_TITLE`: every picture equals the shown page.
  - 100 updates take the same simulated time with smooth on and off.
  - A host that takes 40 ms for each picture: 100 updates still take that time, give or take one update.
  - A 60 s gap in the middle: exactly one update follows at once, then normal pace.
  - F9 toggles `g->smooth` in `wait_update`, `wait_ms` and `wait_key`. It is not queued, `wait_key` goes on waiting, and key repeat ignores it.
  - `test_app.py`: `--classic` starts and keeps running; the usage line reads `usage: superkof [--classic] [--assets DIR]`.
- [ ] **Step 2: Run** `make test`. Expected: these fail.
- [ ] **Step 3: Implement.** In `wait_update` for a room with smooth on, each round composes, presents, sleeps 1 ms and takes events. The classic path keeps its 5 ms and 50 ms. The SDL host asks for vertical sync with `SDL_SetRenderVSync(renderer, 1)` and goes on without it if refused.
- [ ] **Step 4: Verify** with the three make targets, then run `superkof` for 10 s with the dummy driver and note its CPU use. Expected: well under one core.
- [ ] **Step 5: Documents.** README: F9 and `--classic`. DEVIATIONS: smooth motion, and that F9 is no longer a key to the game. Design: the default, the option's name and the new order of work.
- [ ] **Step 6: Commit:** `feat: smooth motion in rooms, switched with F9`.
- [ ] **Step 7: Owner check,** in WSL and on Windows. Walk, jump and shoot on level 3 (clouds) and level 19 (follower); watch a boss; go through a door; press F9 back and forth. Judge whether the delay is felt in the controls.

## Known limits

- The picture is still 320x200, so a walk moves 1 or 2 game pixels per displayed frame at 60 Hz. If that looks uneven, drawing the playfield at a higher resolution is a later step.
- If the delay bothers the owner, the next step is to let only the player's picture respond sooner.
