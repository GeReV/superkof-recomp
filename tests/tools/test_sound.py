"""The tunes are the original's, and the WAV files to listen to are sound."""
import os
import re
import subprocess
import wave
from pathlib import Path

import pytest

import built

RE = Path(os.environ.get("SUPERKOF_DECOMP") or Path(__file__).resolve().parents[3] / "superkof-decomp")
TUNES = {"title": "snd_TuneTitle", "scores": "snd_TuneHighScore", "victory": "snd_TuneVictory"}
EFFECTS = ["shot", "land", "hit", "stomp", "dying", "locked", "life"]


def sound_tool(*args):
    return subprocess.run([str(built.program("sound_tool")), *map(str, args)], capture_output=True, text=True,
                          timeout=60)


def notes():
    tunes = {name: [] for name in TUNES}
    for line in sound_tool("--notes").stdout.splitlines():
        name, index, ticks, divisor = line.split()
        assert int(index) == len(tunes[name])
        tunes[name].append((int(ticks), int(divisor)))
    return tunes


def test_tunes_match_the_pascal():
    source = RE / "src" / "MONKEY.INC"
    if not source.exists():
        pytest.skip(f"{source} not found (set SUPERKOF_DECOMP)")
    text = source.read_bytes().decode("cp437")
    ours = notes()
    for name, pascal_name in TUNES.items():
        count, table = re.search(rf"{pascal_name}: array\[1\.\.(\d+)\] of TuneNote = \((.*?)\);", text, re.S).groups()
        theirs = [(int(t), int(d)) for t, d in re.findall(r"\(Ticks: (\d+); Divisor: (\d+)\)", table + ")")]
        assert len(theirs) == int(count)
        assert ours[name] == theirs


def test_waves(tmp_path):
    result = sound_tool(tmp_path)
    assert result.returncode == 0, result.stderr
    assert {p.stem for p in tmp_path.iterdir()} == {*TUNES, *(f"{name}2" for name in TUNES), *EFFECTS, "effects"}
    lengths = {}
    for path in tmp_path.iterdir():
        with wave.open(str(path)) as sound:
            assert (sound.getnchannels(), sound.getsampwidth(), sound.getframerate()) == (1, 2, 48000)
            lengths[path.stem] = sound.getnframes() / 48000
            assert any(sound.readframes(sound.getnframes()))
    for name, tune in notes().items():
        assert lengths[name] == lengths[f"{name}2"] == pytest.approx(sum(ticks for ticks, _ in tune) * 65536 / 1193182, abs=0.001)
    assert lengths["life"] == pytest.approx(0.3, abs=0.001)


@pytest.mark.parametrize("arguments", [[], ["--what"], ["out", "0"], ["out", "x"], ["out", "10", "more"]])
def test_usage(arguments):
    assert sound_tool(*arguments).returncode == 2


def test_folder_that_does_not_exist(tmp_path):
    result = sound_tool(tmp_path / "missing")
    assert result.returncode == 1
    assert "cannot write" in result.stderr
