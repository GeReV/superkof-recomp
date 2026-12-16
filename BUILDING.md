# Building Super Kof

## The art

The game's art comes from your own copy of the game: `MONKEY.RSC`, with this sha256:
`1f4cd6138edd51f6a53f088ee43038a800698c2f44cc5c5b4fe2a198e0b2f58f`

Put it into `orig/` and run, with [uv](https://docs.astral.sh/uv/) or Python 3.11 or later:

```sh
tools/extract_assets                          # Linux, macOS
uv run --script tools/extract_assets          # Windows
```

This writes `assets/`. `--rsc PATH` names another file; `--force` replaces an existing folder, edits included.

## Linux, Windows, macOS

You need CMake 3.16 or later and a C compiler. An installed SDL3 is used if there is one; otherwise CMake downloads
and builds it, which also needs git.

```sh
cmake -S . -B build
cmake --build build --config Release
```

| system | state |
|---|---|
| Linux, including WSL | built and tested |
| Windows | Visual Studio 2022 and its CMake; run the commands in a Developer PowerShell |
| macOS | should work, but nobody has tested it |

Use a separate build folder for each system: a `build/` made under WSL does not work for Windows.

## DOS

With [Open Watcom 2](https://github.com/open-watcom/open-watcom-v2) on Linux and GNU make:

```sh
make dos-dist WATCOM=/path/to/open-watcom     # superkof.exe and the art, in build/superkof-dos
```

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
