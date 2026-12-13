# Stage 3: Sound Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The SDL game plays the original's three tunes and seven effects, as its PC speaker did.

**Architecture:** The game turns a tune or an effect into a short list of tones, in units of the PC's timer chip, and hands the whole list to the host. The SDL host plays it with a small software PC speaker on SDL's audio thread. The headless host only reports the lists, so tests can check them. The DOS host of stage 4 will play the same lists from its timer interrupt.

**Tech Stack:** C99, SDL 3 audio streams, the headless host, the existing Pascal traces, pytest.

**Spec:** `docs/superpowers/specs/2026-12-12-superkof-c-port-design.md`, sections 4.3, 7 and 9. Task 5 updates it where Decisions 1 to 3 differ from it.

## Global Constraints

- In Original, state and picture traces stay identical to the Pascal's. `--smooth` and look-ahead change nothing.
- A copy of the game that looks ahead (`g->ahead`) never reaches the host.
- `game -> render -> host/host.h`; no platform headers or host `#ifdef`s in `game/` or `render/`; `wcc386 -za99 -wx -we`; integers only in shared code; lines up to 120.
- Without a sound device the game runs as before, silent.
- No game file, WAV or other extracted sound in git. Stage files by name. `../superkof-re` is read-only. Nothing is merged without the owner's word.
- Tests never play through real speakers: `SDL_AUDIO_DRIVER=dummy`.

> **Corrected after the review (2026-12-14):** rests are silent for their whole length. The chip has been reset and stays
> silent without a divisor; the original's recorded sound shows it. The paragraph on rests below and Decision 6 are wrong.
> The owner chose 35 clocks for the sweeps, and tunes without clicks in Improved only.

## What the original does

- **Tunes** (`SOUND.PAS`, tables in `MONKEY.INC`): notes of (ticks, divisor) at 18.2 Hz, played by the timer interrupt. All three are started with repeats 0, so they loop until stopped. They play on during pauses and waits.

| tune | notes | starts |
|---|---|---|
| title | 53 | entering level 1; after the high-score board; Ctrl+S on in level 1 |
| high scores | 55 | the board's door; entering a name |
| victory | 62 | the victory screen |

- `lvl_SetupLevel` stops the tune. While a tune plays, effects are dropped, so the lobby has none.
- **A rest is only one tick long.** The interrupt handler closes the gate on the rest's first tick and opens it again on every later one. A rest of 3 ticks is therefore 1 tick of silence and 2 ticks of the note before it.
- **Effects** are played after each update, up to four in a row, and the game stands still meanwhile:

| effect | sweep (first, last, step) | divisors written |
|---|---|---|
| shot | 3000, 1000, -2 | 1001 |
| landing | 10000, 9000, -1 | 1001 |
| hit | 9000, 13000, 4 | 1001 |
| stomp | 9000, 13000, 2 | 2001 |
| dying | 10, 10000, 100 | 100 |
| locked | 1000, 2000, 20 | 51 |
| extra life | divisors 4000, 3000, 2000 for 100 ms each | 3 |

- **A sweep lasts as long as the PC needs for its loop.** Measured 2026-12-13 with the Pascal code in DOSBox-X, 1001 steps:

| DOSBox-X cycles | roughly | 1001 steps | one step, in timer clocks |
|---|---|---|---|
| 240 | PC XT | 100 ms | 119 |
| 750 | 6 MHz AT | 29 ms | 35 |
| 1510 | 8 MHz 286 | 16 ms | 19 |
| 3000 (its default) | 12 MHz 286 | 8 ms | 10 |
| 6075 | 386 | 5 ms | 6 |
| 12019 | 486 | 3 ms | 4 |

- The chip takes a new divisor only at the end of a half wave. A half wave of divisor 10000 is 4 ms, so a fast sweep is a thump of a few uneven waves, not a glide. The software speaker has to do the same, or the effects sound wrong.

## Decisions

1. **The host gets whole lists, not single tones.** The spec had "tone on/off", with the tune's clock in the game's waits. Sweeps change the divisor every few microseconds, and a wait that is held up by the display would make the tune uneven. The game still knows whether a tune plays, which is all its rules ask.
2. **One constant sets the speed of every sweep:** `SWEEP_STEP_CLOCKS`, the PC's speed in effect. It starts at 10, DOSBox-X's default, as the spec says. The owner chooses by listening to WAV files made at each speed in the table (Task 2), at any time; it is a change of one number.
3. **Original stands still while an effect plays; Improved does not.** In Original only the extra-life jingle (300 ms) is long enough to notice at most speeds. In Improved it would freeze a moving player.
4. **In Improved, an effect starts when it happens.** With fast movement the player lands and stomps between updates, and the sound does not wait for the next one. A shot's sound comes with the update that fires it.
5. **In Improved, a new effect cuts off the one before,** except that the extra-life jingle plays to its end and effects during it are dropped. In the original nothing could happen during it.
6. **Rests keep the original's defect** (one tick of silence) in both modes: it is how the tunes were heard.
7. **The wave is a plain square wave,** averaged over each sample so that it does not whistle, at about an eighth of full volume. No volume key: the system has one, and Ctrl+S turns the sound off as in the original. As there, the choice is not saved.

## Review Focus

1. No sound device, or one that goes away while playing: the game starts, goes on and ends normally, silent (Task 3).
2. Leaving a level, dying, Ctrl+S, Ctrl+Q or closing the window in the middle of a tune or effect: no tone hangs on, and no tune sounds in a level (Tasks 3 and 4).
3. Smooth motion looks ahead many times an update: each effect and tune is heard once (Task 4).
4. F9 while an effect plays, or while Original stands still for the jingle: no second start, no stuck key, no leap (Task 4).
5. Four effects in one update, or a landing at every update: no growing delay between what is seen and heard (Task 4).

## Files

| file | change |
|---|---|
| `host/host.h` | `struct host_tone`, `host_play_sound`, `host_stop_sound` |
| `host/speaker.[ch]` | new: the PC speaker in software; no SDL in it |
| `host/sdl/sound_sdl.[ch]`, `host/sdl/host_sdl.c` | new: the audio stream; closing it at shutdown |
| `host/headless/host_headless.[ch]` | reports what is played |
| `game/tunes.[ch]` | new: the notes, and tunes and effects as lists of tones |
| `game/sound.[ch]`, `game/game.h`, `game/wait.c` | when to play |
| `tests/c/sound_tool.c` | new: writes WAV files |
| `tests/c/test_speaker.c`, `test_tunes.c`, `test_sound.c`, `tests/tools/test_sound.py` | new tests |
| `tools/pascal_trace`, `tools/pascal_ref/TRACE.INC`, `tools/trace_format.py`, `tests/c/trace_main.c` | the tune in the traces |
| `README.md`, `docs/DEVIATIONS.md`, the spec | documents |

### Task 1: The speaker in software

**Files:** Create `host/speaker.h`, `host/speaker.c`, `tests/c/test_speaker.c`. Modify `host/host.h`, `CMakeLists.txt`.

**Interfaces:**
- Produces, in `host/host.h`:

```c
/* Sound is measured in clocks of the PC's timer chip. A tick of the 18.2 Hz clock has 65536. */
enum { HOST_SOUND_CLOCKS = 1193182 /* a second */, HOST_MAX_TONES = 192 };

/* A square wave of HOST_SOUND_CLOCKS / divisor Hz; divisor 0 is silence. A sweep adds "step" to the divisor
 * "steps" - 1 times, and each divisor lasts step_clocks. A plain tone has 1 step. */
struct host_tone {
    uint16_t divisor;
    int16_t step;
    uint16_t steps;
    uint32_t step_clocks;
};
```

- Produces, in `host/speaker.h`: `struct speaker` (zeroed: silent), `void speaker_play(struct speaker *s, const struct host_tone *tones, int count, bool repeat)` (copies the tones and starts at once), `void speaker_stop(struct speaker *s)`, `void speaker_render(struct speaker *s, int16_t *samples, int count, unsigned rate)`, and `SPEAKER_VOLUME` 4000.

Rules: every tone starts a new wave with its high half. Like the chip, a wave takes the divisor of the moment at the start of each half; the high half has `(divisor + 1) / 2` clocks, the low one `divisor / 2`. A sample is the wave's average over the sample's time, from `-SPEAKER_VOLUME` to `SPEAKER_VOLUME`; silence is 0. Count time in units of 1/(rate x clock), so that 64-bit integers are exact and nothing drifts.

- [ ] **Step 1: Write the failing tests** in `tests/c/test_speaker.c`, all at 48000 Hz. Add `host/speaker.c` to the test in CMake.
  - `test_pitch`: divisor 2712 for 1193182 clocks gives 440 rising edges, plus or minus 1, in 48000 samples; sample 48001 and later are 0.
  - `test_silence`: divisor 0 gives only 0; so do a zeroed speaker and one after `speaker_stop`.
  - `test_length`: two tones of 65536 clocks, divisors 2000 and 0, then 4000: the silence begins at sample 2636 and ends at 5272, each plus or minus 1.
  - `test_sweep_waits_for_the_half_wave`: `{9000, 4, 1001, 10}` is high for 181 samples (4500 clocks), then low until sample 398 (the divisor at clock 4500 is 10800), then high until it ends at sample 402, each plus or minus 1.
  - `test_chunks`: rendering 5000 samples at once, and in pieces of 1, 7 and 512, gives the same samples.
  - `test_repeat`: a list of 2 tones of 65536 clocks, repeated: samples of the second round start the same way as the first, and after 100 rounds the round still begins within 1 sample of its exact place.
  - `test_tiny_divisors`: `{10, 100, 100, 10}` renders without a division by zero, and every sample stays within the volume.
- [ ] **Step 2: Run** `command make build && build/test_speaker`. Expected: FAIL (`speaker_render` is a stub that writes zeros).
- [ ] **Step 3: Implement** `host/speaker.c`.
- [ ] **Step 4: Run** `build/test_speaker`. Expected: exit 0. Then `build/asan/test_speaker` after `cmake --build build/asan`. Expected: exit 0.
- [ ] **Step 5: Commit** "feat: a PC speaker in software".

### Task 2: Tunes and effects as tones, and WAV files to listen to

**Files:** Create `game/tunes.h`, `game/tunes.c`, `tests/c/test_tunes.c`, `tests/c/sound_tool.c`, `tests/tools/test_sound.py`. Modify `CMakeLists.txt`.

**Interfaces:**
- Consumes: `struct host_tone`, `struct speaker`.
- Produces, in `game/tunes.h`: `enum tune` (moved from `sound.h`, plus `TUNE_COUNT`); `struct tune_note { uint8_t ticks; uint16_t divisor; }`; `int tune_note_count(enum tune tune)`; `const struct tune_note *tune_notes(enum tune tune)`; `int tune_tones(enum tune tune, struct host_tone tones[HOST_MAX_TONES])`; `int effect_tones(enum sound_effect effect, unsigned step_clocks, struct host_tone tones[EFFECT_MAX_TONES])` with `EFFECT_MAX_TONES` 3; `uint32_t tones_length_ms(const struct host_tone *tones, int count)`, rounded up; `SWEEP_STEP_CLOCKS` 10. `tune_tones` and `effect_tones` return the number of tones.
- Produces: `sound_tool WAVES_DIR [STEP_CLOCKS]` writes `title.wav`, `scores.wav`, `victory.wav` (one round each) and one file per effect, 16-bit mono 48000 Hz; `sound_tool --notes` prints `tune index ticks divisor` per line.

- [ ] **Step 1: Write the failing tests.**
  - `tests/c/test_tunes.c`: the counts are 53, 55 and 62; a title note of 3 ticks becomes `{2838, 0, 1, 196608}`; the title's 27th note (a rest of 3 ticks after divisor 3789) becomes `{0, 0, 1, 65536}` and `{3789, 0, 1, 131072}`; the title ends with 1 tick of silence and 2 of 4253. The seven effects have the first divisor, step and number of steps of the table above; the jingle is 3 tones of 119318 clocks. `tones_length_ms` of the jingle is 300 or 301, of a landing at 10 clocks 9.
  - `tests/tools/test_sound.py::test_tunes_match_the_pascal`: reads the three `snd_Tune...` tables from `$SUPERKOF_RE/src/MONKEY.INC` and compares them with `sound_tool --notes`. Skips without that folder.
  - `test_sound.py::test_waves`: each file opens with Python's `wave`, has the expected parameters, is not silent, and `title.wav` lasts as many ticks as its notes, within 1 ms.
- [ ] **Step 2: Run** `command make build && build/test_tunes`. Expected: FAIL.
- [ ] **Step 3: Implement.** Type the notes as in the Pascal. Rests are turned into two tones in `tune_tones`, with a comment that names `snd_Int1CHandler, EMONKEY 1797:0000`.
- [ ] **Step 4: Run** `build/test_tunes` and `uv run --with pytest pytest tests/tools/test_sound.py -q -p no:cacheprovider`. Expected: both pass, none skipped here.
- [ ] **Step 5: Make the owner's samples** in the scratch folder, never in the project: the effects at 119, 35, 19, 10 and 4 clocks, one file per speed with all seven effects half a second apart, and the three tunes. Send them to the owner with the table of speeds. Go on without waiting for the answer.
- [ ] **Step 6: Commit** "feat: the tunes and effects as tones". Check that no WAV is staged.

### Task 3: The hosts play

**Files:** Create `host/sdl/sound_sdl.h`, `host/sdl/sound_sdl.c`. Modify `host/host.h`, `host/sdl/host_sdl.c`, `host/headless/host_headless.[ch]`, `tests/tools/test_app.py`, `tests/tools/test_viewer.py`, `CMakeLists.txt`.

**Interfaces:**
- Consumes: `speaker_play`, `speaker_stop`, `speaker_render`.
- Produces, in `host/host.h`:

```c
/* Plays the tones at once, in place of what was playing. The host copies them. At most HOST_MAX_TONES.
 * Does nothing on a machine without sound. */
void host_play_sound(const struct host_tone *tones, int count, bool repeat);
void host_stop_sound(void);
```

- Produces, in `host_headless.h`: `void headless_on_sound(void (*callback)(const struct host_tone *tones, int count, bool repeat))`; a stop calls it with `NULL, 0, false`.
- Produces, in `sound_sdl.h`: `void sound_sdl_close(void)`, called by `host_shutdown` before `SDL_Quit`.

The SDL side: the first `host_play_sound` opens the default device with `SDL_OpenAudioDeviceStream` (S16, mono, 48000) and a callback that renders what SDL asks for. Set `SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES` to `512` before, for a short delay. Change the speaker only under `SDL_LockAudioStream`, and drop what the stream still holds with `SDL_ClearAudioStream`. If opening fails, write `superkof: no sound: ...` to stderr once and do not try again. A device that is taken away is SDL's business: the default stream moves to the next one.

- [ ] **Step 1: Write the failing tests** in `test_app.py`. Add `"SDL_AUDIO_DRIVER": "dummy"` to `ENVIRONMENT` there and to the environment in `test_viewer.py`.
  - `test_runs_without_a_sound_device`: the game with `SDL_AUDIO_DRIVER=none-such` runs for 3 s, ends with code 0 after `terminate`, and writes one line with `no sound` to stderr.
  - The existing `test_runs_until_it_is_closed` covers the dummy device, with nothing on stderr.
- [ ] **Step 2: Run** the new test. It stays red until Task 4, because nothing plays yet: the line on stderr is missing.
- [ ] **Step 3: Implement** both hosts. `test_sound.c` of Task 4 tests the headless one.
- [ ] **Step 4: Run** `command make test`. Expected: all pass but `test_runs_without_a_sound_device`. Do not commit yet.

### Task 4: The game plays

**Files:** Create `tests/c/test_sound.c`. Modify `game/sound.[ch]`, `game/game.h`, `game/wait.c`, `tests/c/trace_main.c`, `tools/pascal_trace`, `tools/pascal_ref/TRACE.INC`, `tools/trace_format.py`, `tests/tools/test_trace_coverage.py`, `CMakeLists.txt` (tests that link `sound.c` now need the headless host: `test_game_core`, `test_hud`, `test_scores`, `dump_tool` as the linker asks). New or longer scripts in `tests/traces/`.

**Interfaces:**
- Consumes: `tune_tones`, `effect_tones`, `tones_length_ms`, `host_play_sound`, `host_stop_sound`, `wait_ms`, `quick_take_steps` (true if the player moved).
- Produces: the functions of `game/sound.h` keep their names. `struct game` gets `struct { bool tune_playing; uint8_t tune; bool jingle; uint32_t jingle_end_ms; } sound`.

Rules:

| call | does |
|---|---|
| any, with `g->ahead` | nothing at the host; the queue works as before, because it is part of the copy's state |
| `sound_play_tune` | nothing if `sound_on` is false; else starts the tune, repeated |
| `sound_stop_tune` | if a tune plays, stops it. An effect goes on, since in Improved one may still sound when a level begins |
| `sound_play_queued` | empties the queue. Nothing is heard if the sound is off or a tune plays. Else all queued effects go to the host as one list |
| the same, in Original | then `wait_ms` for the list's length |
| the same, in Improved | no waiting. While the jingle lasts, what comes is dropped; a list with the jingle in it starts the jingle's time |
| Ctrl+S off | also silences an effect: `host_stop_sound` in any case |

In `wait.c`, after `quick_take_steps` has moved the player, in `idle_sliding` and at the end of `wait_update`, call `sound_play_queued`.

- [ ] **Step 1: Write the failing tests** in `tests/c/test_sound.c`, with the headless host's reports.
  - `test_effects_in_a_row`: landing and stomp queued: one list of two sweeps, in that order. A fifth effect is dropped.
  - `test_original_stands_still`: after the jingle, 300 to 320 ms have passed and the keys pressed meanwhile are known; in Improved no time has passed.
  - `test_no_effects_under_a_tune`, `test_sound_off`: nothing is reported, the queue is empty, and Original does not wait.
  - `test_jingle_is_not_cut`: in Improved a landing 100 ms into the jingle is not reported; one 310 ms after its start is.
  - `test_new_effect_replaces_the_old`: in Improved two landings 5 ms apart are two reports.
  - `test_looking_ahead_is_silent`: a room on smooth motion, with a shot and with the board's door: each sound is reported exactly once.
  - `test_landing_sounds_at_once`: with fast movement, the landing's report comes within 1 ms of the step that lands, not at the next update.
  - `test_level_change`: entering a level stops the lobby's tune; a dying sweep in Improved is not cut by it.
  - `test_ctrl_s`: off in the lobby stops the tune, on starts it again; off during a jingle stops it; on in level 2 starts nothing.
  - `test_switching_while_standing_still`: F9 in the middle of Original's jingle: it ends on time, is not started again, and the player's keys still work.
- [ ] **Step 2: Run** `build/test_sound`. Expected: FAIL, nothing reported.
- [ ] **Step 3: Implement** `game/sound.c` and the calls in `game/wait.c`.
- [ ] **Step 4: Run** `build/test_sound` and the Python test of Task 3. Expected: pass.
- [ ] **Step 5: Compare the tunes with the Pascal.** Add to the end of the trace record, on both sides: the sound switch (`snd_Enabled`; 1 byte), and the number of notes of the tune that is playing, 0 for none (1 byte). In `pascal_trace`, edits to the copy of `SOUND.PAS` add `trace_Notes: Byte` to the interface and set it in `PlayTune`; `TRACE.INC` writes 0 unless `Sound.Playing`. Add the fields `sound_on` and `tune_notes` to `trace_format.py` and the two bytes to `trace_main.c`.
- [ ] **Step 6: Extend the coverage test first:** `wanted()` also asks for `title tune`, `sound off`, `sound on again in a level` and `sound on again in the lobby`. Run it. Expected: FAIL for what no script plays. Then add or extend scripts until it passes. The board and victory tunes play only during key waits, where no record is written; `test_sound.c` covers their start: add `test_screens_start_their_tunes` for `scr_show_victory`, the board's door and entering a name.
- [ ] **Step 7: Run** `command make test` and `command make test-asan` in the background, and `command make dos-check`. Expected: all pass; 0 differences from the Pascal. The first run is slower, because the reference traces are made anew.
- [ ] **Step 8: Commit** Tasks 3 and 4 as "feat: sound".

### Task 5: Documents and the owner's ear

**Files:** Modify `README.md`, `docs/DEVIATIONS.md`, the spec, and `game/tunes.h` if the owner has chosen a speed.

- [ ] **Step 1: README:** the status no longer says that sound is missing. State how to turn it off (Ctrl+S) and that the game runs silent without a device.
- [ ] **Step 2: DEVIATIONS:** "In both modes": sweeps have a fixed speed, `SWEEP_STEP_CLOCKS`. "Only in the improved game": effects do not stop the game, start at once, and a new one cuts off the old (Decisions 3 to 5).
- [ ] **Step 3: The spec:** section 4.3's table and "One place waits" say that the host gets lists of tones and why; section 7's line on sweeps names the two modes; section 9 marks stage 3 as sound only, since the SDL host has been playable since stage 2.
- [ ] **Step 4: Measure the real delay** on the SDL host once: the time from `host_play_sound` to the callback that renders its first sample, printed by a throwaway build, not committed. Report it. Expected: under 30 ms plus what the system adds.
- [ ] **Step 5: Run** `command make test`. Expected: all pass. Commit "docs: sound".

**After Task 5:** one fresh reviewer over the branch, with this plan's Review Focus; one pass of fixes, each with a failing test first. Then the owner listens under WSL and on Windows, chooses the speed of the sweeps if that is still open, and decides about merging.

## Not in this plan

The DOS speaker (stage 4), new sounds or music, a volume control, saving the sound switch.
