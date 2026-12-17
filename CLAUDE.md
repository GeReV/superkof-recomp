# CLAUDE.md

Super Kof (1991, MS-DOS) reimplemented in C. One game builds for SDL (Linux, Windows, macOS) and for 32-bit DOS with
Open Watcom. The source of truth for behaviour is the byte-exact Pascal rebuild in `../superkof-decomp/src`; treat
that repository as **read-only**.

- Design: `docs/superpowers/specs/2026-12-12-superkof-c-port-design.md`. Plans: `docs/superpowers/plans/`. Both are kept
  out of git.
- The code is in `src/` (`game`, `render`, `host`, `app`, `viewer`), and `#include` lines start from there:
  `"game/game.h"`. `third_party/`, `tests/` and `tools/` are beside it.
- Dependencies go one way: `game -> render -> host/host.h`, and `game -> host/host.h`.
- No platform headers and no host `#ifdef`s in `src/game/` or `src/render/`.
- C99 as accepted by `wcc386 -za99`, gcc, clang and MSVC 2022: no VLAs, no compiler extensions.
- No game file, extracted art, toolchain or build output in git. **Stage files by name, never `git add -A`**: the
  sandbox leaves empty placeholder dotfiles in the project root.
- Asset file names are lower case and fit DOS 8.3.

## Code style

Idiomatic C with C naming conventions. The Pascal decides behaviour, not how the code looks.

- Layout is `.clang-format` and checks are `.clang-tidy` (clang 18): run `make format` and `make lint` before a
  commit. The written C conventions (blank lines, typedefs, enums) are in `~/.claude/conventions/c.md`.
- `snake_case` for functions, variables, types and files; `UPPER_CASE` for macros and enum constants. Module prefixes
  stay: `obj_MoveXCollide` becomes `obj_move_x_collide`, `game_PlayRoom` becomes `game_play_room`.
- Every struct and enum is used through a typedef ending in `_t`, with its tag kept for forward declarations:
  `typedef struct object { ... } object_t;`. Related constants are one `typedef enum`, used as the type of what holds
  them.
- A function that reproduces a Pascal routine names it in a comment: `/* ega_FillRect, EMONKEY 17ca:0628 */`.
- Enums for object kinds, items, sounds and doors; structs passed by pointer; `const` and `static` wherever they apply;
  early returns instead of flags. Pascal's nested procedures become `static` functions with explicit parameters.
- Arrays are 0-based. Where the original's index carries meaning or is compared arithmetically (the player is object
  1, frames count from 1), the numbering may stay, with a comment.
- Long routines, above all `game_PlayRoom`, are split into named `static` functions, one per object kind. The order of
  effects must not change.
- Braces on every `if` and loop body.

## Build and test

`make build`, `make test`, `make test-asan`, `make assets`, `make dos`, `make dos-test`, `make dos-check`. In the zsh tool shell use `command make`.
Put `WATCOM` and `SUPERKOF_RSC` in `local.mk` (ignored by git). Tests that need `MONKEY.RSC` skip without it.

## Releases

Versions are dates: `vYYYY.MM`, the year and month of the release (`v2026.12`), and `vYYYY.MM.N` for a further release
in the same month (`v2026.12.1`). The game's behaviour is fixed by the 1991 original, so there is no major or minor
version to count. Pushing such a tag makes GitHub Actions publish a release (see `BUILDING.md`).
