# Super Kof in C

A reimplementation in C of **Super Kof** (Hebrew for "Super Monkey"), a 1991 MS-DOS action game by Udi and Yuval
Aharoni, published by BUG Multisystem Ltd. It follows the byte-exact Pascal reconstruction of the game,
[superkof-decomp](https://github.com/GeReV/superkof-decomp), and runs on Linux, Windows, macOS and 32-bit DOS.

![Intro screen](.github/screenshot.png)

The whole game can be played, with the PC speaker's tunes and effects, and it behaves like the original update by
update. The few deliberate differences are in [docs/DEVIATIONS.md](docs/DEVIATIONS.md).

No game files are included: the art comes from your own copy of the game. [BUILDING.md](BUILDING.md) says how to
build and test.

## Play

Put `MONKEY.RSC` from your copy of the game beside the program, or in an `orig/` folder there. The first time the game
starts it extracts the art into `assets/` beside it, where you can edit it. It accepts only the original file, with
sha256 `1f4cd6138edd51f6a53f088ee43038a800698c2f44cc5c5b4fe2a198e0b2f58f`.

```sh
build/superkof                   # Visual Studio: build\Release\superkof.exe
build/superkof --original        # start in the original mode
build/superkof --fps 144         # pictures a second of smooth motion, 10 to 500; 30 unless given
build/superkof --assets DIR      # by default assets/ here, beside the program, or up to two folders above it
build/superkof --extract [RSC]   # extract the art again, then end; --force replaces an assets folder, edits and all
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

The original mode plays and looks as in 1991: everything moves about 9 times a second, in steps of 8 pixels. The
improved mode, which the game starts in, moves the player in steps of 2 pixels, 36 times a second, and slides
everything smoothly towards its next place. Close calls can turn out differently than in the original.

For even motion, pick an `--fps` that divides your display's rate: 30 or 60 on a 60 Hz display, 72 or 75 on 144 or
75 Hz.

After a high score, the letter keys type your name in Hebrew, as on an Israeli keyboard. High scores are kept in
`score.dat` in the folder you start the game from, in the original's format.

## Play on DOS

It needs a 386, VGA and 4 MB of memory. The original mode runs at full speed on a 33 MHz 386, the improved one on a
66 MHz 486; on slower PCs press F9 or start with `--original`. It has been tried only in DOSBox-X, not on a real PC.

Copy `build/superkof-dos` to a folder such as `C:\superkof-dos`, put `MONKEY.RSC` into it, and type in DOSBox or
DOSBox-X:

```
mount c C:\superkof-dos
c:
superkof
```

- The first start extracts the art: about 40 seconds on a 386, 15 on a 486.
- If it plays slowly or the sound stutters, raise the speed first: `cycles 60000` in DOSBox,
  `config -set cycles=60000` in DOSBox-X.
- DOS/32A error 0001 or 0007 means DOSBox-X is set up as an 8086 or 286. Set `cputype = auto` in `dosbox-x.conf` (also
  the one beside `dosbox-x.exe`) and restart DOSBox-X.

## Look at the levels

```sh
build/superkof_view              # Visual Studio: build\Release\superkof_view.exe
build/superkof_view 5            # start at level 5
```

Left and Right scroll, Up and Down change level, Esc quits.

## Edit the art

Edit any PNG in `assets/` and restart the game. Any kind of PNG loads, under these rules:

- Pixels are fully opaque or fully transparent.
- Sprites keep their number of frames and tile sets their number of tiles: the animations time the game.
- All images together use at most 255 colours, the original 16 included.
- `manifest.jsn` places each frame in its sheet (`x`, `y`, `w`, `h`) and can shift where it is drawn (`dx`, `dy`).
  `cols` and `rows` are the size used for collisions, so larger art does not change the game.
- Levels are text: 10 rows of hexadecimal tile numbers, where tile n is row n of the level's tile set.

If something is wrong, the game names the file and the problem.

## License

The code is under the MIT license, in [LICENSE](LICENSE). It does not cover the original game, its art or its music.

`third_party/stb` (stb_image, public domain or MIT) and `third_party/cjson` (cJSON, MIT). The DOS program contains
the extender DOS/32A, Copyright (C) 1996-2006 by Narech K., which comes with Open Watcom.
