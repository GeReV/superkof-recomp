# Super Kof in C

A reimplementation in C of **Super Kof** (Hebrew for "Super Monkey"), a 1991 MS-DOS action game by Udi and Yuval
Aharoni, published by BUG Multisystem Ltd. It follows the byte-exact Pascal reconstruction in the `superkof-re`
project, and is meant to run on Linux, Windows, macOS and 32-bit DOS.

**Status: stage 1.** The original art can be extracted, edited and viewed, level by level. There is no game to play
yet. See `docs/superpowers/specs/` for the design and `docs/superpowers/plans/` for the plans.

No game files are included. You need `MONKEY.RSC` from your own copy of the game, with this sha256:
`1f4cd6138edd51f6a53f088ee43038a800698c2f44cc5c5b4fe2a198e0b2f58f`

## Extract the art

Needs [uv](https://docs.astral.sh/uv/), or Python 3.11 or later. Put `MONKEY.RSC` into `orig/`, then:

```sh
tools/extract_assets                          # Linux, macOS
uv run --script tools/extract_assets          # Windows
```

This writes the `assets/` folder. `--rsc PATH` names another file, and `--force` replaces an existing folder,
including any edits you made in it.

## Build

You need CMake 3.16 or later and a C compiler. An installed SDL3 is used if there is one; otherwise CMake downloads
and builds it, which also needs git.

```sh
cmake -S . -B build
cmake --build build --config Release
```

| system | state |
|---|---|
| Linux, including WSL | built and tested |
| Windows | supported, with Visual Studio 2022 and its CMake; run the commands in a Developer PowerShell |
| macOS | should work, but nobody has tested it |

Build in a separate folder for each system: a `build/` made under WSL cannot be reused by Windows.

## Look at the levels

```sh
build/superkof_view              # Visual Studio: build\Release\superkof_view.exe
build/superkof_view 5            # start at level 5
build/superkof_view --assets DIR
```

Left and Right scroll, Up and Down change level, Esc quits. The program looks for `assets/` in the current folder,
then beside itself and up to two folders above itself, so it finds the project's `assets/` from `build\Release` too.

## Edit the art

Edit any PNG in `assets/` and restart. Any kind of PNG will load, under these rules:

- Pixels are fully opaque or fully transparent, nothing in between.
- All images together use at most 255 different colours, the original 16 included.
- `manifest.jsn` says where each frame is in its sheet (`x`, `y`, `w`, `h`). `cols` and `rows` are the size used for
  collisions, so larger art does not change the game. `dx` and `dy` shift where a frame is drawn, in pixels.
- Levels are text: 10 rows of hexadecimal tile numbers. Tile n is row n of the level's tile set image.

If something is wrong, the program names the file and the problem.

## Tests

```sh
make test         # everything; tests that need MONKEY.RSC skip without it
make test-asan    # the C tests under sanitizers
make dos-check    # compile the shared code with Open Watcom for 32-bit DOS
```

`local.mk`, which git ignores, can set `SUPERKOF_RSC` (the path of `MONKEY.RSC`), `WATCOM` (the Open Watcom folder)
and `SUPERKOF_RE` (the `superkof-re` folder, by default beside this one).

The trace tests compare the C game with the original, update by update. `tools/pascal_trace` plays a key script from
`tests/traces/` on a copy of the Pascal game in DOSBox-X, and `tools/trace_compare` reports the first difference. They
skip without `superkof-re` and its toolchain.

## Third-party code

`third_party/stb` (stb_image, public domain or MIT) and `third_party/cjson` (cJSON, MIT).
