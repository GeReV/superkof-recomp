"""rsc_reference: a second, independent decoder of MONKEY.RSC for the tests.

It shares no code with the extractor in src/extract, so a mistake there cannot hide here. Images are rows of EGA colour
numbers 0..15, with 255 for transparent.
"""
import os
from functools import lru_cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RSC_PATH = Path(os.environ.get("SUPERKOF_RSC") or "orig/MONKEY.RSC")
if not RSC_PATH.is_absolute():
    RSC_PATH = ROOT / RSC_PATH

TRANSPARENT = 255
TILE_SET_OFFSETS = [0x108E4, 0x12CC3, 0x14D1C, 0x15CC3, 0x16B7E, 0x188C9]
LEVEL_TILE_SETS = [3] + [0] * 3 + [1] * 4 + [2] * 4 + [4] * 4 + [5] * 4
PICTURE_OFFSETS = {"help": 0x1A630, "map": 0x1E230, "title": 0x21E30, "victory": 0x25A30}
MAP_OFFSETS = [0x29630, 0x29858, 0x29B34, 0x2A09A, 0x2A81C, 0x2AC92, 0x2B2E8, 0x2B93E, 0x2B9F4, 0x2BE74,
               0x2C416, 0x2C9AE, 0x2CAAA, 0x2D254, 0x2D9D6, 0x2DFE6, 0x2E100, 0x2E620, 0x2EC44, 0x2EF02]
RECOLOURED = {33: (7, (1, 1, 3, 4)), 34: (9, (2, 1, 3, 4)), 35: (10, (0, 2, 3, 4)), 36: (11, (0, 2, 3, 4)),
              37: (24, (2, 1, 3, 4)), 38: (7, (1, 3, 2, 2)), 39: (32, (1, 2, 3, 2)), 40: (17, (255, 2, 3, 4)),
              41: (1, (1, 2, 3, 2)), 42: (3, (2, 1, 3, 4)), 43: (3, (1, 2, 1, 4))}


@lru_cache(maxsize=None)
def rsc() -> bytes:
    return RSC_PATH.read_bytes()


def word(offset: int) -> int:
    return rsc()[offset] | rsc()[offset + 1] << 8


def pixel_bit(offset: int, width_bytes: int, x: int, y: int) -> int:
    return rsc()[offset + y * width_bytes + x // 8] >> (7 - x % 8) & 1


def decode(offset: int, width_bytes: int, rows: int, mask: int | None = None, select=(1, 2, 3, 4)):
    """Colour planes 1..4 start at `offset`; `select` names the source plane of each new plane (0 zeros, 255 ones)."""
    plane_size = width_bytes * rows
    image = []
    for y in range(rows):
        line = []
        for x in range(width_bytes * 8):
            if mask is not None and not pixel_bit(mask, width_bytes, x, y):
                line.append(TRANSPARENT)
                continue
            colour = 0
            for plane, source in enumerate(select):
                if source == 255:
                    bit = 1
                elif source == 0:
                    bit = 0
                else:
                    bit = pixel_bit(offset + (source - 1) * plane_size, width_bytes, x, y)
                colour |= bit << plane
            line.append(colour)
        image.append(line)
    return image


@lru_cache(maxsize=None)
def image_offsets() -> tuple[list[int], list[list[int]]]:
    """Offsets of the 6 projectile images and of every frame of the 33 stored sprites."""
    def skip(at: int) -> int:
        return at + 4 + word(at) * word(at + 2) * 5

    at, projectiles, sprites = 0x51B, [], []
    for _ in range(6):
        projectiles.append(at)
        at = skip(at)
    for _ in range(33):
        frames, count, at = [], rsc()[at], at + 1
        for _ in range(count):
            frames.append(at)
            at = skip(at)
        sprites.append(frames)
    return projectiles, sprites


def masked_image(at: int, select=(1, 2, 3, 4)):
    width_bytes, rows = word(at), word(at + 2)
    return decode(at + 4 + width_bytes * rows, width_bytes, rows, mask=at + 4, select=select)


def sprite_frame_count(sprite: int) -> int:
    return len(image_offsets()[1][RECOLOURED[sprite][0] if sprite in RECOLOURED else sprite])


def sprite_frame(sprite: int, frame: int):
    source, select = RECOLOURED.get(sprite, (sprite, (1, 2, 3, 4)))
    return masked_image(image_offsets()[1][source][frame], select)


@lru_cache(maxsize=None)
def tile_records(tile_set: int) -> list[tuple[int, int, int]]:
    """(offset of frame 0, frame count, attribute) of each stored tile; tile_set is 1-based."""
    at = TILE_SET_OFFSETS[tile_set - 1]
    count, at, records = rsc()[at], at + 1, []
    for _ in range(count):
        frames = rsc()[at]
        records.append((at + 1, frames, rsc()[at + 1 + 128 * frames]))
        at += 2 + 128 * frames
    return records


def tile_source(tile_set: int, tile: int) -> tuple[int, tuple[int, int, int, int]]:
    if tile_set == 4 and tile >= 0x39:
        return tile - 0x39 + 1, (1, 2, 1, 4)
    if tile_set == 4 and tile >= 0x1D:
        return tile - 0x1D + 1, (3, 2, 1, 4)
    return tile, (1, 2, 3, 4)


def tile_count(tile_set: int) -> int:
    return 85 if tile_set == 4 else len(tile_records(tile_set))


def tile_info(tile_set: int, tile: int) -> tuple[int, int]:
    """(frame count, attribute)"""
    return tile_records(tile_set)[tile_source(tile_set, tile)[0]][1:]


def tile_frame(tile_set: int, tile: int, frame: int):
    source, select = tile_source(tile_set, tile)
    return decode(tile_records(tile_set)[source][0] + 128 * frame, 2, 16, select=select)


def picture(name: str):
    return decode(PICTURE_OFFSETS[name], 24, 160)


def level(number: int) -> list[list[int]]:
    """10 rows of tile numbers; `number` is 1..20."""
    at = MAP_OFFSETS[number - 1]
    return [[rsc()[at + 2 + 10 * col + row] for col in range(word(at))] for row in range(10)]


def projectile(number: int):
    return masked_image(image_offsets()[0][number])


def digit(number: int):
    return decode(0x1B + 128 * number, 2, 16)
