"""The key scripts together must reach every part of the game: what no script plays, no trace compares."""
import re

from test_traces import ROOT, TRACES, reference, tf

HEADER = (ROOT / "src/game/types.h").read_text()
KINDS = {int(value): name for name, value in re.findall(r"\bKIND_(\w+) = (\d+)", HEADER) if name != "COUNT"}
ITEMS = {int(value): name for name, value in re.findall(r"\bITEM_(\w+) = (\d+)", HEADER)}
KIND_OF = {name: value for value, name in KINDS.items()}
MORTAL = ("CHASE_HOPPER", "SLOW_WALKER", "FAST_WALKER", "HOPPER", "BOMBER", "HOMING_FLYER", "BOUNCING_FLYER",
          "CEILING_DROPPER", "FUSE", "BOSS_L8", "BOSS_L12", "BOSS_L16", "BOSS_L20")
FIELDS = {field.name: field for field in tf.fields()}
BOSS_FLAGS = [FIELDS[f"present[{i}]"] for i in range(1, 5)]
OBJECTS = [tuple(FIELDS[f"objects[{i}].{name}"] for name in ("kind", "frame", "hp")) for i in range(16)]


def wanted() -> set[str]:
    return ({f"level {i}" for i in range(1, 21)} | {f"kind {name}" for name in KINDS.values()}
            | {f"death of {name}" for name in MORTAL} | {f"taking {name}" for name in ITEMS.values()}
            | {f"boss flag {i} cleared" for i in range(1, 5)}
            | {"the room", "the title", "five shots at once", "15 objects at once", "losing all lives"}
            | {"the title's tune", "sound off", "sound on again in a level", "sound on again in the lobby"})


def seen_in(records: list[bytes]) -> set[str]:
    seen, before, lives_before, sound_before = set(), {}, 0, 1
    for record in records:
        read = lambda name: FIELDS[name].read(record)
        sound_on, tune_notes = read("sound_on"), read("tune_notes")
        if not sound_on and tune_notes == 0:
            seen.add("sound off")
        if sound_on and not sound_before:
            in_lobby = read("level") == 1 and tune_notes == 53
            if in_lobby or (read("level") > 1 and tune_notes == 0):
                seen.add("sound on again in the lobby" if in_lobby else "sound on again in a level")
        sound_before = sound_on
        if read("place") == 1 and tune_notes == 53:
            seen.add("the title's tune")
        if read("place") == 1:
            seen.add("the title")
            if lives_before == 1 and read("lives") != 1:
                seen.add("losing all lives")
            before, lives_before = {}, 0
            continue
        seen |= {"the room", f"level {read('level')}"}
        seen |= {f"boss flag {i} cleared" for i, flag in enumerate(BOSS_FLAGS, 1) if not flag.read(record)}
        if read("shot_count") == 5:
            seen.add("five shots at once")
        if read("object_count") == 15:
            seen.add("15 objects at once")
        now = {}
        for i in range(1, read("object_count") + 1):
            kind, frame, hp = (field.read(record) for field in OBJECTS[i])
            now[i] = kind
            seen.add(f"kind {KINDS[kind]}")
            if kind == KIND_OF["DYING"] and before.get(i) is not None:
                seen.add(f"death of {KINDS[before[i]]}")
            if kind == KIND_OF["ITEM"] and hp == 0:
                seen.add(f"taking {ITEMS[frame]}")
        before, lives_before = now, read("lives")
    return seen


def test_the_scripts_reach_everything(tmp_path):
    seen = set()
    for script in sorted(TRACES.glob("*.txt")):
        seen |= seen_in(tf.records(reference(script, tmp_path / script.stem) / "STATE.BIN"))
    missing = sorted(wanted() - seen)
    assert not missing, "no script in tests/traces reaches: " + ", ".join(missing)
