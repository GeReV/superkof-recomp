# Quick Response Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** With smooth motion on, the player starts to move on the first picture after a key is pressed, and the rules of the game stay the same.

**Architecture:** Today a room slides from the update before to the current one, so what is seen is up to 0.11 s old. Instead, the wait for the next update works that update out ahead of time on a copy of the game, with the keys as they are now, and slides from the current picture towards its result. When a key changes, it does so again and slides on from wherever things are on the screen. The real update then comes at its usual time and gives what was shown.

**Tech Stack:** C99, the headless host, the existing trace tools.

**Spec:** `docs/superpowers/specs/2026-12-12-superkof-c-port-design.md`, section 6, which Task 2 updates. Builds on `docs/superpowers/plans/2026-12-13-smooth-motion.md`, on the same branch, after the fixes from that plan's review.

## Global Constraints

- The rules still run about 9 times a second. State traces are the same with smooth motion on and off.
- Looking ahead never changes the running game and has no effect outside its copy: no waiting, no events taken, no file, no sound, no exit.
- Only the playfield shows what is ahead. The panel changes when the real update comes.
- With smooth motion off, nothing here runs.
- `game -> render -> host/host.h`; no host `#ifdef`s in `game/` or `render/`; `wcc386 -za99`; integers only.
- `../superkof-re` is read-only. Stage files by name.

## Facts established before this plan

- One update takes about 0.05 ms, drawing included (2,012 updates of `level10` in 0.10 s). `struct game` is 206 KB, of which 192 KB are pages.
- Everything an update can do to the outside goes through `game/wait.c`, `game_quit`, `scores_save` and `game/sound.c`. Scores are only saved after a key wait.
- From a key press to the first moved pixel takes up to 110 ms for the next update, plus about 14 ms of slide. The whole step is seen after up to 220 ms.

## Decisions made here

1. **The copy is the whole `struct game`**, made with one assignment into a static variable, with `ahead` set to true. No part of the game's code needs a second version.
2. **Anything that would wait or leave ends the look-ahead** by `longjmp` back to where it began: `wait_*`, `game_quit`. The result is then "nothing to show", and the current picture stays until the real update. This covers doors, the score board, pause and Ctrl+Q.
3. **It stops after drawing.** Only the first part of the update runs ahead: up to the recorded scene, without score, help, victory or new enemies.
4. **No look-ahead** when the room would end (edge, death) or when the update would change the draw page in the middle (the scroll). The current picture stays.
5. **A slide starts from what is on the screen,** not from the last update. It normally ends with the next update. If a key changes late, it still takes at least `MIN_SLIDE_MS` = 40, running on past the update, whose own slide then starts from wherever things are. So a late key press never makes anything jump.
6. **What snaps** is decided by the true move from the current update to the next one, with the rules and the 24-pixel limit of the smooth motion plan. A sprite that lags behind does not snap.
7. **Short taps count.** Today, as in the original, a key pressed and released between two updates is never seen by the rules. Looking ahead would make that visible: a jump that starts and is taken back. So with smooth motion on, such a key is released for the rules only after the next update has seen it. This changes what the rules are given, not the rules. Two boss scripts did this by accident; those taps were removed, and the scripts played again in the original.
8. **The frame rate is about pictures only.** It changes how often smooth motion draws, not how often the rules run. Without `--fps` it is 60 on every display (the owner's choice, for now); so far it was the display's own rate. Classic motion has nothing to show in between and ignores it.
9. **30 must look and feel good,** not merely work: the owner may settle on it. Every picture then has to stay up equally long, and to be drawn as late as possible before it is shown, so that it has the newest keys.

## Review Focus

1. Looking ahead at a door, the way out, the score board, F1, Ctrl+P, Ctrl+Q, Ctrl+S, or the last life: nothing may happen before the real update (Task 1).
2. A key is pressed and released several times within one update: motion stays smooth and ends where the rules put the player (Task 2).
3. Walking into a wall or standing on an edge: the player must not tremble between two predictions (Task 2).
4. Leaving a room, entering one, help and pause: no slide from the old picture (Task 2).
5. A frame rate the display or computer cannot reach: the game keeps its speed (Task 4).
6. F9 is pressed in the middle of a slide, in either direction: no streak and no stale key (Tasks 2, 3).

## Files

| file | change |
|---|---|
| `game/ahead.[ch]` | new: the copy, and the way back out of it |
| `game/room.[ch]` | the update split into its drawing part and the rest |
| `game/game.[ch]`, `wait.c`, `doors.c`, `sound.c`, `scores.[ch]` callers | nothing leaves a copy |
| `render/scene.[ch]` | slides from frozen positions |
| `game/keys.[ch]` | short taps |
| `app/main.c`, `host/` | `--fps` |
| `tests/c/test_ahead.c`, `test_scene.c`, `test_wait.c`, `trace_main.c` | tests |

---

### Task 1: Look ahead

**Files:** Create `game/ahead.h`, `game/ahead.c`, `tests/c/test_ahead.c`. Modify `game/room.[ch]`, `game/game.[ch]`, `game/wait.c`, `game/doors.c`, `game/sound.c`, `game/screens.c`, `tests/c/trace_main.c`, `CMakeLists.txt`.

**Interfaces:**
- Produces: `const struct scene *ahead_scene(const struct game *g)`: the scene the next update will draw if no key changes, or NULL. It stays valid until the next call.
- Produces: `bool ahead` in `struct game`; `void ahead_leave(struct game *g)`, which does not return when `g->ahead` is set and does nothing otherwise; `void game_quit(struct game *g)`.
- Produces: `bool game_draw_update(struct game *g)` in `game/room.h`, the part of `play_update` after the wait, up to and including the finished scene. True: the room ends. `play_update` calls it too.
- Produces: `const struct scene *scene_last(const struct scene_recorder *s)`, NULL when there is none.

- [ ] **Step 1: Write the failing tests.**
  - `test_ahead.c`, in a fake level with the player on solid ground: with Right held, the scene has the player 8 px further right. With nothing held, at the same place. `*g` is byte for byte the same before and after.
  - The same file, for each of: Down at a door, Down at the way out, Down at the score board, F1, Ctrl+P, Ctrl+Q, the last life lost, walking over the edge. The call returns; host time, the number of pictures and of events taken are unchanged; no score file appears; the program still runs.
  - `trace_main --smooth`: after each room update's commands it keeps the composed end of `ahead_scene`. At the next update its playfield must equal the shown page, unless the script changed the game (`G`, `S`) in between. A difference, or a look-ahead in fewer than 90 of 100 room updates of a script with more than 200 of them, is exit code 5.
- [ ] **Step 2: Run** `make test`. Expected: the new tests fail.
- [ ] **Step 3: Implement.** Each `wait_*` and `game_quit` starts with `ahead_leave(g)`; so do `sound_play_queued`, `sound_play_tune` and `sound_stop_tune`, but by returning at once when `ahead` is set, since the update goes on after them. `scores_save` is called only when `ahead` is not set.
- [ ] **Step 4: Check that the test can fail:** look ahead with Right always released. `level02` must stop with exit code 5. Restore.
- [ ] **Step 5: Verify** with `make test`, `make test-asan`, `make dos-check`. **Step 6: Commit:** `feat: the next update can be worked out ahead`.

### Task 2: Slide towards what comes next

**Files:** Modify `render/scene.[ch]`, `game/wait.c`, `game/game.h`, `tests/c/test_scene.c`, `tests/c/test_wait.c`, `README.md`, `docs/DEVIATIONS.md`, the design (section 6).

**Interfaces:**
- Consumes: Task 1.
- Produces: `struct slide { struct scene from, to; uint32_t start_ms, end_ms; bool active; }` in `struct game`; `void scene_freeze(struct scene *result, const struct slide *slide, int progress)`, the sprites of `to` where they are at that progress; `scene_compose` takes a `struct slide` instead of the recorder.

- [ ] **Step 1: Write the failing tests.**
  - `test_scene.c`: freeze at half of a move from 40 to 48, then slide to 40: 44 at progress 0, 40 at the end. A sprite that is 30 px behind on the screen but moves 8 px between the two updates still slides. The camera and a sprite that moves with it stay together through a freeze.
  - `test_wait.c`, in a fake room, key pressed at each of 0, 10, 20 … 100 ms into the wait: the player's picture moves within 20 ms. This is the point of the plan; note the same measure for the old slide in the ledger.
  - The same, following every picture from the press to 300 ms later: no step between two pictures is larger than 3 px, the player never moves away from the key's direction, and at the end stands where the rules have put them.
  - Right pressed and released three times in 60 ms: no step over 3 px.
  - Right held against a wall: the player's picture does not move at all.
  - First update of a room, after help, after Ctrl+P: the first picture equals the shown page.
  - F9 off in the middle of a slide: the next picture is the shown page. F9 on: the slide starts from the shown page.
  - The pace tests of `test_wait.c` still pass.
- [ ] **Step 2: Run** `make test`. Expected: these fail.
- [ ] **Step 3: Implement** in `wait_update`: look ahead when the wait begins and whenever `take_events` handled a key or a key repeat. Without a scene ahead, the slide that is running finishes and the picture stays.
- [ ] **Step 4: Verify** with the three make targets; compare CPU use in a room with the branch before. Expected: less than 10% more.
- [ ] **Step 5: Documents.** Design section 6: sliding towards the next update, and why. README: drop "about a tenth of a second late". DEVIATIONS: adjust the row on smooth motion.
- [ ] **Step 6: Commit:** `feat: smooth motion no longer lags behind the keys`.

### Task 3: Short taps count

**Files:** Modify `game/keys.[ch]`, `game/wait.c`, `game/game.h`, `tests/c/test_game_core.c`, `tests/c/test_wait.c`, `docs/DEVIATIONS.md`.

**Interfaces:**
- Produces: in `struct keys`, `bool unseen[...]` (pressed since the last update) and `bool release_later[...]`; `keys_release_after_update(struct keys *keys, uint8_t scan_code)`; `keys_update_done(struct keys *keys)`.

- [ ] **Step 1: Write the failing tests.** Up pressed 30 ms into a wait and released at 50 ms: `down[SCAN_UP]` is true when that wait ends and false when the next one ends. Pressed before the update and released after it: released at once. Space tapped, and cleared by the game after the shot: stays cleared. Released and pressed again before the update: stays down. Smooth motion off, or F9 switching it off in between: released at once, nothing stays down.
- [ ] **Step 2: Run,** see them fail, **Step 3: implement,** **Step 4: verify** with the three make targets. All traces are unchanged.
- [ ] **Step 5:** DEVIATIONS row. **Commit:** `feat: a short tap counts at the next update`.

### Task 4: Choose the frame rate

**Files:** Modify `host/host.h`, `host/sdl/host_sdl.c`, `host/headless/host_headless.[ch]`, `game/game.[ch]`, `game/wait.c`, `app/main.c`, `tests/c/test_wait.c`, `tests/tools/test_app.py`, `README.md`.

**Interfaces:**
- Produces: `superkof [--classic] [--fps N] [--assets DIR]`, N from 10 to 500; `enum { DEFAULT_FPS = 60 }` in `game/game.h`, the only place that names the default; `unsigned fps` in `struct game_options` and `struct game`, where 0 in the options means `DEFAULT_FPS`; `void host_set_frame_rate(unsigned fps)`.

- [ ] **Step 1: Write the failing tests.**
  - `test_wait.c`: 10 simulated seconds of room updates give 30, 60, 75, 144 and 240 pictures a second, within 2%, for those values of `fps`. With 0 in the options it is 60.
  - The game's pace is the same for all of them, also when each picture takes 17 ms and 240 are asked for.
  - The quick response test passes at 60 and 144. At 30 the player's picture moves within 34 ms.
  - 30 on a 60 Hz display: the headless host gets a display mode in which a picture appears at the next multiple of 1000/60 ms. Over 10 s every picture stays up for exactly two refreshes, none for one or three. The same for 60 on 120 Hz and 48 on 144 Hz.
  - 30 on that display, following the player through a walk of 10 updates: steps between pictures are 2 or 3 px, never 0 and never more.
  - `test_app.py`: `--fps 30` runs; `--fps`, `--fps 0`, `--fps 9`, `--fps 501`, `--fps fast` and `--fps 60x` give exit code 2 and the usage line.
- [ ] **Step 2: Run,** see them fail. **Step 3: Implement.** Picture k is due at `start + k * 1000 / fps` ms, so rates that do not divide 1000 come out right on average. After a late picture the count starts anew, without a burst. (Changed while building: the display itself is the clock where it can be. A picture is presented at every refresh, and only every second one is new at 30 on 60 Hz. See `game/pacer.h`.) Where the display sets the pace, the next picture is counted from when the last one appeared, and drawn half a refresh before it is due: a timer of its own would drift against the display and show some pictures too long. Between pictures the wait keeps taking keys every few milliseconds. A key still changes the slide's course at once; it is shown with the next picture. The SDL host turns vertical sync off only when `fps` is above the display's refresh rate or that rate is unknown.
- [ ] **Step 4: Verify** with the three make targets. **Step 5:** README: the option, that 60 is the default, and that a rate it cannot divide evenly looks uneven.
- [ ] **Step 6: Commit:** `feat: choose the frame rate with --fps`.
- [ ] **Step 7: Owner check,** in WSL and on Windows: walk, turn round quickly, tap Up, jump along platforms, fight a boss. Is the delay gone? Does anything tremble or jump? Compare `--fps 30`, the default and your display's highest rate. The default stays 60 unless the owner says otherwise.

## Known limits

- A jump begins one update after the update that sees the key: 64 ms on average, up to about 120 ms at 60.
- Hits, shots and enemies still happen on the beat of the original, 9 times a second. A shot appears with the next update, not with the key.
- A key pressed just before an update makes the player catch up over the next 40 to 150 ms.
- If this still feels slow, the beat itself is the cause. A separate mode with faster rules would then be the next thing to design.
