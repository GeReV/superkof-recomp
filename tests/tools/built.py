"""Find the programs CMake built."""
import os
from pathlib import Path

BUILD = Path(os.environ.get("SUPERKOF_BUILD") or Path(__file__).resolve().parents[2] / "build")


def program(name: str) -> Path:
    for path in (BUILD / name, *(BUILD / config / f"{name}.exe" for config in (".", "Release", "RelWithDebInfo", "Debug"))):
        if path.is_file():
            return path
    raise AssertionError(f"{name} not found in {BUILD}; build the project first")
