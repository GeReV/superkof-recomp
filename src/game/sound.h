/* sound.h: when the game plays its tunes and effects. A copy that looks ahead (g->ahead) is never heard. */
#ifndef SUPERKOF_GAME_SOUND_H
#define SUPERKOF_GAME_SOUND_H

#include "game/game.h"
#include "game/tunes.h"

/* Remembers an effect until the end of the update. A full queue drops it. */
void sound_queue_effect(struct game *g, enum sound_effect effect);

/* In the original game, returns only when the effects are over, as it did. */
void sound_play_queued(struct game *g);

/* Tunes play in the background until they are stopped. While one plays, no effect is heard. */
void sound_play_tune(struct game *g, enum tune tune);
void sound_stop_tune(struct game *g);

/* To be called when the game starts and when its mode changes. */
void sound_mode_changed(const struct game *g);

/* Stops effects too. */
void sound_stop_all(struct game *g);

#endif
