/* sound.h: what the game wants to hear. Silent for now: playing comes with stage 3 of the port. */
#ifndef SUPERKOF_GAME_SOUND_H
#define SUPERKOF_GAME_SOUND_H

#include "game/game.h"

enum tune { TUNE_TITLE, TUNE_HIGH_SCORE, TUNE_VICTORY };

/* Remembers an effect until the end of the update. A full queue drops it. */
/* On a copy of the game that looks ahead (g->ahead), nothing here may be heard. */
void sound_queue_effect(struct game *g, enum sound_effect effect);
void sound_play_queued(struct game *g);

/* Tunes play in the background. While one plays, no effect is heard. */
void sound_play_tune(struct game *g, enum tune tune);
void sound_stop_tune(struct game *g);

#endif
