#include "game/random.h"

uint16_t random_below(uint32_t *seed, uint16_t limit)
{
    *seed = *seed * UINT32_C(0x08088405) + 1;
    if (limit == 0) {
        return 0;
    }
    return (uint16_t)((*seed >> 16) % limit);
}
