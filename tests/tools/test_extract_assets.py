import json
import os
import re
from functools import lru_cache

import pytest

import rsc_reference as ref
from conftest import run_extractor
from png_read import read_header, read_rgba

EGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0),
       (170, 170, 170), (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85),
       (255, 85, 255), (255, 255, 85), (255, 255, 255)]


def rgba(colours):
    return [[(0, 0, 0, 0) if c == ref.TRANSPARENT else (*EGA[c], 255) for c in row] for row in colours]


@lru_cache(maxsize=None)
def sheet(path):
    return read_rgba(path)


def crop(path, x, y, w, h):
    return [row[x:x + w] for row in sheet(path)[y:y + h]]


def frame_pixels(path, frame):
    return crop(path, frame["x"], frame["y"], frame["w"], frame["h"])


@pytest.fixture(scope="session")
def manifest(assets):
    return json.loads((assets / "manifest.jsn").read_text())


def test_every_sprite_frame_matches_reference(assets, manifest):
    assert manifest["version"] == 1
    assert len(manifest["sprites"]) == 44
    for number, sprite in enumerate(manifest["sprites"]):
        assert sprite["file"] == f"sprites/spr{number:02d}.png"
        assert len(sprite["frames"]) == ref.sprite_frame_count(number)
        for index, frame in enumerate(sprite["frames"]):
            expected = ref.sprite_frame(number, index)
            assert frame_pixels(assets / sprite["file"], frame) == rgba(expected), (number, index)
            assert (frame["dx"], frame["dy"]) == (0, 0)
            assert (frame["cols"], frame["rows"]) == (len(expected[0]) // 8, len(expected))


def test_projectiles_and_digits_match_reference(assets, manifest):
    projectiles, digits = manifest["projectiles"], manifest["digits"]
    assert (len(projectiles["frames"]), len(digits["frames"])) == (6, 10)
    for index, frame in enumerate(projectiles["frames"]):
        expected = ref.projectile(index)
        assert frame_pixels(assets / projectiles["file"], frame) == rgba(expected)
    for index, frame in enumerate(digits["frames"]):
        assert frame_pixels(assets / digits["file"], frame) == rgba(ref.digit(index))


def test_every_tile_frame_matches_reference(assets, manifest):
    assert [len(s["tiles"]) for s in manifest["tile_sets"]] == [ref.tile_count(n) for n in range(1, 7)]
    assert len(manifest["tile_sets"][3]["tiles"]) == 85
    for number, tile_set in enumerate(manifest["tile_sets"], 1):
        assert tile_set["file"] == f"tiles/set{number}.png"
        for index, tile in enumerate(tile_set["tiles"]):
            assert (len(tile["frames"]), tile["attribute"]) == ref.tile_info(number, index)
            for k, at in enumerate(tile["frames"]):
                assert at == {"x": 16 * k, "y": 16 * index}
                pixels = crop(assets / tile_set["file"], at["x"], at["y"], 16, 16)
                assert pixels == rgba(ref.tile_frame(number, index, k)), (number, index, k)


def test_pictures_match_reference(assets, manifest):
    assert set(manifest["pictures"]) == {"help", "map", "title", "victory"}
    for name, file in manifest["pictures"].items():
        assert read_header(assets / file)[:2] == (192, 160)
        assert sheet(assets / file) == rgba(ref.picture(name)), name


def test_levels_match_reference(assets, manifest):
    assert manifest["levels"] == [f"levels/lev{n:02d}.txt" for n in range(1, 21)]
    for number, file in enumerate(manifest["levels"], 1):
        text = (assets / file).read_bytes().decode("ascii")
        assert "\r" not in text and text.endswith("\n")
        lines = text.splitlines()
        assert len(lines) == 10
        assert lines == [" ".join(f"{t:02x}" for t in row) for row in ref.level(number)]


def test_collision_sizes(manifest):
    def size(sprite, frame):
        f = manifest["sprites"][sprite]["frames"][frame]
        return f["cols"], f["rows"]

    assert size(1, 0) == (2, 19)
    assert size(26, 0) == (8, 62)


def test_pngs_are_rgba(assets):
    files = list(assets.rglob("*.png"))
    assert len(files) == 44 + 2 + 6 + 4
    for path in files:
        assert read_header(path)[2:] == (8, 6), path


def test_names_fit_dos_8_3(assets):
    for path in assets.rglob("*"):
        assert re.fullmatch(r"[a-z0-9]{1,8}(\.[a-z0-9]{1,3})?", path.name), path


def test_refuses_to_overwrite_unless_forced(rsc_path, tmp_path):
    out = tmp_path / "assets"
    assert run_extractor("--extract", rsc_path, "--assets", out).returncode == 0
    edited = out / "levels" / "lev01.txt"
    edited.write_text("my edit")

    refused = run_extractor("--extract", rsc_path, "--assets", out)
    assert refused.returncode == 1 and "--force" in refused.stderr
    assert edited.read_text() == "my edit"

    assert run_extractor("--extract", rsc_path, "--assets", out, "--force").returncode == 0
    assert edited.read_text() != "my edit"
    assert [p.name for p in tmp_path.iterdir()] == ["assets"]
    assert not (out / "superkof.tmp").exists()


def test_the_art_is_in_place_even_if_the_old_folder_cannot_all_go(rsc_path, tmp_path):
    out = tmp_path / "assets"
    assert run_extractor("--extract", rsc_path, "--assets", out).returncode == 0
    stuck = out / "mine"
    stuck.mkdir()
    (stuck / "keep.txt").write_text("stuck")
    stuck.chmod(0o500)
    try:
        if os.access(stuck, os.W_OK):
            pytest.skip("permissions do not stop this user")
        result = run_extractor("--extract", rsc_path, "--assets", out, "--force")
        assert result.returncode == 0, result.stderr
        assert (out / "manifest.jsn").is_file() and not (out / "mine").exists()
        # The next run clears what it can of the old folder, or says what to do about it.
        result = run_extractor("--extract", rsc_path, "--assets", out, "--force")
        assert result.returncode == 0 or "assets.old" in result.stderr
    finally:
        for folder in tmp_path.rglob("mine"):
            folder.chmod(0o700)


def test_leftovers_of_a_stopped_run_go(rsc_path, tmp_path):
    out = tmp_path / "assets"
    for name in ("assets.new", "assets.old"):
        (tmp_path / name).mkdir()
        (tmp_path / name / "superkof.tmp").write_text("")
        (tmp_path / name / "junk").write_text("junk")
    assert run_extractor("--extract", rsc_path, "--assets", out).returncode == 0
    assert sorted(p.name for p in tmp_path.iterdir()) == ["assets"]
    assert not (out / "superkof.tmp").exists()


def test_a_trailing_slash_names_the_same_folder(rsc_path, tmp_path):
    result = run_extractor("--extract", rsc_path, "--assets", f"{tmp_path / 'assets'}{os.sep}")
    assert result.returncode == 0, result.stderr
    assert sorted(p.name for p in tmp_path.iterdir()) == ["assets"]


def test_force_never_replaces_a_folder_that_is_not_assets(rsc_path, tmp_path):
    out = tmp_path / "documents"
    out.mkdir()
    (out / "letter.txt").write_text("keep me")
    result = run_extractor("--extract", rsc_path, "--assets", out, "--force")
    assert result.returncode == 1 and "manifest.jsn" in result.stderr
    assert (out / "letter.txt").read_text() == "keep me"


def test_rejects_wrong_file(tmp_path):
    wrong = tmp_path / "wrong.rsc"
    wrong.write_bytes(b"0123456789")
    result = run_extractor("--extract", wrong, "--assets", tmp_path / "assets")
    assert result.returncode == 1 and "sha256" in result.stderr
    assert not (tmp_path / "assets").exists()


def test_missing_file(tmp_path):
    missing = tmp_path / "nowhere.rsc"
    result = run_extractor("--extract", missing, "--assets", tmp_path / "assets")
    assert result.returncode == 1 and str(missing) in result.stderr
