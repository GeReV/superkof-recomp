/* doors.h: going through a door. */
#ifndef SUPERKOF_GAME_DOORS_H
#define SUPERKOF_GAME_DOORS_H

#include "game/game.h"

/* Opens the door objects[index] on the screen and sets where it leads to. The way-out door ends the program. */
void lvl_enter_door(struct game *g, int index);

#endif
