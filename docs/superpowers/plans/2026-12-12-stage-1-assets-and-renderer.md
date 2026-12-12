# Stage 1: Assets, Renderer and Level Viewer Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Extract the art from `MONKEY.RSC` into editable files, load them in C, and show any of the 20 levels in an SDL window through the shared renderer.

**Architecture:** A Python tool writes `assets/`. Shared C code in `render/` loads those files into 8-bit images with one generated palette, and draws into two 320x200 pages. Hosts only show a finished page and report events. A small viewer program ties them together; the game logic arrives in stage 2.

**Tech Stack:** C99, CMake 3.16+, SDL2, stb_image 2.34, cJSON 1.7.18, Python 3.11+ under uv, pytest, Open Watcom 2.0 (compile check).

**Spec:** `docs/superpowers/specs/2026-12-12-superkof-c-port-design.md`. This plan covers stage 1 of its section 9. Stages 2 to 5 get their own plans, each written when the previous stage is done.

## Global Constraints

- C99 as accepted by `wcc386 -za99`, gcc, clang and MSVC 2022: no VLAs, no compiler extensions.
- No platform headers and no host `#ifdef`s in `game/` or `render/`.
- `snake_case` for functions, variables, types and files; `UPPER_CASE` for macros and enum constants. Braces on every `if` and loop body.
- A C function that reproduces a Pascal routine names it in a comment, e.g. `/* ega_FillRect, EMONKEY 17ca:0628 */`.
- Asset file names are lower case and fit DOS 8.3. Every PNG the extractor writes is 32-bit RGBA.
- No game file, extracted art, toolchain or build output in git. Stage files by name, never `git add -A`: the sandbox leaves empty placeholder dotfiles in the project root.
- `../superkof-re` is read-only.
- Tests needing `MONKEY.RSC` find it through `SUPERKOF_RSC`, default `orig/MONKEY.RSC`, and skip with a message when it is absent. On this machine: `SUPERKOF_RSC=$PWD/../superkof-re/orig/MONKEY.RSC`.
- Commit messages end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. A PNG re-saved by an editor as RGB, indexed or 16-bit: it loads like the RGBA original (Task 3).
2. The program started without extracted assets, or from another folder: a message naming the missing file and how to create or point to `assets/`, not a crash (Tasks 3, 6).
3. A level text file edited on Windows (CRLF), or with a short row or a tile number the set lacks: CRLF loads; the others are errors naming the file and line (Task 3).
4. A sheet cropped or resized so that a manifest frame falls outside it: an error naming the file and frame (Task 3).
5. `manifest.jsn` hand-edited into invalid JSON, or with a missing or wrong-typed field: an error naming the field, not a crash (Task 3).

## File Structure

| path | responsibility |
|---|---|
| `CMakeLists.txt`, `Makefile` | native build and tests; `make` shortcuts and the Watcom compile check |
| `CLAUDE.md`, `README.md`, `.gitignore` | project rules, user instructions, exclusions |
| `third_party/stb/`, `third_party/cjson/` | vendored decoders with their licences |
| `tools/extract_assets` | `MONKEY.RSC` to `assets/` |
| `render/palette.[ch]` | colour collection |
| `render/image.[ch]` | PNG file to 8-bit image |
| `render/assets.[ch]` | manifest, levels, all images |
| `render/render.[ch]` | pages and drawing |
| `game/level_data.[ch]`, `game/hud.[ch]` | level-to-tile-set table; the screen frame |
| `host/host.h`, `host/sdl/host_sdl.c`, `host/sdl/scan_codes.[ch]` | host interface; SDL host; key mapping |
| `viewer/main.c` | the level viewer |
| `tests/c/`, `tests/tools/` | CTest programs; pytest |

---

### Task 1: Project skeleton and palette

**Files:**
- Create: `.gitignore`, `CLAUDE.md`, `CMakeLists.txt`, `Makefile`, `third_party/stb/{stb_image.h,stb_image.c}`, `third_party/cjson/{cJSON.c,cJSON.h,LICENSE}`, `render/palette.h`, `render/palette.c`, `tests/c/check.h`
- Test: `tests/c/test_palette.c`

**Interfaces:**
- Produces (`render/palette.h`):

```c
enum { PALETTE_SIZE = 256, EGA_COLOR_COUNT = 16, COLOR_TRANSPARENT = 255 };
struct palette { uint8_t rgb[PALETTE_SIZE][3]; int count; };
void palette_init(struct palette *palette);   /* the 16 EGA colours, count = 16 */
int palette_find_or_add(struct palette *palette, uint8_t r, uint8_t g, uint8_t b); /* index, or -1 when 255 are used */
```

- Produces: CMake library `superkof_shared` (everything in `render/`, `game/`, `third_party/`); CMake function `superkof_add_test(name sources...)`; `tests/c/check.h` with `CHECK(cond)` and `CHECK_STR_CONTAINS(text, part)`, which print file and line and make `main` return 1 through `check_result()`.

- [ ] **Step 1: Initialise git and the exclusions**

Run `git init -b main`. `.gitignore` lists `/assets/`, `/orig/`, `/build/`, `/toolchain/`, `/local.mk`, `__pycache__/`, `.pytest_cache/`, `.claude/`.

- [ ] **Step 2: Vendor the libraries**

`stb_image.h` 2.34 from `nothings/stb` commit `1da9ade1e66195252114f5da497f244704a6c58d`, and cJSON from tag `v1.7.18`. Check sha256: `stb_image.h` `dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020`, `cJSON.c` `75c51de8fa40ac9d7a99319c6330719bd692eb81c0a869265f3d4c682533f9b9`, `cJSON.h` `0578cc29132912edbc88f83207a8fc76e5db3db0605497e909a9384ef3cc474b`. `stb_image.c` is ours: it defines `STB_IMAGE_IMPLEMENTATION`, `STBI_ONLY_PNG`, `STBI_NO_LINEAR`, `STBI_NO_HDR`, `STBI_NO_SIMD` and `STBI_NO_THREAD_LOCALS`, then includes the header. With these settings it compiled and linked with Watcom and decoded RGBA, RGB, indexed and 16-bit test PNGs correctly under gcc (checked 2026-12-12).

- [ ] **Step 3: Write the build files**

CMake: C99, extensions off; `-Wall -Wextra -Werror` (MSVC: `/W4 /WX`) for project code only, not `third_party/`. `Makefile` targets:
  - `make build`, `make test` (CTest, then `uv run --with pytest pytest tests/tools`);
  - `make assets` (runs the extractor on `$(SUPERKOF_RSC)`);
  - `make dos-check`: compile every `.c` in `render/`, `game/` and `third_party/` with `wcc386 -zq -bt=dos -za99` into `build/dos/`, adding `-wx -we` for project code only. The toolchain path is `WATCOM`, from the environment or an ignored `local.mk`; an unset path is an error naming the variable.

- [ ] **Step 4: Write `CLAUDE.md`**

Contents: what the project is; the Global Constraints above; spec section 4.4 in full; the dependency rule `game -> render -> host.h`; how to build and test.

- [ ] **Step 5: Write the failing test** `tests/c/test_palette.c`

```c
struct palette p;
palette_init(&p);
CHECK(p.count == 16);
CHECK(p.rgb[6][0] == 170 && p.rgb[6][1] == 85 && p.rgb[6][2] == 0);       /* EGA brown */
CHECK(p.rgb[8][0] == 85 && p.rgb[8][1] == 85 && p.rgb[8][2] == 85);
CHECK(palette_find_or_add(&p, 170, 85, 0) == 6);
CHECK(palette_find_or_add(&p, 1, 2, 3) == 16);
CHECK(palette_find_or_add(&p, 1, 2, 3) == 16);
/* add distinct colours until 255 are used */
CHECK(p.count == 255);
CHECK(palette_find_or_add(&p, 9, 9, 9) == -1);
CHECK(palette_find_or_add(&p, 1, 2, 3) == 16);   /* existing colours still resolve when full */
```

- [ ] **Step 6: Run it and see it fail:** `make build`. Expected: link error, `palette_init` undefined.
- [ ] **Step 7: Implement `render/palette.c`.** The EGA colours are `rsc-dump`'s `EGA` list. A linear search is enough.
- [ ] **Step 8: Verify:** `make test` passes; `make dos-check` exits 0 with no warnings from project code.
- [ ] **Step 9: Commit** the files above by name: `build: project skeleton, vendored decoders and palette`.

---

### Task 2: Asset extractor

**Files:**
- Create: `tools/extract_assets` (executable, uv shebang, no dependencies)
- Test: `tests/tools/test_extract_assets.py`, `tests/tools/rsc_reference.py`, `tests/tools/png_read.py`

**Interfaces:**
- Consumes: the layout documented at the top of `../superkof-re/scripts/rsc-dump`; copy its decoding and boundary checks, not its output code.
- Produces: `tools/extract_assets [--rsc PATH] [--out DIR] [--force]`, defaults `orig/MONKEY.RSC` and `assets`. Exit 0 written, 1 refused or bad input, 2 usage.
- Produces: `assets/` as in spec section 5.2, and `manifest.jsn`:

```json
{
  "version": 1,
  "sprites": [{"file": "sprites/spr00.png",
               "frames": [{"x": 0, "y": 0, "w": 16, "h": 16, "dx": 0, "dy": 0, "cols": 2, "rows": 16}]}],
  "projectiles": {"file": "proj.png", "frames": []},
  "digits": {"file": "digits.png", "frames": []},
  "tile_sets": [{"file": "tiles/set1.png", "tiles": [{"attribute": 0, "frames": [{"x": 0, "y": 0}]}]}],
  "pictures": {"help": "pics/help.png", "map": "pics/map.png", "title": "pics/title.png", "victory": "pics/victory.png"},
  "levels": ["levels/lev01.txt"]
}
```

  `x,y,w,h` is the frame's pixel rectangle in the sheet; `dx,dy` the drawing offset; `cols,rows` the collision size (8-pixel columns, pixel rows). Digits and projectiles use the sprite frame form.
- Produces: `tests/tools/rsc_reference.py` with `sprite_frame(sprite, frame)`, `tile_frame(tile_set, tile, frame)`, `picture(name)`, `level(n)`, each returning rows of colour numbers 0..15 (255 transparent), or tile numbers for `level`. It is written from the layout description and must not import the extractor, so that it can catch the extractor's mistakes.

**Fixed values**

- Sheets: sprite, projectile and digit frames left to right with no gap, top aligned, unused area transparent. Tile sheets: 64 pixels wide, tile n in pixel row 16n, its frames left to right. Transparent pixels are `(0,0,0,0)`.
- Tile sets in file order: `set1` 0x108E4, `set2` 0x12CC3, `set3` 0x14D1C, `set4` 0x15CC3 (lobby), `set5` 0x16B7E, `set6` 0x188C9.
- Level map offsets: `map_LevelMapOffset` in `../superkof-re/src/pascal/MONKEY.INC`. The extractor needs only `MONKEY.RSC`, not the EXE.
- Level files: 10 lines, one per map row from the top; two-digit lower-case hex tile numbers separated by single spaces; LF endings.
- Lobby copies: tiles 1..0x1C copied to 0x1D with selectors (3,2,1,4), then to 0x39 with (1,2,1,4), giving 85 tiles.
- Recoloured sprites, as `dst: src (selectors)`: 33: 7 (1,1,3,4); 34: 9 (2,1,3,4); 35: 10 (0,2,3,4); 36: 11 (0,2,3,4); 37: 24 (2,1,3,4); 38: 7 (1,3,2,2); 39: 32 (1,2,3,2); 40: 17 (255,2,3,4); 41: 1 (1,2,3,2); 42: 3 (2,1,3,4); 43: 3 (1,2,1,4).
- Selector k: the new plane is source plane k (1..4); 0 gives all zeros; 255 all ones. The mask is copied.
- Accepted sha256 of `MONKEY.RSC`: `1f4cd6138edd51f6a53f088ee43038a800698c2f44cc5c5b4fe2a198e0b2f58f`.

- [ ] **Step 1: Write the failing tests** (all but the last two need `MONKEY.RSC`)

```python
def test_every_sprite_frame_matches_reference(): ...     # all 44 sprites, pixel for pixel through the manifest
def test_every_tile_frame_matches_reference(): ...       # 6 sets; set4 has 85 tiles
def test_pictures_match_reference(): ...                 # 4 pictures, each 192x160
def test_levels_match_reference(): ...                   # 20 files, 10 lines each
def test_collision_sizes():                              # spot values from the original data
    assert (frame(1, 0)["cols"], frame(1, 0)["rows"]) == (2, 19)
    assert (frame(26, 0)["cols"], frame(26, 0)["rows"]) == (8, 62)
def test_pngs_are_rgba(): ...                            # IHDR bit depth 8, colour type 6, for every PNG
def test_names_fit_dos_8_3(): ...                        # ^[a-z0-9]{1,8}(\.[a-z0-9]{1,3})?$ for every path part
def test_refuses_to_overwrite(): ...                     # a second run exits 1 and leaves an edited file unchanged; --force replaces it
def test_rejects_wrong_file(tmp_path): ...               # a 10-byte file: exit 1, message contains "sha256"
def test_missing_file(tmp_path): ...                     # exit 1, message contains the path
```

- [ ] **Step 2: Run and see them fail:** `uv run --with pytest pytest tests/tools -q`. Expected: failures, extractor not found.
- [ ] **Step 3: Implement `tools/extract_assets`.** Write into a temporary sibling directory and rename it at the end, so a failed run leaves no half-written `assets/`.
- [ ] **Step 4: Verify:** the tests pass; `make assets` succeeds; `git status` does not list `assets/`.
- [ ] **Step 5: Commit:** `feat: extract MONKEY.RSC into editable assets`.

---

### Task 3: Asset loader

**Files:**
- Create: `render/image.h`, `render/image.c`, `render/assets.h`, `render/assets.c`, `game/level_data.h`, `game/level_data.c`
- Test: `tests/c/test_assets.c`, `tests/tools/make_fixture.py` (writes a tiny valid asset set and broken variants into the build directory, so these tests need no game files)

**Interfaces:**
- Consumes: `struct palette`, `palette_find_or_add`; the manifest format of Task 2.
- Produces (`render/image.h`):

```c
struct image_view { const uint8_t *pixels; int stride, width, height; };   /* 8-bit colour numbers */
struct image { uint8_t *pixels; int width, height; };
bool image_load(struct image *image, const char *path, struct palette *palette, char *error, size_t error_size);
void image_free(struct image *image);
```

- Produces (`render/assets.h`):

```c
enum { SPRITE_COUNT = 44, MAX_SPRITE_FRAMES = 13, PROJECTILE_COUNT = 6, DIGIT_COUNT = 10, TILE_SET_COUNT = 6,
       MAX_TILES = 85, MAX_TILE_FRAMES = 4, TILE_SIZE = 16, LEVEL_COUNT = 20, MAX_MAP_COLS = 201, MAP_ROWS = 10 };
enum picture_id { PICTURE_HELP, PICTURE_MAP, PICTURE_TITLE, PICTURE_VICTORY, PICTURE_COUNT };
struct sprite_frame { struct image_view view; int16_t draw_dx, draw_dy; int16_t cols, rows; };
struct sprite { int frame_count; struct sprite_frame frames[MAX_SPRITE_FRAMES]; };   /* frames[0] is the original's frame 1 */
struct tile { uint8_t frame_count, attribute; struct image_view frames[MAX_TILE_FRAMES]; };
struct tile_set { int tile_count; struct tile tiles[MAX_TILES]; };
struct level_map { int width; uint8_t tiles[MAX_MAP_COLS][MAP_ROWS]; };
struct assets;    /* full definition in the header: palette, sprites, projectiles, digits, tile_sets, pictures, levels, owned images */
struct assets *assets_load(const char *directory, const uint8_t level_tile_set[LEVEL_COUNT],
                           char *error, size_t error_size);   /* NULL on failure, error filled */
void assets_free(struct assets *assets);
```

- [ ] **Step 1: Write the failing tests**

```c
/* valid fixture */
CHECK(assets != NULL);
CHECK(assets->sprites[0].frames[0].cols == 2);
CHECK(assets->levels[0].tiles[3][9] == 0x1a);            /* column 3, bottom row */
/* the same picture saved as RGBA, RGB, indexed and 16-bit gives identical pixels */
CHECK(memcmp(rgba.pixels, indexed.pixels, size) == 0);   /* and rgb, rgb16 */
/* alpha 0 becomes COLOR_TRANSPARENT; a level file with CRLF loads the same as with LF */
```

  Each broken fixture returns NULL with an error that contains the given text:

  | fixture | error contains |
  |---|---|
  | no such directory | `manifest.jsn` and `extract_assets` |
  | invalid JSON | `manifest.jsn` |
  | `"w"` missing from a frame; `"cols"` is a string | `sprites[0].frames[0].w`; `sprites[0].frames[0].cols` |
  | 43 sprites; 14 frames in one sprite | `sprites`; `sprites[0].frames` |
  | frame rectangle outside its sheet | `spr00.png` and `frame 0` |
  | a listed PNG missing; a truncated PNG | the file name |
  | a pixel with alpha 128 | the file name and `partly transparent` |
  | more than 255 colours in total | the file name and `255` |
  | level row too short; 9 rows; tile number beyond its set | `lev01.txt` and the line number |

- [ ] **Step 2: Run and see them fail:** `make build`. Expected: missing headers.
- [ ] **Step 3: Implement.** Decode with `stbi_load(path, &width, &height, &channels, 4)`, which converts every PNG type to RGBA; put `stbi_failure_reason()` in the error. Only `render/image.c` includes `stb_image.h`. Load order is sprites, projectiles, digits, tile sets, pictures, levels, so the palette is the same on every host. The tile range check needs each level's tile set: create `game/level_data.h` with `extern const uint8_t level_tile_set[LEVEL_COUNT];` (0-based set numbers: level 1 is 3; 2-4 are 0; 5-8 are 1; 9-12 are 2; 13-16 are 4; 17-20 are 5) which callers pass to `assets_load`. `render/` must not include `game/`.
- [ ] **Step 4: Verify:** `make test` and `make dos-check` pass; the test program is clean under `-fsanitize=address,undefined` (add a `make test-asan` target).
- [ ] **Step 5: Commit:** `feat: load extracted assets with checked errors`.

---

### Task 4: Renderer

**Files:**
- Create: `render/render.h`, `render/render.c`, `game/hud.h`, `game/hud.c`
- Test: `tests/c/test_render.c`

**Interfaces:**
- Consumes: `struct image_view`, `struct sprite_frame`, `struct tile_set`, `struct level_map`.
- Produces (`render/render.h`):

```c
enum { SCREEN_W = 320, SCREEN_H = 200, COLUMN_W = 8,
       PLAYFIELD_X = 16, PLAYFIELD_Y = 16, PLAYFIELD_W = 192, PLAYFIELD_H = 160,
       PLAYFIELD_COLS = 24, SCROLL_IN_STEPS = 20 };
enum draw_mode { DRAW_MASKED, DRAW_OPAQUE };   /* opaque paints transparent pixels as colour 0 */
struct renderer { uint8_t pages[2][SCREEN_W * SCREEN_H]; uint8_t draw_page, shown_page; };
void render_init(struct renderer *r);                                          /* both pages 0, draw and shown page 0 */
void render_set_draw_page(struct renderer *r, uint8_t page);
void render_show_page(struct renderer *r, uint8_t page);
const uint8_t *render_shown_pixels(const struct renderer *r);
void render_fill_columns(struct renderer *r, int col1, int y1, int col2, int y2, uint8_t color);   /* inclusive */
void render_fill_pixels(struct renderer *r, int x1, int y1, int x2, int y2, uint8_t color);        /* inclusive */
void render_image(struct renderer *r, int col, int y, const struct image_view *view, enum draw_mode mode);
void render_picture(struct renderer *r, const struct image_view *view);        /* opaque, at the playfield's corner */
void render_sprite(struct renderer *r, const struct sprite_frame *frame, int x, int y, int scroll_x);
void render_playfield(struct renderer *r, const struct tile_set *set, const struct level_map *map,
                      int scroll_x, unsigned frame_counter);
void render_scroll_in_step(struct renderer *r, int step);                      /* 0 .. SCROLL_IN_STEPS - 1 */
```

- Produces (`game/hud.h`): `void hud_draw_screen_layout(struct renderer *r);`

**Fixed behaviour**

- `render_sprite`: the top-left screen pixel is `(PLAYFIELD_X + (x - scroll_x) * 8 + draw_dx, PLAYFIELD_Y + y + draw_dy)`; masked; clipped to the playfield rectangle. `x`, `y` and `scroll_x` are the original's units.
- `render_playfield`: `scroll_x` is in 8-pixel columns and tiles are 2 columns wide, so an odd value shows half tiles at both edges. The tile frame is `frame_counter % frame_count`. Opaque. The caller keeps `0 <= scroll_x <= (map width - 12) * 2`; assert it.
- `render_scroll_in_step`: always works on page 0 and reads page 1, whatever the current pages. Each step moves page 0's playfield down 8 rows and fills playfield rows 0..7 from page 1's playfield rows `152 - 8 * step` to `159 - 8 * step`. After 20 steps the two playfields are equal.
- Every function clips to the page; `render_image` does not clip to the playfield.
- `hud_draw_screen_layout`: the values of `hud_DrawScreenLayout` in `M5.INC`, EGA side, on both pages, ending with draw page 1 and shown page 0.

- [ ] **Step 1: Write the failing tests** in `tests/c/test_render.c`, with small hand-made images

```c
/* test_fill_edges_inclusive */      render_fill_pixels(&r, 14, 14, 209, 177, 8): (14,14) and (209,177) are 8; (13,14) and (210,177) are 0
/* test_fill_columns */              render_fill_columns(&r, 28, 156, 37, 174, 5): x 224..303 and y 156..174 are 5, neighbours are 0
/* test_opaque_paints_black */       a transparent pixel over colour 7 gives 0 with DRAW_OPAQUE and 7 with DRAW_MASKED
/* test_sprite_position */           x 3, y 10, scroll_x 1: the first pixel lands at (32, 26)
/* test_sprite_clips_four_edges */   16x16 sprites straddling each edge change nothing outside x 16..207, y 16..175
/* test_sprite_fully_outside */      x -100, 100, y -100 and 300 leave the page unchanged
/* test_playfield_odd_scroll */      scroll_x 1: screen x 16..23 shows the right half of map column 0
/* test_tile_animation */            a 3-frame tile at frame_counter 4 shows frame 1
/* test_scroll_in */                 after step 0, playfield rows 0..7 equal page 1 rows 152..159; after all steps the playfields match and HUD pixels are unchanged
/* test_draws_only_on_draw_page */   drawing on page 1 leaves page 0 unchanged
/* test_screen_layout */             (0,0) is 7, (14,14) is 8, (224,156) is 0, on both pages
```

- [ ] **Step 2: Run and see them fail:** `make build`. Expected: missing `render.h`.
- [ ] **Step 3: Implement** with one static clipped blit that all image drawing uses.
- [ ] **Step 4: Verify:** `make test`, `make test-asan` and `make dos-check` pass.
- [ ] **Step 5: Commit:** `feat: shared two-page renderer`.

---

### Task 5: Check the C path against the original data

**Files:**
- Create: `tests/c/dump_tool.c`, `tests/tools/test_c_assets.py`

**Interfaces:**
- Consumes: `assets_load`, `render_*`, `level_tile_set`, `rsc_reference`.
- Produces: `build/dump_tool ASSETS image KIND INDEX FRAME` (KIND: `sprite`, `projectile`, `digit`, `picture`, `tile1`..`tile6`) and `build/dump_tool ASSETS level N SCROLL COUNTER`. Output on stdout: one line `WIDTH HEIGHT`, then raw bytes. `level` prints only the 192x160 playfield.

- [ ] **Step 1: Write the failing tests**

```python
def test_loaded_images_match_rsc(): ...   # every sprite, projectile, digit, picture and tile frame equals rsc_reference
def test_levels_match_rsc():              # for each level: scroll 0, 1 and the maximum; counters 0 and 5
    ...                                   # expected playfield composed in Python from rsc_reference tiles and maps
```

  Add `projectile(n)` and `digit(n)` to `rsc_reference.py`. Colour numbers 0..15 compare directly, because the palette starts with the EGA colours.

- [ ] **Step 2: Run and see them fail:** `uv run --with pytest pytest tests/tools/test_c_assets.py -q`. Expected: `dump_tool` not found.
- [ ] **Step 3: Implement `dump_tool`.** Set stdout to binary mode on Windows.
- [ ] **Step 4: Verify:** all pass. A mismatch means a bug in the extractor, loader or renderer: fix it there, not in the reference, unless the layout description shows the reference is wrong.
- [ ] **Step 5: Commit:** `test: compare loaded assets and levels with MONKEY.RSC`.

Comparison with pages drawn by the original program starts in stage 2, when the instrumented Pascal build exists.

---

### Task 6: SDL host and level viewer

**Files:**
- Create: `host/host.h`, `host/sdl/host_sdl.c`, `host/sdl/scan_codes.h`, `host/sdl/scan_codes.c`, `viewer/main.c`, `README.md`
- Modify: `CMakeLists.txt`
- Test: `tests/c/test_scan_codes.c`

**Interfaces:**
- Produces (`host/host.h`), to be extended with time and sound in later stages:

```c
enum host_event_type { HOST_EVENT_KEY_DOWN, HOST_EVENT_KEY_UP, HOST_EVENT_QUIT };
struct host_event { enum host_event_type type; uint8_t scan_code; };   /* PC set 1; no repeats */
bool host_init(const char *title, char *error, size_t error_size);
void host_shutdown(void);
void host_present(const uint8_t *pixels, const uint8_t rgb[256][3]);   /* 320x200 */
bool host_poll_event(struct host_event *event);                        /* false when none is waiting */
void host_sleep_ms(unsigned ms);
void host_show_error(const char *message);                             /* message box and stderr; works before host_init */
```

- Produces (`host/sdl/scan_codes.h`): `uint8_t scan_code_from_sdl(SDL_Scancode code);` returning 0 for keys a PC set-1 keyboard of 83 keys lacks.
- Produces: `build/superkof_view [--assets DIR] [LEVEL]`.

- [ ] **Step 1: Write the failing test** `tests/c/test_scan_codes.c`

```c
CHECK(scan_code_from_sdl(SDL_SCANCODE_ESCAPE) == 1);
CHECK(scan_code_from_sdl(SDL_SCANCODE_Q) == 16);
CHECK(scan_code_from_sdl(SDL_SCANCODE_RETURN) == 28);
CHECK(scan_code_from_sdl(SDL_SCANCODE_LCTRL) == 29 && scan_code_from_sdl(SDL_SCANCODE_RCTRL) == 29);
CHECK(scan_code_from_sdl(SDL_SCANCODE_M) == 50);
CHECK(scan_code_from_sdl(SDL_SCANCODE_SPACE) == 57);
CHECK(scan_code_from_sdl(SDL_SCANCODE_F1) == 59 && scan_code_from_sdl(SDL_SCANCODE_F10) == 68);
CHECK(scan_code_from_sdl(SDL_SCANCODE_UP) == 72 && scan_code_from_sdl(SDL_SCANCODE_KP_8) == 72);
CHECK(scan_code_from_sdl(SDL_SCANCODE_LEFT) == 75 && scan_code_from_sdl(SDL_SCANCODE_RIGHT) == 77);
CHECK(scan_code_from_sdl(SDL_SCANCODE_KP_5) == 76 && scan_code_from_sdl(SDL_SCANCODE_DOWN) == 80);
CHECK(scan_code_from_sdl(SDL_SCANCODE_F11) == 0 && scan_code_from_sdl(SDL_SCANCODE_LGUI) == 0);
```

  Also check that all 26 letters, 10 digits and the keys `- = [ ] ; ' \` , . / \` give the positions in `ScanToAscii` (`KBD.PAS`).

- [ ] **Step 2: Run and see it fail:** `make build`. Expected: missing header.
- [ ] **Step 3: Implement the SDL host.** Use `find_package(SDL2)`, falling back to `FetchContent` of SDL at tag `release-2.30.0`, linked statically. Window 960x720, resizable; the 320x200 image is stretched to a 4:3 area and letterboxed, with nearest-neighbour scaling. Drop events whose `repeat` is set. Use `SDL_main` through `SDL2::SDL2main`.
- [ ] **Step 4: Implement the viewer.** It draws the screen layout and the playfield of LEVEL (default 1), advancing the frame counter every 110 ms. Left and Right scroll one column, repeating while held, and stop at the ends. Up and Down change level. Esc or closing the window quits. Assets come from `--assets`, else `assets` in the working directory, else `assets` beside the program. A load error goes to `host_show_error` and exits 1. LEVEL outside 1..20 prints usage and exits 2.
- [ ] **Step 5: Verify on Linux:** `make test` passes. `SDL_VIDEODRIVER=dummy build/superkof_view --assets /nonexistent` exits 1 and stderr names `manifest.jsn` and `extract_assets`. `SDL_VIDEODRIVER=dummy timeout 3 build/superkof_view 5` runs until the timeout (exit 124).
- [ ] **Step 6: Write `README.md`:** what the project is; that no game files are included and which `MONKEY.RSC` is needed; extracting; building on Linux and on Windows (Visual Studio 2022 with CMake, or `cmake -B build` and `cmake --build build`); that macOS should build but is untested; editing a PNG and the 255-colour and transparency rules; the DOS compile check.
- [ ] **Step 7: Commit:** `feat: SDL host and level viewer`.
- [ ] **Step 8: Owner check.** Ask the owner to: run `build/superkof_view` under WSL and walk all 20 levels; build and run it on Windows; change a few pixels of `assets/tiles/set1.png`, restart, and see the change on level 2. Record the result. Stage 1 is done when all three work.

## Spec coverage

| spec section | here | later |
|---|---|---|
| 4.2 renderer | pages, all drawing operations | object identities (2), recomposition (5) |
| 4.3 host interface | image, events, errors | shared wait, time, key repeat (2); sound (3); DOS (4) |
| 4.4 style | `CLAUDE.md` | every stage |
| 5 assets | all | |
| 6 smooth motion | | 5 |
| 7 fidelity | hitbox sizes, collected colours | 2, 3 |
| 8 verification | assets and levels against `MONKEY.RSC` | traces and page dumps (2) |
