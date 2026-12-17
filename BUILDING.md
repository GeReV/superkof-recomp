# Building Super Kof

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
make dos-dist WATCOM=/path/to/open-watcom     # superkof.exe alone, in build/superkof-dos
```

## The art

The game extracts its art from `MONKEY.RSC` by itself (see the README). For the tests, and to extract it into the
project's `assets/` on purpose, put `MONKEY.RSC` into `orig/` and run `make assets`, which runs
`build/superkof --extract orig/MONKEY.RSC --assets assets`.

## Tests

The tests need [uv](https://docs.astral.sh/uv/), or Python 3.11 or later with pytest.

```sh
make test         # everything; tests that need MONKEY.RSC skip without it
make test-asan    # the C tests and the key scripts under sanitizers
make dos-check    # compile everything for DOS with Open Watcom
make dos-test     # run the DOS programs in DOSBox-X; all key scripts with SUPERKOF_ALL_DOS=1
```

`local.mk`, which git ignores, can set `SUPERKOF_RSC` (the path of `MONKEY.RSC`), `WATCOM` (the Open Watcom folder)
and `SUPERKOF_DECOMP` (a checkout of [superkof-decomp](https://github.com/GeReV/superkof-decomp), by default
`superkof-decomp` beside this one).

The trace tests compare the C game with the original, update by update. `tools/pascal_trace` plays a key script from
`tests/traces/` on a copy of the Pascal game in DOSBox-X, and `tools/trace_compare` reports the first difference. They
skip without `superkof-decomp` and its toolchain.

## Style

`.clang-format` sets the layout and `.clang-tidy` the checks. Both need clang 18 or later: other versions lay out a
few lines differently.

```sh
make format         # lay out every C file under src, tests and tools
make format-check   # fail if any file is not laid out
make lint           # clang-tidy over what the native build compiles; reports only
```

Hand-laid tables keep their layout between `/* clang-format off */` and `/* clang-format on */`. A warning that is wrong for
one line gets `/* NOLINT(check-name): reason */` on that line.

## Releases

GitHub Actions (`.github/workflows/build.yml`) builds and tests all four systems on every push to `main` and every
pull request, except when only the documentation changes. A pushed tag that starts with `v` also publishes the four
programs as a GitHub Release, once every build has passed. Versions are the year and month, with `.1`, `.2` for
another release in the same month:

```sh
git tag v2026.12
git push origin v2026.12
```
