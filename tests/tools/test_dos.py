"""What was built for DOS, run in DOSBox-X. `make dos-test` runs this; other test runs skip it."""
import json
import os
import shutil
import sys
import time
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import dosbox  # noqa: E402
from png_read import read_rgba  # noqa: E402
from test_traces import TRACES, play, same_output  # noqa: E402

BUILT = Path(os.environ.get("SUPERKOF_DOS") or "")
SOME = ["boss20", "doors", "help", "level02", "scores", "title"]
SCRIPTS = sorted(p.stem for p in TRACES.glob("*.txt")) if os.environ.get("SUPERKOF_ALL_DOS") else SOME

pytestmark = [
    pytest.mark.skipif("SUPERKOF_DOS" not in os.environ, reason="run it with `make dos-test`"),
    pytest.mark.skipif(not dosbox.DOSBOX.exists(), reason="DOSBox-X not found (set DOSBOX_X)"),
]


def drive(folder, *programs, assets=None):
    """A folder with these programs, to be drive C."""
    folder.mkdir()
    for name in programs:
        shutil.copyfile(BUILT / name, folder / name)
    if assets is not None:
        shutil.copytree(assets, folder / "assets")
    return folder


@pytest.mark.parametrize("script, options", [*((script, ()) for script in SCRIPTS), ("board", ("--quick",)),
                                             ("level02", ("--quick",)), ("title", ("--quick",))])
def test_plays_the_same_under_dos(script, options, assets, tmp_path):
    play(TRACES / f"{script}.txt", assets, tmp_path / "native", *options)
    c = drive(tmp_path / "c", "trace.exe", assets=assets)
    (c / "OUT").mkdir()
    shutil.copyfile(TRACES / f"{script}.txt", c / "SCRIPT.TXT")
    if (TRACES / f"{script}.score").exists():
        shutil.copyfile(TRACES / f"{script}.score", c / "OUT" / "SCORE.DAT")
    assert dosbox.run(c, " ".join(["TRACE.EXE", *options, "SCRIPT.TXT assets OUT"])) == ""
    assert (c / "OUT" / "STATE.BIN").stat().st_size > 0
    same_output(tmp_path / "native", c / "OUT")


def all_ok(output, count):
    lines = output.splitlines()
    assert [line for line in lines if not line.startswith("ok ")] == []
    assert len(lines) == count


@pytest.mark.parametrize("cycles", [8000, 60000])
def test_host_on_the_hardware(tmp_path, cycles):
    all_ok(dosbox.run(drive(tmp_path / "c", "testhost.exe"), "TESTHOST.EXE", cycles=cycles, seconds=60), 35)


def test_host_takes_typed_keys(tmp_path):
    c = drive(tmp_path / "c", "testhost.exe")
    output = dosbox.run(c, "TESTHOST.EXE keys", cycles=25000, seconds=60, keys="-w 2 -p 0.3 right space enter a")
    assert output == "+77 -77 +57 -57 +28 -28 +30 -30"


@pytest.mark.parametrize("how", ["return", "abort", "assert", "error"])
def test_host_cleans_up(tmp_path, how):
    c = drive(tmp_path / "c", "testhost.exe")
    output = dosbox.run(c, "TESTHOST.EXE save", f"TESTHOST.EXE leave {how}", "TESTHOST.EXE check", cycles=25000,
                        seconds=60)
    all_ok(output, 4)


def down(key):
    return f"xE0 x{key}" if key in ("48", "4B", "4D", "50") else f"x{key}"


def up(key):
    return down(key).replace(f"x{key}", f"x{int(key, 16) | 128:02X}")


SPACE, RIGHT, UP, CTRL, Q, F6, F8, F9 = "39", "4D", "48", "1D", "10", "40", "42", "43"
START = f"90 {down(SPACE)} {up(SPACE)} 60"  # from the title to the lobby
QUIT = f"{down(CTRL)} {down(Q)} {up(Q)} {up(CTRL)}"  # in the lobby


def play_typed(folder, *commands, typed, **options):
    """Runs commands while typer.exe types: its numbers are waits in ticks."""
    (folder / "KEYS.TXT").write_text(typed)
    return dosbox.run(folder, "TYPER.EXE", "TESTHOST.EXE save", *commands, "C:\\TESTHOST.EXE check",
                      "C:\\TESTHOST.EXE screen", **options)


def joined(output):
    """Without the line breaks at the screen's edge."""
    return "".join(line.ljust(80) if len(line) < 80 else line for line in output.splitlines())


@pytest.fixture(scope="module")
def game(assets, tmp_path_factory):
    """A folder with the game, to be drive C."""
    return drive(tmp_path_factory.mktemp("game") / "c", "superkof.exe", "testhost.exe", "typer.exe", assets=assets)


@pytest.mark.parametrize("mode", ["", "--original"])
def test_plays_and_quits(game, mode):
    taps = " ".join(f"{down(key)} {up(key)} 9" for key in (F9, F9, F6, F8))
    typed = (f"{START} {down(RIGHT)} 10 {down(UP)} 10 {up(UP)} {up(RIGHT)} 9 {taps} "
             f"{down(RIGHT)} {down(SPACE)} 20 {QUIT}")
    output = play_typed(game, f"SUPERKOF.EXE {mode}", "IF ERRORLEVEL 1 ECHO failed", typed=typed, cycles=60000,
                        seconds=60)
    loading, *lines = output.splitlines()
    assert loading == "Super Kof is loading..."
    all_ok("\n".join(lines[:4]), 4)
    assert "failed" not in output and "superkof:" not in output


def test_a_slow_pc_stays_playable(game):
    """The improved game is too much for a 386. It has to go on taking keys, and to end."""
    typed = (f"300 {down(SPACE)} {up(SPACE)} 90 {down(RIGHT)} 10 {down(UP)} 10 {up(UP)} {up(RIGHT)} 20 "
             f"{down(SPACE)} 20 {up(SPACE)} {QUIT}")
    output = play_typed(game, "SUPERKOF.EXE", "IF ERRORLEVEL 1 ECHO failed", typed=typed, cycles=8000, seconds=60)
    all_ok("\n".join(output.splitlines()[1:5]), 4)
    assert "failed" not in output


def test_starts_from_another_folder(game):
    (game / "OTHER").mkdir(exist_ok=True)
    output = play_typed(game, "CD OTHER", "..\\SUPERKOF.EXE", "CD \\", typed=f"{START} {QUIT}", cycles=60000, seconds=60)
    all_ok("\n".join(output.splitlines()[1:5]), 4)
    assert "superkof:" not in output


@pytest.mark.parametrize("arguments, settings, message", [
    ("--fps x", (), "usage: superkof"),
    ("--assets NOWHERE", (), "NOWHERE"),
    ("", ("machine=ega",), "needs a VGA display"),
])
def test_says_what_is_wrong(game, arguments, settings, message):
    output = play_typed(game, f"SUPERKOF.EXE {arguments}", "IF NOT ERRORLEVEL 1 ECHO no error code", typed="1",
                        cycles=60000, seconds=60, settings=settings)
    assert message in output and "no error code" not in output


def test_says_that_the_art_is_missing(tmp_path):
    c = drive(tmp_path / "c", "superkof.exe", "testhost.exe", "typer.exe")
    output = play_typed(c, "SUPERKOF.EXE", typed="1", cycles=60000, seconds=60)
    assert "There is no assets folder" in joined(output) and "--assets DIR" in joined(output)


def files_by_name(folder):
    """{lower-case relative path: path}: DOS writes its names in capitals."""
    return {str(p.relative_to(folder)).lower(): p for p in folder.rglob("*") if p.is_file()}


def same_assets(made_by_dos, made_natively):
    dos, native = files_by_name(made_by_dos), files_by_name(made_natively)
    assert sorted(dos) == sorted(native)
    for name, path in native.items():
        if name.endswith(".png"):
            assert read_rgba(dos[name]) == read_rgba(path), name
        elif name.endswith(".jsn"):
            assert json.loads(dos[name].read_text()) == json.loads(path.read_text()), name
        else:
            assert dos[name].read_bytes() == path.read_bytes(), name


def test_extracts_on_a_386(tmp_path, rsc_path, assets):
    c = drive(tmp_path / "c", "superkof.exe")
    shutil.copyfile(rsc_path, c / "MONKEY.RSC")
    started = time.monotonic()
    output = dosbox.run(c, "SUPERKOF.EXE --extract", "IF ERRORLEVEL 1 ECHO failed", cycles=8000, seconds=180)
    print(f"extraction at 8000 cycles took {time.monotonic() - started:.1f} s")
    assert "failed" not in output and "wrote" in output
    same_assets(next(p for p in c.iterdir() if p.name.lower() == "assets"), assets)


def test_extracts_when_the_art_is_missing(tmp_path, rsc_path):
    c = drive(tmp_path / "c", "superkof.exe", "testhost.exe", "typer.exe")
    shutil.copyfile(rsc_path, c / "MONKEY.RSC")
    # Keys typed while it extracts are lost, as all keys from before the game: start typing after it.
    output = play_typed(c, "SUPERKOF.EXE", typed=f"150 {START} {QUIT}", cycles=60000, seconds=90)
    assert "Extracting the art from MONKEY.RSC" in output
    all_ok("\n".join(output.splitlines()[2:6]), 4)
