import os
import subprocess
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).parent))
import built  # noqa: E402
import rsc_reference  # noqa: E402

QUIET = {**os.environ, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"}


def run_extractor(*args) -> subprocess.CompletedProcess:
    """superkof --extract RSC --assets OUT [--force]"""
    return subprocess.run([str(built.program("superkof")), *map(str, args)], capture_output=True, text=True,
                          timeout=120, env=QUIET)


@pytest.fixture(scope="session")
def rsc_path() -> Path:
    if not rsc_reference.RSC_PATH.exists():
        pytest.skip(f"MONKEY.RSC not found at {rsc_reference.RSC_PATH} (set SUPERKOF_RSC)")
    return rsc_reference.RSC_PATH


@pytest.fixture(scope="session")
def assets(rsc_path, tmp_path_factory) -> Path:
    out = tmp_path_factory.mktemp("extracted") / "assets"
    result = run_extractor("--extract", rsc_path, "--assets", out)
    assert result.returncode == 0, result.stderr
    return out
