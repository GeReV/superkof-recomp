"""How superkof starts. What happens in the game itself is compared in test_traces.py."""
import json
import os
import shutil
import subprocess

import pytest

import built

ENVIRONMENT = {**os.environ, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"}


def run_game(folder, *args):
    return subprocess.run([str(built.program("superkof")), *map(str, args)], cwd=folder, capture_output=True, text=True,
                          timeout=30, env=ENVIRONMENT)


def test_message_without_assets_says_where_it_looked(tmp_path):
    game = tmp_path / "alone" / built.program("superkof").name
    game.parent.mkdir()
    shutil.copy2(built.program("superkof"), game)
    for library in built.program("superkof").parent.glob("SDL3*.dll"):
        shutil.copy2(library, game.parent)
    result = subprocess.run([str(game)], cwd=tmp_path, capture_output=True, text=True, timeout=30, env=ENVIRONMENT)
    assert result.returncode == 1
    assert str(game.parent) in result.stderr
    assert "MONKEY.RSC" in result.stderr


@pytest.mark.parametrize("arguments", [["--fast"], ["--assets"], ["extra"], ["--fps"], ["--fps", "0"], ["--fps", "9"],
                                       ["--fps", "501"], ["--fps", "fast"], ["--fps", "60x"], ["--force"],
                                       ["--original", "--force"]])
def test_unknown_arguments_show_the_usage(tmp_path, arguments):
    result = run_game(tmp_path, *arguments)
    assert result.returncode == 2
    assert "usage: superkof [--original] [--fps N] [--assets DIR] [--extract [RSC] [--force]]" in result.stderr


def test_extract_writes_beside_orig_and_says_where(tmp_path, rsc_path):
    (tmp_path / "orig").mkdir()
    shutil.copy2(rsc_path, tmp_path / "orig" / "MONKEY.RSC")
    result = run_game(tmp_path / "orig", "--extract", tmp_path / "orig" / "MONKEY.RSC")
    assert result.returncode == 0, result.stderr
    assert (tmp_path / "assets" / "manifest.jsn").is_file()
    assert f"wrote {tmp_path / 'assets'}" in result.stdout


def test_extract_without_a_path_finds_lowercase_rsc(tmp_path, rsc_path):
    (tmp_path / "orig").mkdir()
    shutil.copy2(rsc_path, tmp_path / "orig" / "monkey.rsc")
    result = run_game(tmp_path, "--extract")
    assert result.returncode == 0, result.stderr
    assert (tmp_path / "assets" / "manifest.jsn").is_file()


def test_extract_without_any_rsc_says_so(tmp_path):
    result = run_game(tmp_path, "--extract")
    assert result.returncode == 1
    assert "MONKEY.RSC" in result.stderr


def test_refuses_a_sprite_that_lost_a_frame(tmp_path, assets):
    copy = tmp_path / "assets"
    shutil.copytree(assets, copy)
    manifest = json.loads((copy / "manifest.jsn").read_text())
    manifest["sprites"][17]["frames"].pop()
    (copy / "manifest.jsn").write_text(json.dumps(manifest))
    result = run_game(tmp_path, "--assets", copy)
    assert result.returncode == 1
    assert "spr17" in result.stderr


@pytest.mark.parametrize("options", [[], ["--original"], ["--fps", "30"], ["--fps", "240"]])
def test_runs_until_it_is_closed(tmp_path, assets, options):
    game = subprocess.Popen([str(built.program("superkof")), *options, "--assets", str(assets)], cwd=tmp_path,
                            env=ENVIRONMENT, stderr=subprocess.PIPE, text=True)
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=3)
        if os.name == "posix":  # SDL turns the signal into the event that closing the window gives
            game.terminate()
            _, errors = game.communicate(timeout=10)
            assert (game.returncode, errors) == (0, "")
    finally:
        game.kill()
        game.communicate()


@pytest.mark.skipif(os.name != "posix", reason="only a signal can close a game without a window")
def test_runs_without_a_sound_device(tmp_path, assets):
    game = subprocess.Popen([str(built.program("superkof")), "--assets", str(assets)], cwd=tmp_path,
                            env={**ENVIRONMENT, "SDL_AUDIO_DRIVER": "none-such"}, stderr=subprocess.PIPE, text=True)
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=3)
        game.terminate()
        _, errors = game.communicate(timeout=10)
    finally:
        game.kill()
        game.communicate()
    assert game.returncode == 0
    assert errors.count("\n") == 1 and "no sound" in errors


def start_with_rsc_at(tmp_path, rsc_path, place):
    """A copy of the game in a fresh folder with MONKEY.RSC at PLACE, started there. Returns the running game."""
    folder = tmp_path / "fresh"
    (folder / place).parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(rsc_path, folder / place)
    game = folder / built.program("superkof").name
    shutil.copy2(built.program("superkof"), game)
    for library in built.program("superkof").parent.glob("SDL3*.dll"):
        shutil.copy2(library, folder)
    return folder, subprocess.Popen([str(game)], cwd=folder, env=ENVIRONMENT, stdout=subprocess.PIPE,
                                    stderr=subprocess.PIPE, text=True)


@pytest.mark.parametrize("place", ["MONKEY.RSC", "orig/monkey.rsc"])
def test_extracts_when_the_art_is_missing(tmp_path, rsc_path, place):
    folder, game = start_with_rsc_at(tmp_path, rsc_path, place)
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=5)
        assert (folder / "assets" / "manifest.jsn").is_file()
    finally:
        game.kill()
        output, errors = game.communicate(timeout=10)
    assert "Extracting the art from" in output, errors
