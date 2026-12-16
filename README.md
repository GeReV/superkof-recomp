# Super Kof in C

A reimplementation in C of **Super Kof** (Hebrew for "Super Monkey"), a 1991 MS-DOS action game by Udi and Yuval
Aharoni, published by BUG Multisystem Ltd. It follows the byte-exact Pascal reconstruction in the `superkof-re`
project, and is meant to run on Linux, Windows, macOS and 32-bit DOS.

**Status:** the whole game can be played, with the tunes and effects of the PC's speaker. It behaves like the original,
update by update; the few deliberate differences are in `docs/DEVIATIONS.md`. See
`docs/superpowers/specs/` for the design and `docs/superpowers/plans/` for the plans.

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

### For DOS

With [Open Watcom 2](https://github.com/open-watcom/open-watcom-v2) on Linux and GNU make; `WATCOM` names its folder:

```sh
make dos-dist WATCOM=/path/to/open-watcom     # superkof.exe and the art, in build/superkof-dos
```

It needs a 386, VGA and 4 MB of memory. The original game runs at full speed on a fast 386 (33 MHz), the improved one on
a fast 486 (66 MHz); on slower PCs start it with `--original` or press F9. Loading takes 6 and 2 seconds there. All
this was only tried in DOSBox-X, at speeds like those PCs', never on a real one.

To play in DOSBox or DOSBox-X, on Windows or elsewhere, copy `build/superkof-dos` to a folder such as
`C:\superkof-dos`, and type in DOSBox:

```
mount c C:\superkof-dos
c:
superkof
```

If it plays slowly, or the sound stutters, set another speed before starting it: `cycles 60000` in DOSBox,
`config -set cycles=60000` in DOSBox-X.

DOS/32A errors 0001 or 0007 mean DOSBox-X is set up as an 8086 or 286; set `cputype = auto` in `dosbox-x.conf`
(DOSBox-X reads the one beside `dosbox-x.exe` too) and start it again: changing it while DOSBox-X runs is not enough.

## Play

```sh
build/superkof                   # Visual Studio: build\Release\superkof.exe
build/superkof --original        # start in the original mode
build/superkof --fps 144         # pictures a second of smooth motion, 10 to 500; 30 unless given
build/superkof --assets DIR
```

| key | effect |
|---|---|
| Left, Right | walk |
| Up | jump; hold it to jump higher |
| Down | go through a door |
| Space | shoot sideways (needs the fireball) |
| 5 on the number pad | shoot upwards (needs the fireball) |
| M | hurt every enemy in the level (needs the scroll) |
| F1 | help |
| Ctrl+P | pause until the next key |
| Ctrl+S | sound on and off |
| F9 | switch between the original and the improved game |
| F6 | improved game: 30 or 60 pictures a second |
| F8 | improved game: smooth motion on and off |
| Ctrl+Q | back to the lobby, which ends the game; in the lobby: leave the program |

The game has two modes, and F9 switches between them at any moment. The original one plays and looks as in 1991, where
everything moves about 9 times a second in steps of 8 pixels. The improved one, which it starts with, adds:

- Fast movement: the player walks, jumps and falls in steps of 2 pixels, 36 times a second. Everything else keeps its
  pace. Close calls can turn out differently than in the original.
- Smooth motion: everything slides towards its next place. It changes only the picture, in the levels and
  in the title's scenes.

`--fps` changes how often smooth motion draws, not the speed of the game. A rate that does not divide your display's
evenly, like 45 on a 60 Hz display, looks a little uneven. So do 30 and 60 on a 75 or 144 Hz display: try 75 or
72 there. One above the display's rate may show tearing.

On DOS the tunes click between notes in both modes: the PC's speaker cannot fade.

Ctrl+S turns the sound off, and on again. Without a sound device the game runs silent, and says so in the terminal.

After a high score, the letter keys type your name in Hebrew, as on an Israeli keyboard. High scores are kept in
`score.dat` in the folder you start the game from. The file has the original's format.

The program looks for `assets/` in the current folder, then beside itself and up to two folders above itself, so it
finds the project's `assets/` from `build\Release` too.

## Look at the levels

```sh
build/superkof_view              # Visual Studio: build\Release\superkof_view.exe
build/superkof_view 5            # start at level 5
build/superkof_view --assets DIR
```

Left and Right scroll, Up and Down change level, Esc quits.

## Edit the art

Edit any PNG in `assets/` and restart. Any kind of PNG will load, under these rules:

- Pixels are fully opaque or fully transparent, nothing in between.
- Every sprite keeps its number of frames, and every tile set its number of tiles: the animations time the game.
- All images together use at most 255 different colours, the original 16 included.
- `manifest.jsn` says where each frame is in its sheet (`x`, `y`, `w`, `h`). `cols` and `rows` are the size used for
  collisions, so larger art does not change the game. `dx` and `dy` shift where a frame is drawn, in pixels.
- Levels are text: 10 rows of hexadecimal tile numbers. Tile n is row n of the level's tile set image.

If something is wrong, the program names the file and the problem.

## Tests

```sh
make test         # everything; tests that need MONKEY.RSC skip without it
make test-asan    # the C tests and the key scripts under sanitizers
make dos-check    # compile everything for DOS with Open Watcom
make dos-test     # run the DOS programs in DOSBox-X; all key scripts with SUPERKOF_ALL_DOS=1
```

`local.mk`, which git ignores, can set `SUPERKOF_RSC` (the path of `MONKEY.RSC`), `WATCOM` (the Open Watcom folder)
and `SUPERKOF_RE` (the `superkof-re` folder, by default beside this one).

The trace tests compare the C game with the original, update by update. `tools/pascal_trace` plays a key script from
`tests/traces/` on a copy of the Pascal game in DOSBox-X, and `tools/trace_compare` reports the first difference. They
skip without `superkof-re` and its toolchain.

## Third-party code

`third_party/stb` (stb_image, public domain or MIT) and `third_party/cjson` (cJSON, MIT). The DOS program
contains the extender DOS/32A, Copyright (C) 1996-2006 by Narech K., which comes with Open Watcom.
