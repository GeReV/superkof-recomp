# Key scripts

Each script plays the original game (`tools/pascal_trace`) and the C game (`trace_main`) in the same way, and
`tools/trace_compare` compares what they recorded. `NAME.score` is the score file that `NAME.txt` starts with.

The first line is the random seed. Then follow commands, one a line and sorted by update: `UPDATE COMMAND A B C`.
An update begins wherever the original waits for the clock: in a room and in the title scenes. The state is recorded
first, then that update's commands take effect. `#` lines are not allowed: the Pascal side does not know them.

| command | effect |
|---|---|
| `D k`, `U k` | key down, key up (PC scan code) |
| `W k` | the answer to a later key wait, in order; without one the answer is Enter |
| `G level x y` | leave the room and enter that level there; only inside a room |
| `S 1 n`, `S 2 n` | lives (drawn; from 2, since the original's drawing fails for 1), score |
| `S 3 i n` | object `i` gets `n` hit points |
| `S 4 item` | gives an item with a place in the panel |
| `S 5 i n`, `S 6 n` | present flag `i`; spawn rate, 100 for none |
| `S 7 n`, `S 8 n` | invincibility timer, super-jump timer |
| `P` | dump the shown page; every key wait dumps it too |
| `E` | end |

`levelNN.txt` are random play, made by `tools/make_trace_script --seed N --level N --updates 2000` with five `--spot`s
in the level (level 2 uses seed 102: with seed 2 the player soon leaves through the lobby's way out).

`tests/tools/test_trace_coverage.py` names what no script reaches: a level, a kind of object, a death, an item.
`chase`, `dropper`, `extras` and `shots` exist for rare cases that the others miss.
