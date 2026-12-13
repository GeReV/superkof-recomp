#include "host/sdl/sound_sdl.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#include "host/speaker.h"

enum { RATE = 48000, CHUNK_SAMPLES = 256 };

static SDL_AudioStream *stream;
static bool tried; /* to open the device */
static struct speaker speaker; /* shared with SDL's sound thread: only touched with the stream locked */

/* SDL calls this on its own thread, with the stream locked. */
static void SDLCALL render_more(void *context, SDL_AudioStream *to, int needed_bytes, int total_bytes)
{
    (void)context;
    (void)total_bytes;
    int left = (needed_bytes + (int)sizeof(int16_t) - 1) / (int)sizeof(int16_t);

    while (left > 0) {
        int16_t samples[CHUNK_SAMPLES];
        int count = left < CHUNK_SAMPLES ? left : CHUNK_SAMPLES;
        speaker_render(&speaker, samples, count, RATE);
        SDL_PutAudioStreamData(to, samples, count * (int)sizeof samples[0]);
        left -= count;
    }
}

static void open_device(void)
{
    const SDL_AudioSpec spec = {SDL_AUDIO_S16, 1, RATE};

    tried = true;
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512"); /* about 10 ms, for a short delay */
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, render_more, NULL);
    }
    if (stream == NULL || !SDL_ResumeAudioStreamDevice(stream)) {
        fprintf(stderr, "superkof: no sound: %s\n", SDL_GetError());
        sound_sdl_close();
    }
}

void sound_sdl_close(void)
{
    if (stream != NULL) {
        SDL_DestroyAudioStream(stream);
        stream = NULL;
    }
}

void host_play_sound(const struct host_tone *tones, int count, bool repeat)
{
    if (!tried) {
        open_device();
    }
    if (stream != NULL) {
        SDL_LockAudioStream(stream);
        SDL_ClearAudioStream(stream);
        speaker_play(&speaker, tones, count, repeat);
        SDL_UnlockAudioStream(stream);
    }
}

void host_soften_sound(bool soft)
{
    if (stream != NULL) {
        SDL_LockAudioStream(stream);
        speaker_set_soft(&speaker, soft);
        SDL_UnlockAudioStream(stream);
    } else {
        speaker_set_soft(&speaker, soft);
    }
}

void host_stop_sound(void)
{
    if (stream != NULL) {
        SDL_LockAudioStream(stream);
        SDL_ClearAudioStream(stream);
        speaker_stop(&speaker);
        SDL_UnlockAudioStream(stream);
    }
}
