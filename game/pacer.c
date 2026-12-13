#include "game/pacer.h"

enum { POLL_MS = 4, HURRY_SECONDS = 10 };

void pacer_start(struct pacer *p, unsigned fps, unsigned refresh, uint32_t now)
{
    p->fps = fps;
    p->refresh = refresh;
    p->start_ms = now;
    p->pictures = 0;
    p->round_ms = now;
    p->hurry_rounds = 0;
}

static uint32_t next_picture_ms(const struct pacer *p)
{
    return p->start_ms + p->pictures * 1000 / p->fps;
}

/* A round should take one refresh. If it takes two, there is too little time to draw. */
static void note_missed_refresh(struct pacer *p, uint32_t now)
{
    uint32_t took = now - p->round_ms;

    p->round_ms = now;
    if (p->hurry_rounds > 0) {
        p->hurry_rounds--;
    }
    if (took * p->refresh > 1500 && took * p->refresh < 5000) { /* longer: the game did something else */
        p->hurry_rounds = p->refresh * HURRY_SECONDS;
    }
}

bool pacer_is_due(struct pacer *p, uint32_t now)
{
    uint32_t early = 0; /* how much too soon is soon enough */
    bool divides = false;

    if (p->refresh > 0) {
        note_missed_refresh(p, now);
        early = 250 / p->refresh;
        divides = p->refresh % p->fps == 0;
    }
    int32_t late = (int32_t)(now + early - next_picture_ms(p));
    if (late < 0) {
        return false;
    }
    if (divides || late > (int32_t)(1000 / p->fps + early)) { /* too late: no burst */
        p->start_ms = now;
        p->pictures = 0;
    }
    if (++p->pictures == p->fps) {
        p->start_ms += 1000;
        p->pictures = 0;
    }
    return true;
}

unsigned pacer_sleep_ms(const struct pacer *p, uint32_t now)
{
    if (p->refresh > 0) {
        unsigned half_refresh = 500 / p->refresh;
        return p->hurry_rounds > 0 || half_refresh == 0 ? 1 : half_refresh;
    }
    int32_t left = (int32_t)(next_picture_ms(p) - now);
    if (left < 1) {
        return 1;
    }
    return left < POLL_MS ? (unsigned)left : POLL_MS;
}
