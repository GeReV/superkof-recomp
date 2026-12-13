#include "game/collision.h"
#include "game/game.h"
#include "game/object.h"
#include "game/random.h"
#include "tests/c/check.h"
#include "tests/c/fake_assets.h"

static struct game g;

static void start(void)
{
    memset(&g, 0, sizeof g);
    g.assets = make_fake_assets();
    g.tile_set = &g.assets->tile_sets[0];
    g.map = g.assets->levels[0];
    g.object_count = 1;
    g.objects[PLAYER].sprite = 1;
    g.objects[PLAYER].frame = 1;
    g.objects[PLAYER].kind = KIND_PLAYER;
}

static struct object *add(int x, int y, enum object_kind kind, uint8_t hp)
{
    obj_spawn(&g, x, y, 1, 3, kind, hp);
    return &g.objects[g.object_count];
}

static void add_block(int left, int top, int right, int bottom, uint8_t coll_class)
{
    struct block *block = &g.blocks[++g.block_count];
    block->left = (int16_t)left;
    block->top = (int16_t)top;
    block->right = (int16_t)right;
    block->bottom = (int16_t)bottom;
    block->coll_class = coll_class;
}

/* Random(1) to Random(200) from seed 12345, printed by a Turbo Pascal 6 program. */
static void test_random(void)
{
    static const uint8_t expected[200] = {
        0, 1, 2, 1, 3, 1, 0, 5, 5, 7, 7, 0, 10, 3, 3, 5, 16, 15, 17, 2, 5, 15, 3, 5, 10, 17, 26, 21, 15,
        16, 12, 28, 0, 22, 9, 33, 35, 25, 7, 11, 13, 29, 36, 18, 14, 24, 36, 16, 24, 46, 23, 26, 29, 40,
        41, 3, 8, 43, 4, 37, 34, 51, 43, 44, 19, 27, 27, 43, 15, 62, 10, 64, 71, 34, 35, 18, 33, 56, 65,
        10, 25, 63, 5, 7, 67, 80, 5, 13, 51, 19, 29, 68, 21, 90, 23, 5, 43, 22, 5, 34, 90, 61, 23, 38, 46,
        31, 73, 74, 25, 41, 102, 41, 88, 1, 69, 102, 6, 106, 65, 84, 15, 53, 22, 3, 92, 105, 27, 1, 54, 85,
        72, 90, 35, 40, 99, 108, 68, 0, 98, 54, 38, 124, 61, 23, 103, 128, 94, 42, 142, 78, 3, 24, 35, 149,
        121, 105, 135, 71, 83, 119, 147, 47, 115, 147, 90, 105, 7, 50, 30, 17, 11, 56, 107, 61, 129, 11,
        148, 108, 12, 103, 149, 139, 51, 7, 119, 173, 157, 142, 3, 79, 21, 191, 162, 13, 63, 66, 186, 186,
        55, 185,
    };
    uint32_t seed = 12345;
    for (int i = 0; i < 200; i++) {
        CHECK(random_below(&seed, (uint16_t)(i + 1)) == expected[i]);
    }
    CHECK(seed == 1086947537u);
    CHECK(random_below(&seed, 0) == 0);
    CHECK(seed != 1086947537u);
}

static void test_key_ring(void)
{
    static const uint8_t not_queued[] = {29, 42, 54, 56, 58, 69, 70};
    struct keys keys;
    memset(&keys, 0, sizeof keys);
    CHECK(!keys_pending(&keys) && keys_take(&keys) == 0);
    for (uint8_t code = 1; code <= 17; code++) {
        keys_press(&keys, code);
    }
    for (uint8_t code = 3; code <= 17; code++) {
        CHECK(keys_take(&keys) == code);
    }
    CHECK(!keys_pending(&keys));

    for (size_t i = 0; i < sizeof not_queued; i++) {
        keys_press(&keys, not_queued[i]);
        CHECK(keys.down[not_queued[i]] && !keys_pending(&keys));
    }
    keys_press(&keys, SCAN_SPACE);
    keys_release(&keys, SCAN_SPACE);
    CHECK(!keys.down[SCAN_SPACE] && keys_pending(&keys));
    keys_flush(&keys);
    CHECK(!keys_pending(&keys));
}

static void test_short_tap(void)
{
    struct keys keys;
    memset(&keys, 0, sizeof keys);

    keys_press(&keys, SCAN_UP);
    keys_release_after_update(&keys, SCAN_UP);
    CHECK(keys.down[SCAN_UP]);
    keys_update_done(&keys);
    CHECK(!keys.down[SCAN_UP]);

    keys_press(&keys, SCAN_UP); /* an update saw it while it was held */
    keys_update_done(&keys);
    CHECK(keys.down[SCAN_UP]);
    keys_press(&keys, SCAN_UP); /* repeated by the keyboard */
    keys_release_after_update(&keys, SCAN_UP);
    CHECK(!keys.down[SCAN_UP]);

    keys_press(&keys, SCAN_UP); /* tapped, then held */
    keys_release_after_update(&keys, SCAN_UP);
    keys_press(&keys, SCAN_UP);
    keys_update_done(&keys);
    CHECK(keys.down[SCAN_UP]);
    keys_release(&keys, SCAN_UP);
    CHECK(!keys.down[SCAN_UP]);

    keys_press(&keys, SCAN_SPACE);
    keys_release_after_update(&keys, SCAN_SPACE);
    keys.down[SCAN_SPACE] = false; /* as the game does after a shot */
    keys_update_done(&keys);
    CHECK(!keys.down[SCAN_SPACE]);
}

static void test_unknown_scan_codes(void)
{
    struct keys keys, before;
    memset(&keys, 0, sizeof keys);
    before = keys;
    keys_press(&keys, 0);
    keys_release(&keys, 0);
    for (int code = 84; code < 256; code++) {
        keys_press(&keys, (uint8_t)code);
        keys_release(&keys, (uint8_t)code);
        keys_release_after_update(&keys, (uint8_t)code);
    }
    CHECK(memcmp(&keys, &before, sizeof keys) == 0);
}

static void test_spawn(void)
{
    start();
    struct object *door = add(5, 6, KIND_DOOR, 0);
    CHECK(g.object_count == 2 && door == &g.objects[2]);
    CHECK(door->x == 5 && door->y == 6 && door->frame == 1 && door->sprite == 3);
    CHECK(door->coll_class == CLASS_DOOR);
    CHECK(add(0, 0, KIND_ITEM, 1)->coll_class == CLASS_ITEM);
    CHECK(add(0, 0, KIND_BOMB, 1)->coll_class == CLASS_ENEMY);
    CHECK(add(0, 0, KIND_BOSS_L16, 1)->coll_class == CLASS_DEADLY);
    CHECK(add(0, 0, KIND_GROWING_FIXTURE, 1)->coll_class == CLASS_DEADLY);
}

/* The original pushes an object that moves left into a block to the right, instead of stopping it. */
static void test_move_left_is_pushed_right(void)
{
    start();
    struct object *object = add(6, 50, KIND_SLOW_WALKER, 1);
    add_block(3, 48, 4, 63, CLASS_SOLID);
    object->dx = -2;
    obj_move_x_collide(&g, object);
    CHECK(object->dx == 1 && object->x == 7);
}

static void test_move_right_stops(void)
{
    start();
    struct object *object = add(6, 50, KIND_SLOW_WALKER, 1);
    add_block(9, 48, 10, 63, CLASS_SOLID);
    object->dx = 2;
    obj_move_x_collide(&g, object);
    CHECK(object->dx == 1 && object->x == 7);

    object->dx = 2;
    g.blocks[1].coll_class = CLASS_PLATFORM; /* does not stop sideways movement */
    obj_move_x_collide(&g, object);
    CHECK(object->x == 9);
}

static void test_move_y_uses_first_frame_height(void)
{
    start();
    fake.sprites[3].frames[1].rows = 10; /* frame 2 is shorter than frame 1's 16 rows */
    struct object *object = add(6, 50, KIND_SLOW_WALKER, 1);
    object->frame = 2;
    object->dy = 14;
    add_block(6, 70, 7, 85, CLASS_PLATFORM);
    obj_move_y_collide(&g, object);
    CHECK(object->dy == 4 && object->y == 54);
    obj_probe_ground(&g, object);
    CHECK(object->ground_class == CLASS_PLATFORM && object->ground_block == 1);
    object->x = 20;
    obj_probe_ground(&g, object);
    CHECK(object->ground_class == CLASS_NONE && object->ground_block == 1);
}

static void test_ceiling_limit(void)
{
    start();
    struct object *object = add(6, -5, KIND_HOPPER, 1);
    object->dy = -9;
    obj_move_y_collide(&g, object);
    CHECK(object->y == -10 && object->dy == -5);

    object->y = -5;
    object->dy = -6; /* one past the limit */
    obj_move_y_collide(&g, object);
    CHECK(object->y == -10);
}

static void test_kill_pays_one_hit_extra(void)
{
    start();
    struct object *boss = add(0, 0, KIND_BOSS_L20, 25); /* worth 40 */
    obj_hit_and_score(&g, 2, 2);
    CHECK(g.score == 80 && boss->hp == 23 && g.score_changed);
    boss->hp = 3;
    g.score = 0;
    obj_hit_and_score(&g, 2, 4);
    CHECK(g.score == 160 && boss->hp == 0);
}

static void test_delete_keeps_stale_slot(void)
{
    start();
    add(2, 0, KIND_ITEM, 1);
    add(3, 0, KIND_ITEM, 1);
    add(4, 0, KIND_BOMB, 7);
    obj_delete(&g, 2);
    CHECK(g.object_count == 3);
    CHECK(g.objects[2].x == 4 && g.objects[2].kind == KIND_BOMB && g.objects[3].x == 3);
    CHECK(g.objects[4].x == 4 && g.objects[4].hp == 7);
}

static void test_delete_never_removes_player(void)
{
    start();
    add(2, 0, KIND_ITEM, 1);
    obj_delete(&g, 2);
    obj_delete(&g, 2);
    CHECK(g.object_count == 1 && g.objects[PLAYER].kind == KIND_PLAYER);
}

static void test_map_blocks(void)
{
    start();
    fake.tile_sets[0].tiles[1].attribute = CLASS_SOLID;
    fake.tile_sets[0].tiles[2].attribute = 2; /* scenery */
    g.map.tiles[4][3] = 1;
    g.map.tiles[5][3] = 2;
    add(8, 40, KIND_BOMB, 1); /* covers column 4, rows 2 to 3 */
    coll_add_map_blocks_around(&g, 2);
    CHECK(g.block_count == 1);
    CHECK(g.blocks[1].left == 8 && g.blocks[1].right == 9 && g.blocks[1].top == 48 && g.blocks[1].bottom == 63);
    CHECK(g.blocks[1].coll_class == CLASS_SOLID);
}

static void test_map_column_past_the_end_is_empty(void)
{
    start();
    fake.tile_sets[0].tiles[0].attribute = CLASS_SOLID;
    g.map.width = MAX_MAP_COLS;
    add(400, 64, KIND_BOMB, 1); /* column 200, the last */
    coll_add_map_blocks_around(&g, 2);
    CHECK(g.block_count > 0);
    for (int i = 1; i <= g.block_count; i++) {
        CHECK(g.blocks[i].left <= 400);
    }
}

static void test_player_contact(void)
{
    start();
    g.objects[PLAYER].x = 10;
    g.objects[PLAYER].y = 50;
    add(10, 69, KIND_SLOW_WALKER, 1); /* one row below the player's 19 */
    add(11, 68, KIND_ITEM, 1);
    add(11, 50, KIND_DOOR, 0);
    coll_build_object_blocks(&g);
    CHECK(g.block_count == 3);
    CHECK(coll_find_touched_enemy_or_item(&g) == 3);
    CHECK(coll_find_door_at_player(&g) == 4);
    g.objects[3].x = g.objects[4].x = 12;
    coll_build_object_blocks(&g);
    CHECK(coll_find_touched_enemy_or_item(&g) == 0 && coll_find_door_at_player(&g) == 0);

    CHECK(!coll_player_touches_deadly(&g));
    add_block(8, 60, 10, 61, CLASS_DEADLY);
    CHECK(coll_player_touches_deadly(&g));
    g.invincible_timer = 1;
    CHECK(!coll_player_touches_deadly(&g));
}

static void test_missing_frames_are_empty(void)
{
    start();
    CHECK(game_sprite_frame(&g, 3, 1) == &g.assets->sprites[3].frames[0]);

    const struct sprite_frame *empty = game_sprite_frame(&g, 200, 1);
    CHECK(empty->view.width == 0 && empty->cols == 0 && empty->rows == 0);
    CHECK(game_sprite_frame(&g, 3, 0) == empty);
    CHECK(game_sprite_frame(&g, 3, 9) == empty);
    CHECK(game_sprite_frame(&g, 3, 255) == empty);
}

static void test_check_assets(void)
{
    char error[200] = "";
    make_fake_assets();
    CHECK(game_check_assets(&fake, error, sizeof error));
    fake.sprites[17].frame_count--;
    CHECK(!game_check_assets(&fake, error, sizeof error));
    CHECK_STR_CONTAINS(error, "spr17");
    CHECK_STR_CONTAINS(error, "4");
    make_fake_assets();
    fake.tile_sets[3].tile_count = 84;
    CHECK(!game_check_assets(&fake, error, sizeof error));
    CHECK_STR_CONTAINS(error, "set4");
    CHECK_STR_CONTAINS(error, "85");
}

static void test_identities(void)
{
    start();
    add(10, 0, KIND_SLOW_WALKER, 1);
    add(20, 0, KIND_SLOW_WALKER, 1);
    add(30, 0, KIND_SLOW_WALKER, 1);
    uint32_t first = g.objects[2].id, second = g.objects[3].id, third = g.objects[4].id;
    CHECK(first >= ID_FIRST_FREE && second >= ID_FIRST_FREE && third >= ID_FIRST_FREE);
    CHECK(first != second && second != third && first != third);

    obj_delete(&g, 2);
    CHECK(g.objects[2].id == third && g.objects[3].id == second);
    add(40, 0, KIND_SLOW_WALKER, 1);
    CHECK(g.objects[4].id != first && g.objects[4].id != second && g.objects[4].id != third);

    g.next_id = UINT32_MAX;
    CHECK(game_new_id(&g) == UINT32_MAX);
    CHECK(game_new_id(&g) == ID_FIRST_FREE);
}

int main(void)
{
    test_identities();
    test_random();
    test_key_ring();
    test_short_tap();
    test_unknown_scan_codes();
    test_spawn();
    test_move_left_is_pushed_right();
    test_move_right_stops();
    test_move_y_uses_first_frame_height();
    test_ceiling_limit();
    test_kill_pays_one_hit_extra();
    test_delete_keeps_stale_slot();
    test_delete_never_removes_player();
    test_map_blocks();
    test_map_column_past_the_end_is_empty();
    test_player_contact();
    test_missing_frames_are_empty();
    test_check_assets();
    return check_result();
}
