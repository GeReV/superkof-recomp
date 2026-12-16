"""How superkof_view finds the assets folder. A broken manifest makes it stop and name the folder it chose."""
import os
import shutil
import subprocess

import pytest

import built


def run_copy(tmp_path, place):
    """Run a copy of the viewer, at project/PLACE, from an unrelated folder."""
    source = built.program("superkof_view")
    folder = tmp_path / "project" / place
    folder.mkdir(parents=True, exist_ok=True)
    viewer = folder / source.name
    shutil.copy2(source, viewer)
    for library in source.parent.glob("SDL3*.dll"):
        shutil.copy2(library, folder)
    elsewhere = tmp_path / "elsewhere"
    elsewhere.mkdir()
    return subprocess.run([str(viewer)], cwd=elsewhere, capture_output=True, text=True, timeout=30,
                          env={**os.environ, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"})


@pytest.mark.parametrize("place", [".", "build", "build/Release"])
def test_finds_assets_near_the_program(tmp_path, place):
    assets = tmp_path / "project" / "assets"
    assets.mkdir(parents=True)
    (assets / "manifest.jsn").write_text("broken")
    result = run_copy(tmp_path, place)
    assert result.returncode == 1
    assert "not valid JSON" in result.stderr


def test_message_without_assets_says_where_it_looked(tmp_path):
    result = run_copy(tmp_path, "build")
    assert result.returncode == 1
    assert "current folder" in result.stderr
    assert str(tmp_path / "project" / "build") in result.stderr
    assert "--assets" in result.stderr
    assert "MONKEY.RSC" in result.stderr


def test_extracts_when_the_art_is_missing(tmp_path, rsc_path):
    (tmp_path / "project" / "orig").mkdir(parents=True)
    shutil.copy2(rsc_path, tmp_path / "project" / "orig" / "MONKEY.RSC")
    source = built.program("superkof_view")
    viewer = tmp_path / "project" / "build" / source.name
    viewer.parent.mkdir()
    shutil.copy2(source, viewer)
    game = subprocess.Popen([str(viewer)], cwd=tmp_path, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                            env={**os.environ, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"})
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=5)
        assert (tmp_path / "project" / "assets" / "manifest.jsn").is_file()
    finally:
        game.kill()
        game.communicate(timeout=10)
