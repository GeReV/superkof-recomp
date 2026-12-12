"""png_read: read the plain PNGs the extractor writes (8-bit RGBA, filter 0). Test support only."""
import struct
import zlib
from pathlib import Path


def read_header(path: Path) -> tuple[int, int, int, int]:
    """(width, height, bit depth, colour type)"""
    data = path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{path}: not a PNG"
    return struct.unpack(">IIBB", data[16:26])


def read_rgba(path: Path) -> list[list[tuple[int, int, int, int]]]:
    width, height, depth, kind = read_header(path)
    assert (depth, kind) == (8, 6), f"{path}: not 8-bit RGBA"
    data, pos, packed = path.read_bytes(), 8, b""
    while pos < len(data):
        (size,), name = struct.unpack(">I", data[pos:pos + 4]), data[pos + 4:pos + 8]
        if name == b"IDAT":
            packed += data[pos + 8:pos + 8 + size]
        pos += size + 12
    raw, stride, rows = zlib.decompress(packed), 1 + 4 * width, []
    for y in range(height):
        line = raw[y * stride:(y + 1) * stride]
        assert line[0] == 0, f"{path}: row {y} uses a filter"
        rows.append([tuple(line[1 + 4 * x:5 + 4 * x]) for x in range(width)])
    return rows
