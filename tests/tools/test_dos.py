"""What was built for DOS, run in DOSBox-X. `make dos-test` runs this; other test runs skip it."""
import os
import shutil
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import dosbox  # noqa: E402
from test_traces import TRACES, play, same_output  # noqa: E402

BUILT = Path(os.environ.get("SUPERKOF_DOS") or "")
SOME = ["boss20", "doors", "help", "level02", "scores", "title"]
SCRIPTS = sorted(p.stem for p in TRACES.glob("*.txt")) if os.environ.get("SUPERKOF_ALL_DOS") else SOME

pytestmark = [
    pytest.mark.skipif("SUPERKOF_DOS" not in os.environ, reason="run it with `make dos-test`"),
    pytest.mark.skipif(not dosbox.DOSBOX.exists(), reason="DOSBox-X not found (set DOSBOX_X)"),
]


def drive(folder, *programs, assets=None):
    """A folder with these programs, to be drive C."""
    folder.mkdir()
    for name in programs:
        shutil.copyfile(BUILT / name, folder / name)
    if assets is not None:
        shutil.copytree(assets, folder / "assets")
    return folder


@pytest.mark.parametrize("script", SCRIPTS)
def test_plays_the_same_under_dos(script, assets, tmp_path):
    play(TRACES / f"{script}.txt", assets, tmp_path / "native")
    c = drive(tmp_path / "c", "trace.exe", assets=assets)
    (c / "OUT").mkdir()
    shutil.copyfile(TRACES / f"{script}.txt", c / "SCRIPT.TXT")
    if (TRACES / f"{script}.score").exists():
        shutil.copyfile(TRACES / f"{script}.score", c / "OUT" / "SCORE.DAT")
    assert dosbox.run(c, "TRACE.EXE SCRIPT.TXT assets OUT") == ""
    assert (c / "OUT" / "STATE.BIN").stat().st_size > 0
    same_output(tmp_path / "native", c / "OUT")
