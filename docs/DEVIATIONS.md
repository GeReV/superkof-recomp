# Where this game differs from the original on purpose

In the original mode, everything else is meant to be the same, its defects included; `tests/traces` compares both games
update by update. If a new trace differs, the cause is either in the first list or a mistake in the C.

## In both modes

| original | here | where |
|---|---|---|
| Variables start with whatever was in memory. Object 0 could then open the high-score board at a closed spot. | Everything starts at zero, and without a door nothing opens. | `game_run`, `try_door` |
| Scan codes over 83 read and write past the key table. | They are ignored. | `keys_press`, `keys_release` |
| Drawing 1 life runs a loop from 0 to 255 and fills memory. The original never gets there in normal play. | Nothing is drawn. | `hud_set_lives` |
| The score table reads past its ends: the cell loop, "entry 0", scores too long for the cells. | Bounded, with the picture a player would normally see. | `hs_show_table`, `src/game/scores.c` |
| An object can be deleted twice in one update. That can bring the object count to 0 and hang the game. | The double deletion stays, but the player's entry is never removed. | `obj_delete` |
| The first time the monkey is picked up, the follower can be drawn with a frame number that was never set. | Frame 0 draws nothing. | `game_sprite_frame` |
| Level maps and the list of collision blocks have no limits. | Reading stops at the last map column, adding at the 40th block. | `coll_add_map_blocks_around`, `add_tile_block` |
| A disk error on `SCORE.DAT` stops the program with its interrupt handlers still installed. A file of any size or content is taken as it is; a score below 0 in it asks for a name at the start. | A missing or unreadable file, one of the wrong size, and one with a score below 0 or a name over 6 letters count as no file. A failed save is ignored. | `scores_load`, `scores_save` |
| The scroll-in and the sweeps that make the sound effects run as fast as the computer can. | Both have a fixed speed, `SCROLL_IN_STEP_MS` and `SWEEP_STEP_CLOCKS`. | `src/game/wait.h`, `src/game/tunes.h` |
| Frame counts come from the resource file. | They are fixed: the assets must have the original number of frames and tiles, or the program does not start. | `game_check_assets` |
| F6, F8 and F9 are keys like any other, so they end a picture or a pause. | They switch the modes and never reach the game. A sign says so for a moment. | `switch_mode`, `src/game/notice.c` |
| The random seed comes from the DOS clock. | The host gives it. | `game_run` |

Not differences, though they look like mistakes: a bomber with no room for its bomb throws down the last object instead;
an object deleted during its turn leaves the rest of that turn to the object that takes its place; the panel's item
pictures flicker while a timer runs out.

## Only on DOS

- VGA refreshes 70 times a second, so at 30 pictures a second each one stays for 2 or 3 refreshes.
- Sweeps change the speaker's pitch 4000 times a second, not at each step. The timer chip takes a new pitch only at
  the end of a half wave, so the sound is the same; `tests/c/test_tone_player.c` checks that.

## Only in the improved game

`--original` and F9 bring the original back. F8 switches smooth motion alone.

| original | improved | where |
|---|---|---|
| The player moves 8 pixels at a time, about 9 times a second. | Fast movement: 2 pixels, 36 times a second. After the key is released, on to the next whole column. | `src/game/quick.c` |
| A jump begins with the next update. | It begins with the key, so that a short one gets 6 to 8 pixels higher. A running jump can clear a gap one tile wider. | `src/game/quick.c` |
| Walking off an edge, the player can fall past a ledge close by: the feet are never at its height when the game looks. | They land on it, with as little as 2 pixels of a foot. | `meet_ground` |
| Going up past a platform with the feet exactly at its top counts as standing on it, for that update. | It does not. | `jump_and_fall` |
| An item or a door at the height of the floor can hide it, so that the player cannot jump there. | It cannot. | `probe_ground` |
| The player touches things by the column. | By the pixel. | `touches_player` |
| Everything else moves in steps too. | Smooth motion: everything moves towards where the next step will put it. This is only the picture. The title's scenes slide too, one step behind. | `src/game/motion.c`, `src/game/ahead.c`, `src/game/title.c` |
| The game stands still while an effect sounds. | It goes on. A new effect cuts off the one before, except that nothing cuts off the extra-life jingle. | `sound_play_queued` |
| Each new note of a tune clicks. | It fades in instead; not on DOS. | `sound_mode_changed` |
| A landing is heard at the end of the update. | When it happens. | `take_quick_steps` |
| A key that is pressed and released between two updates does nothing. | It counts. | `keys_release_after_update`, `quick_key_down` |
