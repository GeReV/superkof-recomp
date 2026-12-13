#include "game/collision.h"

/* coll_BuildObjectBlocks, EMONKEY 1000:1631 */
void coll_build_object_blocks(struct game *g)
{
    g->block_count = (uint8_t)(g->object_count - 1);
    for (int i = PLAYER + 1; i <= g->object_count; i++) {
        const struct object *object = &g->objects[i];
        const struct sprite_frame *frame = game_object_frame(g, object);
        struct block *block = &g->blocks[i - 1];
        block->left = object->x;
        block->right = (int16_t)(object->x + frame->cols - 1);
        block->top = object->y;
        block->bottom = (int16_t)(object->y + frame->rows - 1);
        block->coll_class = object->coll_class;
    }
}

static int clamp(int value, int low, int high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

static void add_tile_block(struct game *g, int col, int row)
{
    uint8_t attribute = g->tile_set->tiles[g->map.tiles[col][row]].attribute;
    if (attribute != CLASS_SOLID && attribute != CLASS_PLATFORM && attribute != CLASS_DEADLY) {
        return;
    }
    if (g->block_count >= MAX_BLOCKS) {
        return;
    }
    struct block *block = &g->blocks[++g->block_count];
    block->left = (int16_t)(col * 2);
    block->right = (int16_t)(col * 2 + 1);
    block->top = (int16_t)(row * TILE_SIZE);
    block->bottom = (int16_t)(row * TILE_SIZE + TILE_SIZE - 1);
    block->coll_class = attribute;
}

/* coll_AddMapBlocksAround, EMONKEY 1000:1743 */
void coll_add_map_blocks_around(struct game *g, int index)
{
    const struct object *object = &g->objects[index];
    const struct sprite_frame *frame = game_object_frame(g, object);

    /* The original looks one column past the level's width. The map array ends at its 201st column. */
    int last_col = clamp(g->map.width, 0, MAX_MAP_COLS - 1);
    int col_min = object->x / 2 - 1;
    int col_max = (object->x + frame->cols - 1) / 2 + 1;
    int row_min = object->y / TILE_SIZE - 1;
    int row_max = (object->y + frame->rows - 1) / TILE_SIZE + 1;

    if (col_min < 0) {
        col_min = 0;
    }
    if (col_max > last_col) {
        col_max = last_col;
    }
    if (row_min < 0) {
        row_min = 0;
    }
    if (row_max > MAP_ROWS - 1) {
        row_max = MAP_ROWS - 1;
    }
    for (int col = col_min; col <= col_max; col++) {
        for (int row = row_min; row <= row_max; row++) {
            add_tile_block(g, col, row);
        }
    }
}

static bool overlaps(const struct block *block, int x, int y, int cols, int rows)
{
    return block->right >= x && block->left <= x + cols - 1 && block->bottom >= y && block->top <= y + rows - 1;
}

/* The player's body when something hurts or is picked up, whatever the frame's size. */
static bool touches_player(const struct game *g, const struct block *block)
{
    const struct object *player = &g->objects[PLAYER];
    int left = player->x * COLUMN_W + g->quick.beside; /* 0 with the original's rules */

    return block->right * COLUMN_W + COLUMN_W - 1 >= left && block->left * COLUMN_W <= left + 2 * COLUMN_W - 1 &&
           block->bottom >= player->y && block->top <= player->y + 18;
}

/* coll_FindTouchedEnemyOrItem, EMONKEY 1000:199f */
int coll_find_touched_enemy_or_item(const struct game *g)
{
    for (int i = 1; i < g->object_count; i++) {
        const struct block *block = &g->blocks[i];
        uint32_t id = g->objects[i + 1].id;
        if (id != 0 && id == g->quick.stomped_id) {
            continue; /* it may come up before the player has risen; the original moves the player a whole step first */
        }
        if ((block->coll_class == CLASS_ENEMY || block->coll_class == CLASS_ITEM) && touches_player(g, block)) {
            return i + 1;
        }
    }
    return 0;
}

/* coll_FindDoorAtPlayer, EMONKEY 1000:1a62 */
int coll_find_door_at_player(const struct game *g)
{
    const struct object *player = &g->objects[PLAYER];
    const struct sprite_frame *frame = game_object_frame(g, player);

    for (int i = 1; i < g->object_count; i++) {
        const struct block *block = &g->blocks[i];
        if (block->coll_class == CLASS_DOOR && overlaps(block, player->x, player->y, frame->cols, frame->rows)) {
            return i + 1;
        }
    }
    return 0;
}

/* coll_PlayerTouchesDeadly, EMONKEY 1000:1da5 */
bool coll_player_touches_deadly(const struct game *g)
{
    if (g->invincible_timer > 0) {
        return false;
    }
    for (int i = 1; i <= g->block_count; i++) {
        if (g->blocks[i].coll_class == CLASS_DEADLY && touches_player(g, &g->blocks[i])) {
            return true;
        }
    }
    return false;
}
