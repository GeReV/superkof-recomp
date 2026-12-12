"""The whole C path (extractor, loader, renderer) against an independent decode of MONKEY.RSC."""
import os
import subprocess
from pathlib import Path

import pytest

import rsc_reference as ref

BUILD = Path(os.environ.get("SUPERKOF_BUILD") or ref.ROOT / "build")


def dump(assets, *args):
    tool = next((p for p in (BUILD / "dump_tool", BUILD / "dump_tool.exe", BUILD / "Debug" / "dump_tool.exe",
                             BUILD / "Release" / "dump_tool.exe") if p.exists()), None)
    assert tool is not None, f"dump_tool not found in {BUILD}; build the project first"
    result = subprocess.run([str(tool), str(assets), *map(str, args)], capture_output=True, timeout=60)
    assert result.returncode == 0, result.stderr.decode()
    header, _, body = result.stdout.partition(b"\n")
    width, height = map(int, header.split())
    assert len(body) == width * height
    return [list(body[y * width:(y + 1) * width]) for y in range(height)]


def test_loaded_sprites_match_rsc(assets):
    for sprite in range(44):
        for frame in range(ref.sprite_frame_count(sprite)):
            assert dump(assets, "image", "sprite", sprite, frame) == ref.sprite_frame(sprite, frame), (sprite, frame)


def test_loaded_small_images_and_pictures_match_rsc(assets):
    for number in range(6):
        assert dump(assets, "image", "projectile", number, 0) == ref.projectile(number)
    for number in range(10):
        assert dump(assets, "image", "digit", number, 0) == ref.digit(number)
    for number, name in enumerate(("help", "map", "title", "victory")):
        assert dump(assets, "image", "picture", number, 0) == ref.picture(name), name


def test_loaded_tiles_match_rsc(assets):
    for tile_set in range(1, 7):
        for tile in range(ref.tile_count(tile_set)):
            for frame in range(ref.tile_info(tile_set, tile)[0]):
                assert dump(assets, "image", f"tile{tile_set}", tile, frame) == ref.tile_frame(tile_set, tile, frame)


def expected_playfield(number, scroll, counter):
    """Row by row from the map, without any of the renderer's shortcuts."""
    level, tile_set = ref.level(number), ref.LEVEL_TILE_SETS[number - 1] + 1
    tiles = {}
    for t in {t for row in level for t in row}:
        tiles[t] = ref.tile_frame(tile_set, t, counter % ref.tile_info(tile_set, t)[0])
    return [[tiles[level[y // 16][(scroll * 8 + x) // 16]][y % 16][(scroll * 8 + x) % 16] for x in range(192)]
            for y in range(160)]


@pytest.mark.parametrize("number", range(1, 21))
def test_level_matches_rsc(assets, number):
    last = (len(ref.level(number)[0]) - 12) * 2
    for scroll in sorted({0, min(1, last), last}):
        for counter in (0, 5):
            assert dump(assets, "level", number, scroll, counter) == expected_playfield(number, scroll, counter), \
                (scroll, counter)
