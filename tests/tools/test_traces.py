"""The trace tools, and the C game compared with the original Pascal, update by update."""
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import trace_format as tf  # noqa: E402
from built import program  # noqa: E402

TRACES = ROOT / "tests" / "traces"


def run_tool(name, *args, timeout=400):
    return subprocess.run([sys.executable, str(ROOT / "tools" / name), *map(str, args)], capture_output=True,
                          text=True, timeout=timeout)


def write_trace(folder, records, pages=b""):
    folder.mkdir()
    (folder / "STATE.BIN").write_bytes(b"".join(records))
    (folder / "PIX.BIN").write_bytes(pages)
    return folder


def record(**values):
    data = bytearray(tf.RECORD_SIZE)
    fields = {f.name: f for f in tf.fields()}
    for name, value in values.items():
        f = fields[name]
        data[f.offset:f.offset + f.size] = value.to_bytes(f.size, "little", signed=f.signed)
    return bytes(data)


def test_fields_cover_the_record():
    covered = sorted((f.offset, f.size) for f in tf.fields())
    at = 0
    for offset, size in covered:
        assert offset == at, f"gap or overlap at {at}"
        at += size
    assert at == tf.RECORD_SIZE == 529


def test_compare_reports_first_difference(tmp_path):
    same = [record()] * 6
    ref = write_trace(tmp_path / "ref", [*same, record(**{"objects[3].x": -5}), record(level=2)])
    ours = write_trace(tmp_path / "ours", [*same, record(**{"objects[3].x": 4}), record(level=3)])
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 1
    assert "update 7" in result.stdout and "objects[3].x" in result.stdout
    assert "-5" in result.stdout and "  level:" not in result.stdout


def test_compare_ignores_unused_fields(tmp_path):
    ignored = {f.name: 1 for f in tf.fields() if not f.compared}
    assert "block_count" in ignored
    ref = write_trace(tmp_path / "ref", [record(**ignored)])
    ours = write_trace(tmp_path / "ours", [record()])
    assert run_tool("trace_compare", ref, ours).returncode == 0


def test_compare_notices_length(tmp_path):
    ref = write_trace(tmp_path / "ref", [record()] * 3)
    ours = write_trace(tmp_path / "ours", [record()] * 2)
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 1 and "3" in result.stdout and "2" in result.stdout


def test_compare_notices_pixels(tmp_path):
    planes = bytearray(32000)
    planes[8000 * 2 + 40 + 1] = 0x80  # colour 4 at x 8, y 1
    page = bytearray(64000)
    page[320 + 8] = 4
    ref = write_trace(tmp_path / "ref", [record()], bytes(planes))
    assert run_tool("trace_compare", ref, write_trace(tmp_path / "good", [record()], bytes(page))).returncode == 0
    page[320 + 9] = 4
    result = run_tool("trace_compare", ref, write_trace(tmp_path / "bad", [record()], bytes(page)))
    assert result.returncode == 1 and "page 1" in result.stdout and "x 9" in result.stdout and "y 1" in result.stdout


def test_planar_pages_decode(tmp_path):
    planes = bytearray(32000)
    for plane in (0, 2, 3):
        planes[plane * 8000] = 0x80
    (tmp_path / "PIX.BIN").write_bytes(planes)
    (page,) = tf.pages(tmp_path / "PIX.BIN", planar=True)
    assert len(page) == 64000 and page[0] == 13 and page[1] == 0


def reference(script, out, *options):
    score = script.with_suffix(".score")
    if score.exists():
        options = (*options, "--score", score)
    result = run_tool("pascal_trace", script, "--out", out, *options)
    if result.returncode == 3:
        pytest.skip(result.stderr.strip())
    assert result.returncode == 0, result.stderr
    return out


def test_reference_is_deterministic(tmp_path):
    one = reference(TRACES / "lobby.txt", tmp_path / "one", "--no-cache")
    two = reference(TRACES / "lobby.txt", tmp_path / "two", "--no-cache")
    for name in ("STATE.BIN", "PIX.BIN"):
        assert (one / name).read_bytes() == (two / name).read_bytes()
    records = tf.records(one / "STATE.BIN")
    level = next(f for f in tf.fields() if f.name == "level")
    assert len(records) == 221
    assert level.read(records[-1]) == 2


@pytest.mark.parametrize("script", sorted(TRACES.glob("*.txt")), ids=lambda p: p.stem)
def test_trace_matches(script, assets, tmp_path):
    ref = reference(script, tmp_path / "ref")
    ours = tmp_path / "ours"
    play(script, assets, ours)
    compared = run_tool("trace_compare", ref, ours)
    assert compared.returncode == 0, compared.stdout + compared.stderr
    if (ref / "SCORE.DAT").exists():
        assert (ours / "SCORE.DAT").read_bytes() == (ref / "SCORE.DAT").read_bytes()


def play(script, assets, out, *options):
    out.mkdir()
    if script.with_suffix(".score").exists():
        shutil.copyfile(script.with_suffix(".score"), out / "SCORE.DAT")
    result = subprocess.run([str(program("trace_main")), *options, str(script), str(assets), str(out)],
                            capture_output=True, text=True, timeout=120)
    assert result.returncode == 0, result.stderr


def same_output(one, two):
    for name in ("STATE.BIN", "PIX.BIN", "SCORE.DAT"):
        assert (one / name).exists() == (two / name).exists()
        assert not (one / name).exists() or (one / name).read_bytes() == (two / name).read_bytes(), name


@pytest.mark.parametrize("script", sorted(TRACES.glob("*.txt")), ids=lambda p: p.stem)
def test_smooth_motion_changes_nothing(script, assets, tmp_path):
    play(script, assets, tmp_path / "classic")
    play(script, assets, tmp_path / "smooth", "--smooth")
    same_output(tmp_path / "classic", tmp_path / "smooth")


@pytest.mark.parametrize("script", sorted(TRACES.glob("*.txt")), ids=lambda p: p.stem)
def test_improved_game_survives(script, assets, tmp_path):
    play(script, assets, tmp_path / "improved", "--quick")


@pytest.mark.parametrize("seed", ["1", "2", "3"])
@pytest.mark.parametrize("script", sorted(TRACES.glob("*.txt")), ids=lambda p: p.stem)
def test_switching_survives(script, seed, assets, tmp_path):
    play(script, assets, tmp_path / "switched", "--switch", seed)


@pytest.mark.parametrize("script", sorted(TRACES.glob("*.txt")), ids=lambda p: p.stem)
def test_original_after_switching(script, assets, tmp_path):
    play(script, assets, tmp_path / "original")
    play(script, assets, tmp_path / "switched", "--switch", "0")
    same_output(tmp_path / "original", tmp_path / "switched")


def test_damaged_score_file_starts_like_none(assets, tmp_path):
    for name in ("none", "damaged"):
        (tmp_path / name).mkdir()
    (tmp_path / "damaged" / "SCORE.DAT").write_bytes(b"\xff" * 88)
    for name in ("none", "damaged"):
        result = subprocess.run([str(program("trace_main")), str(TRACES / "title.txt"), str(assets), str(tmp_path / name)],
                                capture_output=True, text=True, timeout=120)
        assert result.returncode == 0, result.stderr
    for output in ("STATE.BIN", "PIX.BIN"):
        assert (tmp_path / "damaged" / output).read_bytes() == (tmp_path / "none" / output).read_bytes()
