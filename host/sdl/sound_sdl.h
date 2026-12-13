/* sound_sdl.h: the sound half of the SDL host. host_play_sound opens the device when it is first needed. */
#ifndef SUPERKOF_HOST_SOUND_SDL_H
#define SUPERKOF_HOST_SOUND_SDL_H

/* Call it before SDL_Quit. */
void sound_sdl_close(void);

#endif
