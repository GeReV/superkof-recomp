/* scan_codes.h: SDL keys as the PC set-1 scan codes the game uses. */
#ifndef SUPERKOF_HOST_SDL_SCAN_CODES_H
#define SUPERKOF_HOST_SDL_SCAN_CODES_H

#include <SDL3/SDL.h>
#include <stdint.h>

/* Keys are taken by position, not by letter. Returns 0 for keys an 83-key keyboard lacks. */
uint8_t scan_code_from_sdl(SDL_Scancode code);

#endif
