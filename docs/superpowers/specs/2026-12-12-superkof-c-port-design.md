# Super Kof in C: design

Status: approved (2026-12-12).

Source of truth: `../superkof-re` (`src`, `docs/PROGRAM.md`, `symbols/`), whose Pascal rebuilds the original
executables byte for byte. Structural reference: `../fable5-retro-greenfield` (Bumpy), for its game/host split.

Choices are marked **[decided]** (the owner's) or **[call]** (the author's, open to correction).

## 1. Intent

Super Kof is a 1991 DOS game in Turbo Pascal. The Pascal rebuild runs only on DOS and is tied to EGA hardware.
This project reimplements the game in C so that:

- one game builds for **32-bit DOS with Open Watcom** and for **other platforms with SDL** [decided];
- **optional improvements** can be switched on, such as a higher frame rate and smoother scrolling of the play area
  and sprites [decided];
- the game is **ready for VGA**: 256-colour images, starting with the original art [decided];
- the art is **extracted ahead of time** from `MONKEY.RSC` into PNG and other editable files, which the game loads
  **directly, as loose files** [decided].

## 2. Goals, non-goals, anti-goals

**Goals**

1. The game has two modes (the owner's decision, 2026-12-13). **Original** plays and looks like the original EGA build:
   same rules, pace and pixels. **Improved** has features that can be switched one by one, and may differ. F9 switches
   between the modes at any moment of play.
2. DOS and SDL share all game and drawing code.
3. The improvements work on both hosts. Improved is the mode at the start.
4. Editing an extracted PNG and restarting the game shows the edit.

**Non-goals for this project:** the CGA build, new art, gameplay fixes or rebalancing, gamepads, new music or sound
devices, widescreen, a browser build, a 16-bit DOS build.

**Anti-goals** (failure even if it runs)

- Platform headers or `#ifdef`s for a host in `src/game/` or `src/render/`.
- Anything in Improved that changes Original.
- Any game file or extracted art in git or in an executable.

## 3. Approaches considered

**Where to cut between game and host**

| approach | trade-off |
|---|---|
| Host as a video card: the game writes EGA-like memory | most literal, but the host sees only pixels, so smooth motion needs game changes later |
| **Renderer between game and host (chosen)** | the game asks for "this sprite, this object, here"; needs a designed interface and object identities |
| Separate update pass and draw pass | cleanest, but restructures the main loop and is hard to check against the original |

The owner's move to 32-bit and VGA strengthened the second: both hosts share one software renderer, and a host only
shows a finished image.

**How the game gets its art**

| approach | trade-off |
|---|---|
| Packed data file | no PNG or JSON code in the game and errors found at build time, but a repack after each edit |
| **Loose files (chosen)** | edits show on restart; both builds carry small PNG and JSON decoders, and errors appear at start-up |
| Compiled into the program | single file, but every edit is a rebuild and the executable contains copyrighted art |

## 4. Structure

```
src/game/    translated game logic; knows render.h, host.h and nothing of the platform
src/render/  shared software renderer and asset loading
src/host/    host.h, plus dos/, sdl/ and headless/
src/app/     the program: options, finding the assets
src/viewer/  a program that shows the levels
tools/       extractor, trace comparison
tests/
third_party/ stb_image, cJSON
assets/      extracted files (git-ignored)
docs/
```

Dependencies go one way: `game -> render -> host.h`, and `game -> host.h`.

### 4.1 Game

- A routine-by-routine translation of `MONKEY.INC`, `M1..M5.INC`, `EMONKEY.PAS`, and the logic in `KBD.PAS` and
  `SOUND.PAS`, following the EGA side of every `$IFDEF`. Each C function has a comment naming the Pascal routine it
  reproduces, so the two can be read side by side. The C itself is idiomatic (section 4.4).
- Pascal types map to exact-width C types, and 8- and 16-bit wrapping is written explicitly. In C, arithmetic
  promotes to 32 bits, so each expression that relied on 16-bit results needs a cast.
- Data that lives in the original executable (object placements, warps, tunes, spawn rates) stays in C tables.
- `KeyDown[]` and the 16-entry key ring are game memory. The host delivers scan-code events; the game may also clear
  keys itself, as firing does.
- The game knows whether a tune plays, because its logic reads `Sound.Playing`. The host keeps the tune's time: a sweep
  changes the tone every few microseconds, and a wait held up by the display would make a tune uneven.

### 4.2 Renderer

- Holds two logical 320x200, 8-bit pages. Every draw call draws immediately into the current page, in the original's
  order. This is the **classic image** and is what gets checked against the original.
- Two pages are required, not a convenience: expiring HUD icons blink because they are erased from only one page, the
  energy bar is staggered per page, the companion and projectile frames follow the page number, and the help and
  victory screens wait for page 0. The page number therefore stays visible to the game.
- It offers the operations the game needs: draw a sprite frame in the playfield (clipped) for an identity; draw the
  playfield tiles; draw an image opaquely or masked at a screen position; draw a glyph; fill a rectangle; select and
  show a page; scroll the playfield in; show a picture.
- Positions keep the original units: x in 8-pixel columns, y in pixels. The exception is the pixel-aligned rectangle
  (`Ega.FillRectPx`), used for the HUD box borders.

### 4.3 Host interface

| service | notes |
|---|---|
| show an image | 320x200, 8-bit, plus a 256-entry palette |
| time | the 18.2 Hz tick count, and a finer clock for in-between frames |
| key events | PC set-1 scan codes, press and release, without repeats |
| play a list of tones, stop | PIT divisors and lengths in PIT clocks: a whole tune or effect at once (changed 2026-12-13) |
| start, stop, fatal error | one clean shutdown path, usable from inside any wait |

**One place waits.** The original blocks in many places: the tick loops in `game_PlayRoom` and the title scenes,
`ReadScan`, `Delay`, the speaker sweeps and the scroll-in. All of them go through one shared wait routine that takes
host events and, in smooth mode, shows in-between frames. Nothing else reads
the clock or the keyboard. This keeps the game's blocking structure intact, keeps an SDL window responsive, and lets
the headless host control time completely.

**Key repeat is shared code** [call]. It affects play: firing clears the key, and in the original the keyboard's
repeated press sets it again, so holding Space keeps firing. Hosts drop hardware and system repeats, and the shared
code repeats the most recently pressed key after 500 ms, then about 11 times a second, the usual PC default. Both
builds then fire at the same rate whatever the player's settings. Scripts on the headless host list repeats explicitly.

**DOS host:** VGA mode 13h, a 32-bit extender from Open Watcom (DOS/32A or DOS/4GW, the builder's choice), keyboard
and timer interrupts, PC speaker. Needs a 386 with VGA. All vectors, the timer rate and text mode are restored on
every exit, errors included.

**SDL host:** SDL3, for Linux, Windows and macOS [decided]. Linux (under WSL) and Windows are tested by the owner. macOS
is supported by the code and build files but untested, and the README says so [decided]. No host code may assume one
of these systems: paths, line endings and the program's entry point go through SDL or standard C. Resizable window,
sharp pixels, original 4:3 shape [call]. Keys are taken by physical position, so the Hebrew name entry works on any
layout. The speaker is synthesised as a square wave.

**Headless host:** no window; takes a seed, a key script and simulated time; used for tests.

### 4.4 Code style

**Idiomatic C with C naming conventions** [decided]. The Pascal decides behaviour, not how the code looks.

- `snake_case` for functions, variables, types and files; `UPPER_CASE` for macros and enum constants. Module prefixes
  stay: `obj_MoveXCollide` becomes `obj_move_x_collide`, `game_PlayRoom` becomes `game_play_room`.
- Enums for object kinds, items, sounds and doors; structs passed by pointer; `const` and `static` wherever they apply;
  early returns instead of flags. Pascal's nested procedures become `static` functions with explicit parameters.
- Arrays are 0-based. Where the original's index carries meaning or is compared arithmetically (the player is object
  1, frames count from 1), the numbering may stay, with a comment [call].
- Long routines, above all `game_PlayRoom`, are split into named `static` functions, one per object kind. The order of
  effects must not change [call].
- Braces on every `if` and loop body.

These rules also go into the project's `CLAUDE.md` in stage 1.

## 5. Assets

### 5.1 Extraction

`tools/` gets a Python script (run by uv, like `rsc-dump`) that reads the user's own `MONKEY.RSC`, checks its sha256,
and writes `assets/`. It reuses the decoding and boundary checks of `superkof-re/scripts/rsc-dump`. The output code is
new, because those sheets are for viewing (RGB, labelled, magenta for transparent). It refuses to overwrite an existing
`assets/` unless told to, so edited art is not lost.

### 5.2 Files

All names are lower case and fit DOS 8.3. Every PNG is ordinary 32-bit RGBA [decided].

| path | content |
|---|---|
| `assets/manifest.jsn` | frame rectangles, frame counts, collision sizes, tile attributes |
| `assets/sprites/spr00.png` .. `spr43.png` | one sheet per sprite, frames in order |
| `assets/proj.png`, `assets/digits.png` | projectile images; the digit font |
| `assets/tiles/set1.png` .. `set6.png` | the six tile sets |
| `assets/pics/help.png`, `map.png`, `title.png`, `victory.png` | the 192x160 pictures |
| `assets/levels/lev01.txt` .. `lev20.txt` | 10 rows of tile numbers per level |

- **Recoloured art is extracted as ordinary images.** The original builds sprites 33..43 and the lobby tile copies at
  run time by swapping EGA planes. The extractor bakes them, and the game does no recolouring.
- **The lobby tile set keeps its tile numbers.** It is also the Hebrew font: text drawing indexes it directly,
  including the recoloured copies.
- **Collision size is separate from image size.** The original uses frame width and height in most collision tests
  (some use frame 1's size, and player contact uses a fixed box of 2 columns by 19 rows). The manifest stores the
  original sizes and game logic uses only those. A frame may also have a drawing offset, zero for
  extracted art, so a larger repaint can be positioned.
- **Transparency loses nothing visible.** 19 of the 182 original sprite frames hide colour under their masks (sprites
  14, 15 and 18), none of which is drawn opaquely by the HUD. The two that are (sprites 1 and 5) have only black there.
  Opaque draws paint transparent pixels as colour 0.

### 5.3 Colours

There is no palette file [decided]. Artists work in plain RGBA and never see palette indices.

The renderer still works in 8 bits per pixel, because VGA mode 13h shows 256 colours at once [call]. At start-up the
loader collects every distinct colour used by the PNGs, builds the palette from them, and converts the images. The
original 16 colours always take entries 0..15, because the game also fills rectangles by colour number, and one entry
is reserved for transparent.

- All images together may use at most 255 distinct colours, the original 16 included. Going over is a start-up error
  that names the file that crossed the limit.
- Pixels are either fully transparent or fully opaque. Partial transparency is a start-up error naming the file.
- VGA stores 6 bits per channel, so DOS may show new colours very slightly differently from SDL. The original 16 are
  exact.

The alternative was a 32-bit renderer, with the DOS host reducing each frame to 256 colours. It would allow unlimited
colours and blending on SDL, but costs DOS a conversion of every frame and makes the two builds look different.

### 5.4 Loading

Everything is loaded and checked at start-up. A missing or bad file stops the game, before it changes the video mode,
with a message naming the file and the problem. PNGs are decoded with `stb_image` [decided] and the manifest is parsed
with `cJSON` [call]. Both compile with `wcc386`.

## 6. The improved game

| feature | switch | changes |
|---|---|---|
| fast movement | none: always on | the rules: how the player moves |
| smooth motion | F8 | only the picture |
| 30 or 60 pictures a second | F6; `--fps` for other rates | only the picture |

In Original, F6 and F8 do nothing. Fast movement had a switch, F7, until the owner found it redundant (2026-12-13). A sign in the playfield names what was switched, for 1.5 seconds.

**Fast movement** (`src/game/quick.c`). The original moves the player 8 pixels at a time, 9 times a second. Pictures
between such steps either came late or had to be taken back when a key was released, and the owner felt both. With fast
movement the player walks, jumps and falls in quarter steps of 2 pixels, 36 times a second, on a clock that starts with
the key press. Monsters, shots, doors and timers keep the original's updates.

- The object keeps its nearest column, which is what all other code reads. The pixels beside it are kept apart.
- A released key lets the player go on to the next whole column: the levels are built on those. Original can therefore
  take over at any time, after that column is reached.
- Jumps have the original's speeds. A short one gets 6 to 8 pixels higher, because it starts sooner.
- The player touches things by the pixel, still once an update. The follower is drawn on the player's path.

### Smooth motion

It applies to play in a room and to the title's scenes. The door animation and full-screen pictures keep the original
stepping [call]. The title has no controls to answer, so its scenes simply slide from the last step to this one.

One toggle covers sprites and scrolling [call]. The switch keys are taken by the shared wait routine and never reach
the game.

- The game still updates about 9 times a second. During the wait between updates, the renderer draws extra frames that
  slide the scroll position and each sprite, 30 times a second unless chosen otherwise.
- **They slide towards the next update, not from the last one** (changed 2026-12-13: sliding from the last one showed a
  key press 120 to 220 ms late, and the owner felt it). The next update is worked out ahead of time on a copy of the
  game, with the keys as they are. When a key changes, that is done again, and everything goes on from where it is on
  the screen. The copy never waits, makes a sound, writes a file or leaves the program.
- With fast movement, the look-ahead leaves out the player and the camera: they are drawn where they are. Without it,
  the player slides back when a key is released in the middle of a step.
- Only the playfield (192x160 at 16,16) is recomposed. HUD, text and pictures always come from the classic page.
- The renderer records each update's scroll position and its ordered sprite draws, alongside the classic drawing.
- A key shows with the next picture. Hits and scores still come on the beat of the original, and animation frames
  change at the original rate.

**Identity.** The original deletes an object by moving the last one into its slot, so a slot number is not an identity.
Objects and projectiles get a unique id when spawned, which moves with them. The player, companion, follower and
parallax layers have fixed ids.

**Snap, don't slide** for: a new identity; a room change, warp, respawn or scroll-in; the player's temporary drawing
offsets (2 columns or 10 rows in frames 10 to 12); and any jump too large to be movement.

**Parallax layers** encode part of their movement in their animation frame, so sliding them naively would judder. They
need a continuous offset of their own. If that cannot be made to look right, they keep stepping.

**Possible later: extra animation frames.** Smooth motion moves sprites between positions, but their poses still change
at the original rate. Art could later carry extra display-only frames, shown between the original ones. The game would
go on counting only the original frames, so nothing in play changes. Not part of stages 1 to 5.

## 7. Fidelity

This is about Original.

### 7.1 Kept exactly

- **Random numbers.** `Random` follows the algorithm in the original's System segment, read from the binary rather
  than recalled. The seed is injectable.
- **Rounding.** Two places use Turbo Pascal's 6-byte `Real`: the parallax position and the bouncing ball's damping
  (`Round(SavedDy * 0.9)`). Every reachable input is run through a small Pascal program, and the C must match that table.
- **Pacing.** The tick comparison stays on single bytes, wrap-around included.
- **Gameplay defects** listed in `PROGRAM.md` section 8, except those below.
- **`score.dat`.** Same 88-byte format, interchangeable with the original, written field by field.

### 7.2 Deliberate differences

Each gets a comment in the code and a line in `docs/DEVIATIONS.md`.

| original | here |
|---|---|
| Variables start with whatever was in memory | zeroed; the stray "object 0 opens the high-score board" case (defect 6) cannot happen |
| Reads and writes past table ends: scan codes over 83, the 10-entry blank loop, "entry 0" of the score table | bounded, keeping the result a player would normally see |
| An object can be deleted twice in one update, by falling off-screen or by deleting itself and then being culled, which can drop the count to 0 and hang the game (defects 3 and 4) | the double deletion is kept, but no deletion path may remove the player's entry |
| On the first monkey pickup, the follower can be drawn with a frame number that was never set | frame 0 draws nothing |
| Speaker sweeps and the scroll-in run as fast as the CPU allows, and sweeps hold up the game while they play | fixed durations, see below; effects hold up only the original mode |
| A disk error on `score.dat` halts with interrupts hooked | treated as no score file |

**Durations.** There is no single correct speed: it depended on the player's PC. Starting values are measured from the
Pascal build under `superkof-re`'s `make run` (DOSBox-X defaults), and all sit together as named constants. The owner
then adjusts them by ear and eye in stage 3. State traces do not check them.

## 8. Verification

The Pascal build is the reference.

- **State traces.** A copy of the Pascal sources, kept in this project's build area and never in `superkof-re`, is
  instrumented to fix the random seed, take keys from a script and write the game state after every update. The C game
  on the headless host does the same, and a tool reports the first difference. Script events are tied to update
  numbers and to key waits, not to time, so both sides see the same input.
- **Pixels.** At chosen updates both sides also dump the shown page. They must be identical. Pictures, text screens
  and every HUD state are included.
- **Coverage.** Scripts together reach all 20 levels, every object kind, all four bosses, the victory screen, name
  entry and the help screen. Starting a script in a given level with given flags is allowed on both sides.
- **Smooth mode.** The state trace must be the same with it on and off. Its look is judged by the owner.
- **Assets.** Every extracted image and map, loaded by the C code, is compared with a direct decode of `MONKEY.RSC`.
- **Hosts.** Played by hand: SDL on Linux under WSL and on Windows, and DOS in DOSBox-X. Automated tests run on Linux,
  and the headless tests also run on Windows.

Tests that need the original files are skipped, with a message, when they are absent.

## 9. Order of work

1. Extractor, asset loader, and the renderer showing a static level on the SDL host.
2. Game logic with the headless host, checked by traces as each part lands.
3. Sound on the SDL host; the owner tunes the sound and scroll-in durations.
4. The DOS host complete and playable.
5. Smooth motion on both.

Changed 2026-12-13 at the owner's wish: smooth motion came right after 2, on the SDL host. DOS gets it with 4.

The DOS compiler builds the shared code from stage 1 on, so portability problems show early.

## 10. Constraints

- C99 as accepted by `wcc386 -za99`. A small C99 test compiled and linked for 32-bit DOS with the copy of Open Watcom
  2.0 beta in the Bumpy project.
- The Open Watcom path is configurable; the toolchain is never committed.
- `.gitignore` excludes `assets/`, original files, toolchains and build output from the first commit. The empty
  sandbox dotfiles in the working directory are never staged.

## 11. Left to the builder

Exact function signatures and file division; the extender; the JSON library; the build system, provided one command
builds each target; trace format; the in-between frame rate on DOS; the DOS timer programming; the jump size that
counts as "too large to be movement".
