#include "game/pacer.h"

enum { POLL_MS = 4 };

void pacer_start(struct pacer *p, unsigned fps, unsigned refresh, uint32_t now)
{
    p->fps = fps;
    p->refresh = refresh;
    p->credit = fps < refresh ? refresh - fps : 0; /* the first one is due at once */
    p->rounds = 0;
    p->rounds_since_ms = now;
    p->start_ms = now;
    p->pictures = 0;
}

static uint32_t next_picture_ms(const struct pacer *p)
{
    return p->start_ms + p->pictures * 1000 / p->fps;
}

/* Some systems promise to wait for the display and do not. Then refreshes seem to come too fast. */
static bool display_really_waits(struct pacer *p, uint32_t now)
{
    if (++p->rounds <= p->refresh) {
        return true;
    }
    bool waits = now - p->rounds_since_ms > 800; /* should be 1000 */
    p->rounds = 0;
    p->rounds_since_ms = now;
    return waits;
}

static bool is_due_by_display(struct pacer *p)
{
    p->credit += p->fps < p->refresh ? p->fps : p->refresh;
    if (p->credit < p->refresh) {
        return false;
    }
    p->credit -= p->refresh;
    return true;
}

static bool is_due_by_timer(struct pacer *p, uint32_t now)
{
    int32_t late = (int32_t)(now - next_picture_ms(p));
    if (late < 0) {
        return false;
    }
    if (late > (int32_t)(1000 / p->fps)) {
        p->start_ms = now; /* too late: no burst */
        p->pictures = 0;
    }
    if (++p->pictures == p->fps) {
        p->start_ms += 1000;
        p->pictures = 0;
    }
    return true;
}

bool pacer_is_due(struct pacer *p, uint32_t now)
{
    if (p->refresh > 0 && !display_really_waits(p, now)) {
        pacer_start(p, p->fps, 0, now);
    }
    return p->refresh > 0 ? is_due_by_display(p) : is_due_by_timer(p, now);
}

unsigned pacer_sleep_ms(const struct pacer *p, uint32_t now)
{
    if (p->refresh > 0) {
        return 500 / p->refresh > 0 ? 500 / p->refresh : 1;
    }
    int32_t left = (int32_t)(next_picture_ms(p) - now);
    if (left < 1) {
        return 1;
    }
    return left < POLL_MS ? (unsigned)left : POLL_MS;
}
