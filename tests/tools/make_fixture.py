"""make_fixture: write a tiny valid asset folder, and broken variants of it, for tests/c/test_assets.c.

Usage: make_fixture.py OUTDIR     (OUTDIR is recreated)
"""
import copy
import json
import shutil
import struct
import sys
import zlib
from pathlib import Path

RED, BLUE = (170, 0, 0), (1, 2, 3)  # EGA colour 4, and a colour EGA lacks


def png(width, height, depth, kind, rows, extra=b""):
    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, depth, kind, 0, 0, 0))
            + b"".join(chunk(name, body) for name, body in extra or [])
            + chunk(b"IDAT", zlib.compress(b"".join(b"\0" + r for r in rows))) + chunk(b"IEND", b""))


def rgba(width, height, pixel):
    return png(width, height, 8, 6, [b"".join(bytes(pixel(x, y)) for x in range(width)) for y in range(height)])


def solid(width, height):
    return rgba(width, height, lambda x, y: (*RED, 255))


def write(root, files):
    for name, body in files.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(body)


def valid():
    """(manifest, files)"""
    frame = {"x": 0, "y": 0, "w": 16, "h": 8, "dx": 0, "dy": 0, "cols": 2, "rows": 8}
    tile = {"attribute": 3, "frames": [{"x": 0, "y": 0}, {"x": 16, "y": 0}]}
    manifest = {
        "version": 1,
        "sprites": [{"file": "sprites/spr00.png", "frames": [dict(frame), {**frame, "x": 16, "dx": -3, "dy": 4}]}
                    for _ in range(44)],
        "projectiles": {"file": "proj.png", "frames": [dict(frame) for _ in range(6)]},
        "digits": {"file": "digits.png", "frames": [dict(frame) for _ in range(10)]},
        "tile_sets": [{"file": "tiles/set1.png", "tiles": [copy.deepcopy(tile) for _ in range(27)]} for _ in range(6)],
        "pictures": {name: "pics/pic.png" for name in ("help", "map", "title", "victory")},
        "levels": ["levels/lev01.txt"] + ["levels/lev02.txt"] * 19,
    }
    rows = [["00"] * 12 for _ in range(10)]
    plain = "\n".join(" ".join(r) for r in rows) + "\n"
    rows[9][3] = "1a"
    first = "\n".join(" ".join(r) for r in rows) + "\n"
    files = {
        # left frame: red, with a transparent pixel at (1, 0); right frame: a colour EGA lacks
        "sprites/spr00.png": rgba(32, 8, lambda x, y: (9, 9, 9, 0) if (x, y) == (1, 0)
                                  else (*(RED if x < 16 else BLUE), 255)),
        "proj.png": solid(16, 8), "digits.png": solid(16, 8), "tiles/set1.png": solid(64, 16),
        "pics/pic.png": solid(192, 160), "levels/lev01.txt": first.encode(), "levels/lev02.txt": plain.encode(),
    }
    return manifest, files


def variants():
    """name -> function(manifest, files) that breaks (or only reformats) a valid set"""
    def level(text_change):
        def change(manifest, files):
            files["levels/lev01.txt"] = text_change(files["levels/lev01.txt"])
        return change

    def edit_row(row, new):
        return level(lambda text: b"\n".join(new if i == row else line for i, line in enumerate(text.split(b"\n"))))

    def frame0(**values):
        return lambda m, f: m["sprites"][0]["frames"][0].update(values)

    return {
        "valid": lambda m, f: None,
        "crlf": level(lambda text: text.replace(b"\n", b"\r\n")),
        "no_w": lambda m, f: m["sprites"][0]["frames"][0].pop("w"),
        "cols_text": frame0(cols="2"),
        "x_fraction": frame0(x=0.5),
        "x_negative": frame0(x=-1),
        "x_huge": frame0(x=1e300),
        "few_sprites": lambda m, f: m["sprites"].pop(),
        "many_frames": lambda m, f: m["sprites"][0].update(frames=m["sprites"][0]["frames"] * 7),
        "no_frames": lambda m, f: m["sprites"][0].update(frames=[]),
        "no_levels": lambda m, f: m.pop("levels"),
        "file_number": lambda m, f: m["digits"].update(file=7),
        "version_2": lambda m, f: m.update(version=2),
        "frame_outside": frame0(x=17),
        "tile_outside": lambda m, f: m["tile_sets"][0]["tiles"][5]["frames"][1].update(x=49),
        "picture_small": lambda m, f: f.update({"pics/pic.png": solid(100, 160)}),
        "png_missing": lambda m, f: f.pop("digits.png"),
        "png_cut": lambda m, f: f.update({"digits.png": f["digits.png"][:-30]}),
        "half_alpha": lambda m, f: f.update({"digits.png": rgba(16, 8, lambda x, y: (*RED, 128 if x == 5 else 255))}),
        "many_colours": lambda m, f: f.update({"digits.png": rgba(16, 16, lambda x, y: (x, y, 77, 255))}),
        "row_short": edit_row(2, b"00 00 00"),
        "nine_rows": level(lambda text: text[:text.rstrip().rindex(b"\n") + 1]),
        "eleven_rows": level(lambda text: text + b"00 " * 11 + b"00\n"),
        "bad_tile": edit_row(4, b"1b" + b" 00" * 11),
        "not_hex": edit_row(1, b"zz" + b" 00" * 11),
        "three_digits": edit_row(1, b"000" + b" 00" * 11),
        "narrow": level(lambda text: b"00 00 00\n" * 10),
        "wide": level(lambda text: (b"00 " * 202 + b"\n") * 10),
        "level_empty": level(lambda text: b""),
    }


def formats():
    """One 3x1 picture (red, odd colour, red) in every kind of PNG an editor may save."""
    picture = [RED, BLUE, RED]
    palette = [(b"PLTE", bytes((*BLUE, *RED)))]
    return {
        "rgba.png": png(3, 1, 8, 6, [b"".join(bytes((*c, 255)) for c in picture)]),
        "rgb.png": png(3, 1, 8, 2, [b"".join(bytes(c) for c in picture)]),
        "rgb16.png": png(3, 1, 16, 2, [b"".join(struct.pack(">3H", *(v * 257 for v in c)) for c in picture)]),
        "indexed.png": png(3, 1, 8, 3, [bytes([1, 0, 1])], palette),
        "indexed1.png": png(3, 1, 1, 3, [bytes([0b10100000])], palette),
    }


def main():
    out = Path(sys.argv[1])
    shutil.rmtree(out, ignore_errors=True)
    for name, change in variants().items():
        manifest, files = valid()
        change(manifest, files)
        write(out / name, {**files, "manifest.jsn": json.dumps(manifest, indent=1).encode()})
    manifest, files = valid()
    write(out / "bad_json", {**files, "manifest.jsn": b'{\n "version": 1,\n "sprites": [\n}\n'})
    write(out / "array_json", {**files, "manifest.jsn": b"[]"})
    write(out / "formats", formats())


main()
