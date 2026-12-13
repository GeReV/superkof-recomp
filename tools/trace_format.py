"""Layout of a trace: one 529-byte state record per update, and dumps of the shown page.

The record is the original game's memory, as the instrumented Pascal copy writes it (tools/pascal_ref/TRACE.INC). The C
game writes the same bytes (tests/c/trace_main.c), with zeros for variables it does not have ("compared" is false).
"""
from dataclasses import dataclass
from pathlib import Path

RECORD_SIZE = 531
PAGE_PIXELS = 320 * 200
PLANE_BYTES = 8000


@dataclass(frozen=True)
class Field:
    name: str
    offset: int
    size: int
    signed: bool = False
    compared: bool = True

    def read(self, record: bytes) -> int:
        return int.from_bytes(record[self.offset:self.offset + self.size], "little", signed=self.signed)


# name, size; "i" = signed, "-" = the C game has no such variable
_OBJECT = [("x", 2, "i"), ("y", 2, "i"), ("aux", 1, ""), ("hp", 1, ""), ("ground_block", 1, ""), ("sprite", 1, ""),
           ("frame", 1, ""), ("saved_dx", 1, "i"), ("saved_dy", 1, "i"), ("dx", 1, "i"), ("dy", 1, "i"),
           ("base_y", 2, "i"), ("kind", 1, "i"), ("persistent", 1, ""), ("coll_class", 1, ""), ("ground_class", 1, "")]
_PARALLAX = [("x", 2, "i"), ("y", 2, "i"), ("base_x", 2, "i"), ("sprite", 1, "")]
_SHOT = [("x", 2, "i"), ("y", 2, "i"), ("image", 1, ""), ("dy", 1, "i"), ("dx", 1, "i")]
_GLOBALS = [
    ("entry_x", 2, ""), ("entry_y", 2, ""), ("map_width", 2, "i"), ("blit_column", 2, "-"), ("blit_y", 2, "-"),
    ("unused_d5a2", 2, "-"), ("unused_d5a4", 2, "-"), ("scroll_x", 2, "i"), ("blit_page_base", 2, "-"),
    ("blit_source", 2, "-"), ("frame_counter", 2, ""), ("end_countdown", 1, ""), ("invincible_timer", 1, ""),
    ("super_jump_timer", 1, ""), ("shot_count", 1, ""), ("tile_last_index", 1, "-"), ("block_count", 1, "-"),
    ("last_key", 1, ""), ("object_count", 1, ""), ("sound_queue_count", 1, ""), ("parallax_count", 1, ""),
    ("entry_mode", 1, ""), ("lives", 1, ""), ("entry_frame", 1, ""), ("spawn_rate", 1, ""), ("unused_flag", 1, "-"),
    ("trail_slot", 1, ""), ("loop_index", 1, "-"), ("level", 1, ""), *[(f"sound_queue[{i}]", 1, "") for i in range(4)],
    ("help_request", 1, ""), ("score_changed", 1, ""), ("scroll_in_next", 1, ""), ("pad_d5c7", 1, "-"),
    ("score", 4, "i"), ("next_life_score", 4, "i"), *[(f"present[{i}]", 1, "") for i in range(1, 86)],
    ("pad_d625", 1, "-"), *[(f"item_flags[{i}]", 1, "") for i in range(6)],
]


def fields() -> list[Field]:
    rows = [("place", 1, "")]
    for i in range(16):
        rows += [(f"objects[{i}].{name}", size, kind) for name, size, kind in _OBJECT]
    for i in range(5):
        rows += [(f"parallax[{i}].{name}", size, kind) for name, size, kind in _PARALLAX]
    for i in range(5):
        rows += [(f"shots[{i}].{name}", size, kind) for name, size, kind in _SHOT]
    rows += _GLOBALS + [("random_seed", 4, ""), ("draw_page", 1, ""), ("shown_page", 1, ""),
                        ("sound_on", 1, ""), ("tune_notes", 1, "")]

    result, offset = [], 0
    for name, size, kind in rows:
        result.append(Field(name, offset, size, kind == "i", kind != "-"))
        offset += size
    return result


def _chunks(path: Path, size: int) -> list[bytes]:
    data = Path(path).read_bytes()
    if len(data) % size != 0:
        raise ValueError(f"{path}: {len(data)} bytes is not a whole number of {size}-byte parts")
    return [data[i:i + size] for i in range(0, len(data), size)]


def records(path: Path) -> list[bytes]:
    return _chunks(path, RECORD_SIZE)


def _merge_planes(planes: bytes) -> bytes:
    page = bytearray(PAGE_PIXELS)
    for plane in range(4):
        data = planes[plane * PLANE_BYTES:(plane + 1) * PLANE_BYTES]
        for at, bits in enumerate(data):
            if bits:
                for x in range(8):
                    if bits & (0x80 >> x):
                        page[at * 8 + x] |= 1 << plane
    return bytes(page)


def pages(path: Path, planar: bool) -> list[bytes]:
    """The dumped pages, 64,000 colour numbers each. planar: four EGA planes, as the Pascal copy writes them."""
    if planar:
        return [_merge_planes(chunk) for chunk in _chunks(path, 4 * PLANE_BYTES)]
    return _chunks(path, PAGE_PIXELS)
