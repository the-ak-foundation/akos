/**
 ******************************************************************************
 * @file    zomwar_game.c
 * @brief   Zomwar game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

/*
 * Port of Zomwar (https://github.com/caotrongphuoc/zomwar-game, MIT, Copyright (c) 2022
 * AK Foundation). The original runs every object as an AK task driven by signals; here the
 * same object logic runs in one 100 ms game tick, in the order the original posted its signals.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "zomwar_game.h"

#include <stddef.h>
#include <string.h>

#include "eeprom.h"
#include "game_input.h"
#include "graphics.h"
#include "zomwar_bitmap.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/

/* Timing */
#define ZOMWAR_TICK_MS          (100u)
#define ZOMWAR_RIP_MS           (3000u)
#define ZOMWAR_SPIDER_UPDATE_MS (50u)
#define ZOMWAR_MENU_SHOOT_TICKS (20u)

/* Screen */
#define ZOMWAR_LCD_WIDTH  (128)
#define ZOMWAR_LCD_HEIGHT (64)

/* Gunner */
#define GUNNER_SIZE_BITMAP_X (25)
#define GUNNER_SIZE_BITMAP_Y (10)
#define GUNNER_AXIS_X        (14)
#define GUNNER_AXIS_Y        (52u)
#define GUNNER_STEP_AXIS_Y   (10u)
#define GUNNER_AXIS_Y_MIN    (12u)
#define GUNNER_AXIS_Y_MAX    (52u)

/* Bullet */
#define BULLET_SIZE_BITMAP_X  (5)
#define BULLET_SIZE_BITMAP_Y  (5)
#define BULLET_MAX_AXIS_X     (128u)
#define BULLET_STEP_AXIS_X    (3u)
#define BULLET_SPAWN_OFFSET_X (22u)
#define BULLET_SPAWN_OFFSET_Y (8u)

/* Bang (frame II is 16x15 and frame III is 10x10, matching the bitmap data) */
#define BANG_SIZE_BITMAP_I_X   (15)
#define BANG_SIZE_BITMAP_I_Y   (15)
#define BANG_SIZE_BITMAP_II_X  (16)
#define BANG_SIZE_BITMAP_II_Y  (15)
#define BANG_SIZE_BITMAP_III_X (10)
#define BANG_SIZE_BITMAP_III_Y (10)
#define BANG_SPAWN_OFFSET_X    (5)
#define BANG_SPAWN_OFFSET_Y    (2u)

/* Zombie */
#define ZOMBIE_INIT_NUMBER          (6u)
#define ZOMBIE_WAVE_SPAWN           (10u)
#define ZOMBIE_SPEED_MAX            (6u)
#define ZOMBIE_MENU_SPEED           (3)
#define ZOMBIE_RISE_TICKS           (10u)
#define ZOMBIE_ZIGZAG_PERIOD_MIN    (5u)
#define ZOMBIE_ZIGZAG_PERIOD_MAX    (14u)
#define ZOMBIE_SIZE_BITMAP_X        (25)
#define ZOMBIE_SIZE_BITMAP_Y        (10)
#define ZOMBIE_MIN_LEFT_OFFSET      (6)
#define ZOMBIE_HITBOX_LEFT_OFFSET   (12)
#define ZOMBIE_HITBOX_RIGHT_OFFSET  (22)
#define ZOMBIE_HITBOX_TOP_OFFSET    (1)
#define ZOMBIE_HITBOX_BOTTOM_OFFSET (9)
#define ZOMBIE_Y_MIN                (2)
#define ZOMBIE_Y_MAX                (42)
#define ZOMBIE_SPAWN_X_MIN          (130u)
#define ZOMBIE_SPAWN_X_MAX          (168u)

/* Car */
#define CAR_AXIS_X        (0u)
#define CAR_SIZE_BITMAP_X (12)
#define CAR_SIZE_BITMAP_Y (10)
#define CAR_SPEED         (4u)
#define CAR_HIT_RANGE_Y   (8)

/* Tombstone */
#define TOMBSTONE_SIZE_BITMAP_X  (8)
#define TOMBSTONE_SIZE_BITMAP_Y  (10)
#define TOMBSTONE_SPAWN_INTERVAL (35u)
#define TOMBSTONE_LANE_1_X_MIN   (65u)
#define TOMBSTONE_LANE_1_X_MAX   (84u)
#define TOMBSTONE_LANE_2_X_MIN   (90u)
#define TOMBSTONE_LANE_2_X_MAX   (109u)

/* Border (waves) */
#define BORDER_WAVE_SCORE_INTERVAL    (200u)
#define BORDER_WARNING_BLINK_DURATION (30u)
#define BORDER_WARNING_BLINK_RATE     (3u)
#define BORDER_SIZE_BITMAP_WARNING_X  (16)
#define BORDER_SIZE_BITMAP_WARNING_Y  (14)

/* Menu and settings */
#define MENU_ITEM_NUMBER         (4u)
#define MENU_ITEM_PLAY           (0u)
#define MENU_ITEM_SETTING        (1u)
#define MENU_ITEM_RANK           (2u)
#define MENU_ITEM_EXIT           (3u)
#define SETTING_ITEM_CARS        (0u)
#define SETTING_ITEM_TOMBSTONES  (1u)
#define SETTING_ITEM_SPEED       (2u)
#define SETTING_ITEM_SOUND       (3u)
#define SETTING_ITEM_EXIT        (4u)
#define SETTING_ITEM_NUMBER      (5u)
#define SETTING_FRAMES_AXIS_Y_1  (2)
#define SETTING_FRAMES_STEP      (12)
#define SETTING_FRAMES_SIZE_W    (123)
#define SETTING_FRAMES_SIZE_H    (11)
#define SETTING_FRAMES_SIZE_R    (3)
#define SETTING_SUB_ITEM_EXIT    (ZOMWAR_LANE_NUMBER)
#define SETTING_SUB_FRAMES_Y_1   (2)
#define SETTING_SUB_FRAMES_STEP  (10)
#define SETTING_SUB_FRAMES_W     (123)
#define SETTING_SUB_FRAMES_H     (9)
#define SETTING_SUB_FRAMES_R     (2)
#define SETTING_SPEED_MIN        (1u)
#define SETTING_SPEED_MAX        (5u)
#define SETTING_SPEED_DEFAULT    (2u)
#define SETTING_NUM_CAR_DEFAULT  (0x1Fu)
#define SETTING_TOMB_1_DEFAULT   (0x1Fu)
#define SETTING_TOMB_2_DEFAULT   (0x00u)

/* Rank */
#define SPIDER_THREAD_COL (7)
#define SPIDER_BOB_RANGE  (3)

/* EEPROM records: same addresses and format as the standalone Zomwar firmware. */
#define ZOMWAR_EEPROM_SCORE_ADDR   (0x0010u)
#define ZOMWAR_EEPROM_SETTING_ADDR (0x0100u)
#define ZOMWAR_EEPROM_MAGIC        (0x7A6F6D77u) /* "zomw" */

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/
typedef struct {
    uint32_t magic_number;
    zomwar_setting_t data;
    uint8_t check_sum;
} zomwar_setting_record_t;

typedef struct {
    uint32_t magic_number;
    zomwar_score_t data;
    uint8_t check_sum;
} zomwar_score_record_t;

/*==================================================================================================
*                                         LOCAL VARIABLES
==================================================================================================*/
static const uint8_t zomwar_lane_y[ZOMWAR_LANE_NUMBER] = {2u, 12u, 22u, 32u, 42u};
static const char *const zomwar_menu_items[MENU_ITEM_NUMBER] = {
    "<<   Play   >>",
    "<<  Setting >>",
    "<<   Rank   >>",
    "<<   Exit   >>",
};
static const uint8_t zomwar_spider_x[ZOMWAR_SPIDER_COUNT] = {28u, 56u, 80u};
static const int8_t zomwar_spider_target_y[ZOMWAR_SPIDER_COUNT] = {4, 6, 4};
static const int8_t zomwar_spider_init_y[ZOMWAR_SPIDER_COUNT] = {-16, -26, -36};

/*==================================================================================================
*                                        PRIVATE FUNCTIONS
==================================================================================================*/
static uint32_t zomwar_random(zomwar_game_t *game) {
    uint32_t value = game->random_state;

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random_state = (value == 0u) ? 0x5A4F4D57u : value;
    return game->random_state;
}

static uint8_t zomwar_random_range(zomwar_game_t *game, uint8_t min, uint8_t max) {
    return (uint8_t)(min + zomwar_random(game) % (uint32_t)(max - min + 1u));
}

static void zomwar_sound(zomwar_game_t *game, const Tone_TypeDef *sequence) {
    if (!game->setting.silent) {
        audio_play_sequence(&game->audio, sequence);
    }
}

/*----------------------------------------------------------------------------------------------
 * EEPROM
 *--------------------------------------------------------------------------------------------*/
static uint8_t zomwar_checksum(const uint8_t *data, uint32_t size) {
    uint8_t check_sum = 0u;

    for (uint32_t index = 0u; index < size; index++) {
        check_sum = (uint8_t)(check_sum + data[index]);
    }
    return check_sum;
}

static void zomwar_setting_read(zomwar_game_t *game) {
    zomwar_setting_record_t record;
    const uint32_t size = sizeof(uint32_t) + sizeof(zomwar_setting_t);

    if (eeprom_read(ZOMWAR_EEPROM_SETTING_ADDR, &record, sizeof(record)) &&
        (record.magic_number == ZOMWAR_EEPROM_MAGIC) &&
        (record.check_sum == zomwar_checksum((const uint8_t *)&record, size)) &&
        (record.data.zombie_speed >= SETTING_SPEED_MIN) &&
        (record.data.zombie_speed <= SETTING_SPEED_MAX)) {
        game->setting = record.data;
        return;
    }
    game->setting.silent = false;
    game->setting.num_car = SETTING_NUM_CAR_DEFAULT;
    game->setting.tombstone_lane_1 = SETTING_TOMB_1_DEFAULT;
    game->setting.tombstone_lane_2 = SETTING_TOMB_2_DEFAULT;
    game->setting.zombie_speed = SETTING_SPEED_DEFAULT;
}

static void zomwar_setting_write(const zomwar_game_t *game) {
    zomwar_setting_record_t record;

    memset(&record, 0, sizeof(record));
    record.magic_number = ZOMWAR_EEPROM_MAGIC;
    record.data = game->setting;
    record.check_sum =
        zomwar_checksum((const uint8_t *)&record, sizeof(uint32_t) + sizeof(zomwar_setting_t));
    (void)eeprom_write(ZOMWAR_EEPROM_SETTING_ADDR, &record, sizeof(record));
}

static void zomwar_score_read(zomwar_game_t *game) {
    zomwar_score_record_t record;
    const uint32_t size = sizeof(uint32_t) + sizeof(zomwar_score_t);

    if (eeprom_read(ZOMWAR_EEPROM_SCORE_ADDR, &record, sizeof(record)) &&
        (record.magic_number == ZOMWAR_EEPROM_MAGIC) &&
        (record.check_sum == zomwar_checksum((const uint8_t *)&record, size))) {
        game->score = record.data;
        return;
    }
    memset(&game->score, 0, sizeof(game->score));
}

static void zomwar_score_write(const zomwar_game_t *game) {
    zomwar_score_record_t record;

    memset(&record, 0, sizeof(record));
    record.magic_number = ZOMWAR_EEPROM_MAGIC;
    record.data = game->score;
    record.check_sum =
        zomwar_checksum((const uint8_t *)&record, sizeof(uint32_t) + sizeof(zomwar_score_t));
    (void)eeprom_write(ZOMWAR_EEPROM_SCORE_ADDR, &record, sizeof(record));
}

/*----------------------------------------------------------------------------------------------
 * Objects
 *--------------------------------------------------------------------------------------------*/
static void zomwar_gunner_setup(zomwar_game_t *game) {
    game->gunner_y = GUNNER_AXIS_Y;
    game->gunner_frame = 1u;
    game->gunner_visible = true;
}

static void zomwar_bullet_shoot(zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_BULLET_NUMBER; index++) {
        zomwar_bullet_t *bullet = &game->bullets[index];

        if (bullet->x != 0u) {
            continue;
        }
        bullet->x = (uint8_t)(GUNNER_AXIS_X + BULLET_SPAWN_OFFSET_X);
        bullet->y = (uint8_t)(game->gunner_y - BULLET_SPAWN_OFFSET_Y);
        game->gunner_frame = 2u;
        zomwar_sound(game, tones_click);
        break;
    }
}

static void zomwar_bullet_run(zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_BULLET_NUMBER; index++) {
        zomwar_bullet_t *bullet = &game->bullets[index];

        if (bullet->x == 0u) {
            continue;
        }
        bullet->x = (uint8_t)(bullet->x + BULLET_STEP_AXIS_X);
        if (bullet->x >= BULLET_MAX_AXIS_X) {
            bullet->x = 0u;
        }
    }
}

static void zomwar_bang_spawn(zomwar_game_t *game, int16_t x, uint8_t y) {
    for (uint8_t index = 0u; index < ZOMWAR_BANG_NUMBER; index++) {
        zomwar_bang_t *bang = &game->bangs[index];

        if (bang->frame != 0u) {
            continue;
        }
        bang->x = (x + BANG_SPAWN_OFFSET_X > 0) ? (uint8_t)(x + BANG_SPAWN_OFFSET_X) : 0u;
        bang->y = (y >= BANG_SPAWN_OFFSET_Y) ? (uint8_t)(y - BANG_SPAWN_OFFSET_Y) : 0u;
        bang->frame = 1u;
        break;
    }
}

static void zomwar_bang_update(zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_BANG_NUMBER; index++) {
        zomwar_bang_t *bang = &game->bangs[index];

        if (bang->frame == 0u) {
            continue;
        }
        bang->frame = (bang->frame >= 3u) ? 0u : (uint8_t)(bang->frame + 1u);
    }
}

static void zomwar_zombie_spawn(zomwar_game_t *game, uint8_t index) {
    zomwar_zombie_t *zombie = &game->zombies[index];

    zombie->x = (int16_t)zomwar_random_range(game, ZOMBIE_SPAWN_X_MIN, ZOMBIE_SPAWN_X_MAX);
    zombie->y = zomwar_random_range(game, ZOMBIE_Y_MIN, ZOMBIE_Y_MAX);
    zombie->visible = true;
    zombie->frame = zomwar_random_range(game, 1u, 3u);
    zombie->dy = 0;
    zombie->zigzag_timer =
        zomwar_random_range(game, ZOMBIE_ZIGZAG_PERIOD_MIN, ZOMBIE_ZIGZAG_PERIOD_MAX);
    zombie->rising = false;
    zombie->rise_ticks = 0u;
}

static void zomwar_zombie_spawn_from_tombstone(zomwar_game_t *game, uint8_t index, int16_t x,
                                               uint8_t y) {
    zomwar_zombie_t *zombie = &game->zombies[index];

    zombie->x = x;
    zombie->y = y;
    zombie->visible = true;
    zombie->frame = 1u;
    zombie->dy = 0;
    zombie->zigzag_timer = 0u;
    zombie->rising = true;
    zombie->rise_ticks = ZOMBIE_RISE_TICKS;
}

static bool zomwar_zombie_check_hit(const zomwar_bullet_t *bullet, const zomwar_zombie_t *zombie) {
    return ((int16_t)bullet->x + BULLET_SIZE_BITMAP_X > zombie->x + ZOMBIE_HITBOX_LEFT_OFFSET) &&
           ((int16_t)bullet->x < zombie->x + ZOMBIE_HITBOX_RIGHT_OFFSET) &&
           ((int16_t)bullet->y + BULLET_SIZE_BITMAP_Y > zombie->y + ZOMBIE_HITBOX_TOP_OFFSET) &&
           ((int16_t)bullet->y < zombie->y + ZOMBIE_HITBOX_BOTTOM_OFFSET);
}

static void zomwar_zombie_next_frame(zomwar_zombie_t *zombie) {
    zombie->frame = (zombie->frame >= 3u) ? 1u : (uint8_t)(zombie->frame + 1u);
}

static void zomwar_zombie_run(zomwar_game_t *game) {
    uint8_t alive = 0u;

    for (uint8_t index = 0u; index < ZOMWAR_ZOMBIE_NUMBER; index++) {
        zomwar_zombie_t *zombie = &game->zombies[index];
        int16_t new_y;

        if (!zombie->visible) {
            continue;
        }
        alive++;
        if (zombie->rising) {
            if (zombie->rise_ticks > 0u) {
                zombie->y--;
                zombie->rise_ticks--;
            } else {
                zombie->rising = false;
                zombie->zigzag_timer =
                    zomwar_random_range(game, ZOMBIE_ZIGZAG_PERIOD_MIN, ZOMBIE_ZIGZAG_PERIOD_MAX);
            }
            zomwar_zombie_next_frame(zombie);
            continue;
        }
        if (zombie->x - game->zombie_speed < -ZOMBIE_MIN_LEFT_OFFSET) {
            zombie->x = -ZOMBIE_MIN_LEFT_OFFSET;
        } else {
            zombie->x = (int16_t)(zombie->x - game->zombie_speed);
        }
        if (zombie->zigzag_timer > 0u) {
            zombie->zigzag_timer--;
        } else {
            zombie->dy = (int8_t)(zomwar_random(game) % 3u) - 1;
            zombie->zigzag_timer =
                zomwar_random_range(game, ZOMBIE_ZIGZAG_PERIOD_MIN, ZOMBIE_ZIGZAG_PERIOD_MAX);
        }
        new_y = (int16_t)zombie->y + zombie->dy;
        if (new_y < ZOMBIE_Y_MIN) {
            new_y = ZOMBIE_Y_MIN;
            zombie->dy = 0;
        }
        if (new_y > ZOMBIE_Y_MAX) {
            new_y = ZOMBIE_Y_MAX;
            zombie->dy = 0;
        }
        zombie->y = (uint8_t)new_y;
        zomwar_zombie_next_frame(zombie);
    }
    /* Keep at least the initial number of zombies on the field. */
    for (uint8_t index = 0u; (index < ZOMWAR_ZOMBIE_NUMBER) && (alive < ZOMBIE_INIT_NUMBER);
         index++) {
        if (game->zombies[index].visible) {
            continue;
        }
        zomwar_zombie_spawn(game, index);
        alive++;
    }
}

static void zomwar_zombie_detonator(zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_ZOMBIE_NUMBER; index++) {
        zomwar_zombie_t *zombie = &game->zombies[index];

        if (!zombie->visible || zombie->rising) {
            continue;
        }
        for (uint8_t shot = 0u; shot < ZOMWAR_BULLET_NUMBER; shot++) {
            zomwar_bullet_t *bullet = &game->bullets[shot];

            if ((bullet->x == 0u) || !zomwar_zombie_check_hit(bullet, zombie)) {
                continue;
            }
            bullet->x = 0u;
            zomwar_bang_spawn(game, zombie->x, zombie->y);
            game->play_score = (uint16_t)(game->play_score + 10u);
            zomwar_sound(game, tones_bang);
            zombie->visible = false;
            break;
        }
    }
}

static void zomwar_zombie_wave_spawn(zomwar_game_t *game) {
    uint8_t spawned = 0u;

    if (game->zombie_speed < ZOMBIE_SPEED_MAX) {
        game->zombie_speed++;
    }
    for (uint8_t index = 0u; (index < ZOMWAR_ZOMBIE_NUMBER) && (spawned < ZOMBIE_WAVE_SPAWN);
         index++) {
        if (game->zombies[index].visible) {
            continue;
        }
        zomwar_zombie_spawn(game, index);
        spawned++;
    }
}

static int8_t zomwar_car_find_nearest(const zomwar_game_t *game, uint8_t zombie_y) {
    int8_t best = -1;
    uint8_t best_distance = CAR_HIT_RANGE_Y + 1u;

    for (uint8_t lane = 0u; lane < ZOMWAR_LANE_NUMBER; lane++) {
        const zomwar_car_t *car = &game->cars[lane];
        uint8_t car_y = zomwar_lane_y[lane];
        uint8_t distance;

        if (!car->visible || car->running) {
            continue;
        }
        distance = (zombie_y > car_y) ? (uint8_t)(zombie_y - car_y) : (uint8_t)(car_y - zombie_y);
        if ((distance <= CAR_HIT_RANGE_Y) && (distance < best_distance)) {
            best_distance = distance;
            best = (int8_t)lane;
        }
    }
    return best;
}

static bool zomwar_car_check_hit(const zomwar_game_t *game, uint8_t lane,
                                 const zomwar_zombie_t *zombie) {
    int16_t dy = (int16_t)zombie->y - (int16_t)zomwar_lane_y[lane];
    int16_t car_left = game->cars[lane].x;
    int16_t car_right = car_left + CAR_SIZE_BITMAP_X;

    if (dy < 0) {
        dy = -dy;
    }
    if (dy > CAR_HIT_RANGE_Y) {
        return false;
    }
    return (car_right > zombie->x + ZOMBIE_HITBOX_LEFT_OFFSET) &&
           (car_left < zombie->x + ZOMBIE_HITBOX_RIGHT_OFFSET);
}

static void zomwar_car_run(zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_ZOMBIE_NUMBER; index++) {
        zomwar_zombie_t *zombie = &game->zombies[index];
        int8_t lane;

        if (!zombie->visible) {
            continue;
        }
        lane = zomwar_car_find_nearest(game, zombie->y);
        if (zombie->x <= -ZOMBIE_MIN_LEFT_OFFSET) {
            /* A zombie at the border wakes the nearest car and is crushed on the spot. */
            if (lane >= 0) {
                game->cars[lane].running = true;
                zomwar_bang_spawn(game, zombie->x, zombie->y);
                game->play_score = (uint16_t)(game->play_score + 10u);
                zomwar_sound(game, tones_bang);
                zombie->visible = false;
            }
            continue;
        }
        if ((lane >= 0) && zomwar_car_check_hit(game, (uint8_t)lane, zombie)) {
            game->cars[lane].running = true;
        }
    }
    for (uint8_t lane = 0u; lane < ZOMWAR_LANE_NUMBER; lane++) {
        zomwar_car_t *car = &game->cars[lane];

        if (!car->visible || !car->running) {
            continue;
        }
        car->x = (uint8_t)(car->x + CAR_SPEED);
        car->frame = (car->frame >= 3u) ? 1u : (uint8_t)(car->frame + 1u);
        if (car->x > ZOMWAR_LCD_WIDTH) {
            car->visible = false;
            car->running = false;
        }
    }
}

static void zomwar_car_hit(zomwar_game_t *game) {
    for (uint8_t lane = 0u; lane < ZOMWAR_LANE_NUMBER; lane++) {
        if (!game->cars[lane].visible || !game->cars[lane].running) {
            continue;
        }
        for (uint8_t index = 0u; index < ZOMWAR_ZOMBIE_NUMBER; index++) {
            zomwar_zombie_t *zombie = &game->zombies[index];

            if (!zombie->visible || !zomwar_car_check_hit(game, lane, zombie)) {
                continue;
            }
            zomwar_bang_spawn(game, zombie->x, zombie->y);
            game->play_score = (uint16_t)(game->play_score + 10u);
            zomwar_sound(game, tones_bang);
            zombie->visible = false;
        }
    }
}

static void zomwar_tombstone_spawn(zomwar_game_t *game) {
    const zomwar_tombstone_t *tombstone;
    uint8_t chosen;

    if (game->tombstone_timer > 0u) {
        game->tombstone_timer--;
        return;
    }
    game->tombstone_timer = TOMBSTONE_SPAWN_INTERVAL;
    chosen = (uint8_t)(zomwar_random(game) % ZOMWAR_TOMBSTONE_NUMBER);
    tombstone = &game->tombstones[chosen];
    if (!tombstone->active) {
        return;
    }
    for (uint8_t index = 0u; index < ZOMWAR_ZOMBIE_NUMBER; index++) {
        if (game->zombies[index].visible) {
            continue;
        }
        zomwar_zombie_spawn_from_tombstone(
            game, index, (int16_t)tombstone->x,
            (uint8_t)(zomwar_lane_y[chosen % ZOMWAR_LANE_NUMBER] + TOMBSTONE_SIZE_BITMAP_Y));
        break;
    }
}

static bool zomwar_border_check_game_over(const zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_ZOMBIE_NUMBER; index++) {
        const zomwar_zombie_t *zombie = &game->zombies[index];

        if (zombie->visible && (zombie->x <= -ZOMBIE_MIN_LEFT_OFFSET) &&
            (zomwar_car_find_nearest(game, zombie->y) < 0)) {
            return true;
        }
    }
    return false;
}

static void zomwar_border_wave(zomwar_game_t *game) {
    /* CHECK_WAVE */
    if (!game->wave_warning_active &&
        (game->play_score >= game->wave_last_score + BORDER_WAVE_SCORE_INTERVAL)) {
        game->wave_warning_active = true;
        game->wave_warning_timer = BORDER_WARNING_BLINK_DURATION;
    }
    /* LEVEL_UP */
    if (!game->wave_warning_active) {
        return;
    }
    if (game->wave_warning_timer > 0u) {
        game->wave_warning_timer--;
        return;
    }
    game->wave_warning_active = false;
    game->wave_last_score = (uint16_t)(game->wave_last_score + BORDER_WAVE_SCORE_INTERVAL);
    game->wave_level++;
    zomwar_zombie_wave_spawn(game);
}

static void zomwar_clear_objects(zomwar_game_t *game) {
    memset(game->zombies, 0, sizeof(game->zombies));
    memset(game->bullets, 0, sizeof(game->bullets));
    memset(game->bangs, 0, sizeof(game->bangs));
    memset(game->cars, 0, sizeof(game->cars));
    memset(game->tombstones, 0, sizeof(game->tombstones));
}

/*----------------------------------------------------------------------------------------------
 * Screens
 *--------------------------------------------------------------------------------------------*/
static void zomwar_enter_menu(zomwar_game_t *game) {
    zomwar_clear_objects(game);
    zomwar_gunner_setup(game);
    game->zombies[0].x = ZOMWAR_LCD_WIDTH + 3;
    game->zombies[0].y = (uint8_t)(GUNNER_AXIS_Y - 10u);
    game->zombies[0].frame = 1u;
    game->zombies[0].visible = true;
    game->menu_item = MENU_ITEM_PLAY;
    game->menu_shoot_ticks = 0u;
    game->tick_ms = 0u;
    game->screen = ZOMWAR_SCREEN_MENU;
}

static void zomwar_enter_play(zomwar_game_t *game) {
    zomwar_clear_objects(game);
    zomwar_gunner_setup(game);
    game->zombie_speed = game->setting.zombie_speed;
    for (uint8_t index = 0u; index < ZOMBIE_INIT_NUMBER; index++) {
        zomwar_zombie_spawn(game, index);
    }
    for (uint8_t lane = 0u; lane < ZOMWAR_LANE_NUMBER; lane++) {
        game->cars[lane].x = CAR_AXIS_X;
        game->cars[lane].frame = 1u;
        game->cars[lane].visible = ((game->setting.num_car >> lane) & 1u) != 0u;
        game->tombstones[lane].x =
            zomwar_random_range(game, TOMBSTONE_LANE_1_X_MIN, TOMBSTONE_LANE_1_X_MAX);
        game->tombstones[lane].active = ((game->setting.tombstone_lane_1 >> lane) & 1u) != 0u;
        game->tombstones[lane + ZOMWAR_LANE_NUMBER].x =
            zomwar_random_range(game, TOMBSTONE_LANE_2_X_MIN, TOMBSTONE_LANE_2_X_MAX);
        game->tombstones[lane + ZOMWAR_LANE_NUMBER].active =
            ((game->setting.tombstone_lane_2 >> lane) & 1u) != 0u;
    }
    game->tombstone_timer = TOMBSTONE_SPAWN_INTERVAL;
    game->play_score = 0u;
    game->wave_last_score = 0u;
    game->wave_warning_timer = 0u;
    game->wave_warning_active = false;
    game->wave_level = 0u;
    game->tick_ms = 0u;
    game->screen = ZOMWAR_SCREEN_PLAY;
}

static void zomwar_enter_rip(zomwar_game_t *game) {
    zomwar_clear_objects(game);
    game->gunner_visible = false;
    game->score.score_now = game->play_score;
    game->state_ms = 0u;
    game->screen = ZOMWAR_SCREEN_RIP;
    zomwar_sound(game, tones_goodbye);
}

static void zomwar_enter_game_over(zomwar_game_t *game) {
    zomwar_score_t *score = &game->score;

    if (score->score_now > score->score_1st) {
        score->score_3rd = score->score_2nd;
        score->score_2nd = score->score_1st;
        score->score_1st = score->score_now;
    } else if (score->score_now > score->score_2nd) {
        score->score_3rd = score->score_2nd;
        score->score_2nd = score->score_now;
    } else if (score->score_now > score->score_3rd) {
        score->score_3rd = score->score_now;
    }
    game->screen = ZOMWAR_SCREEN_GAME_OVER;
}

static void zomwar_enter_rank(zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_SPIDER_COUNT; index++) {
        game->spider_y[index] = zomwar_spider_init_y[index];
        game->spider_dir[index] = 1;
    }
    game->spider_state = 0u;
    game->state_ms = 0u;
    game->screen = ZOMWAR_SCREEN_RANK;
    zomwar_sound(game, tones_highscore);
}

static void zomwar_update_play_tick(zomwar_game_t *game, uint8_t input_state) {
    /* GUNNER_UP / GUNNER_DOWN while a direction button is held. */
    if ((input_state & GAME_INPUT_UP) != 0u) {
        game->gunner_y = (game->gunner_y <= GUNNER_AXIS_Y_MIN + GUNNER_STEP_AXIS_Y)
                             ? GUNNER_AXIS_Y_MIN
                             : (uint8_t)(game->gunner_y - GUNNER_STEP_AXIS_Y);
    } else if ((input_state & GAME_INPUT_DOWN) != 0u) {
        game->gunner_y = (uint8_t)(game->gunner_y + GUNNER_STEP_AXIS_Y);
        if (game->gunner_y > GUNNER_AXIS_Y_MAX) {
            game->gunner_y = GUNNER_AXIS_Y_MAX;
        }
    }
    if (game->gunner_frame == 2u) {
        game->gunner_frame = 1u;
    }
    zomwar_bullet_run(game);
    zomwar_zombie_run(game);
    zomwar_zombie_detonator(game);
    zomwar_tombstone_spawn(game);
    zomwar_car_run(game);
    zomwar_car_hit(game);
    zomwar_bang_update(game);
    if (zomwar_border_check_game_over(game)) {
        zomwar_enter_rip(game);
        return;
    }
    zomwar_border_wave(game);
}

static void zomwar_update_menu_tick(zomwar_game_t *game) {
    zomwar_zombie_t *zombie = &game->zombies[0];

    if (game->gunner_frame == 2u) {
        game->gunner_frame = 1u;
    }
    zomwar_bullet_run(game);
    /* ZOMBIE_RUN_MENU: one zombie walks in and gets shot by the demo gunner. */
    zombie->x = (int16_t)(zombie->x - ZOMBIE_MENU_SPEED);
    zombie->visible = true;
    zomwar_zombie_next_frame(zombie);
    if (zombie->x < -ZOMBIE_SIZE_BITMAP_X) {
        zombie->x = ZOMWAR_LCD_WIDTH + 3;
        zombie->y = (uint8_t)(GUNNER_AXIS_Y - 10u);
    }
    for (uint8_t shot = 0u; shot < ZOMWAR_BULLET_NUMBER; shot++) {
        zomwar_bullet_t *bullet = &game->bullets[shot];

        if ((bullet->x == 0u) || !zomwar_zombie_check_hit(bullet, zombie)) {
            continue;
        }
        bullet->x = 0u;
        zomwar_bang_spawn(game, zombie->x, zombie->y);
        zomwar_sound(game, tones_bang);
        zombie->x = ZOMWAR_LCD_WIDTH + 3;
        zombie->y = (uint8_t)(GUNNER_AXIS_Y - 10u);
        break;
    }
    zomwar_bang_update(game);
    game->menu_shoot_ticks++;
    if (game->menu_shoot_ticks >= ZOMWAR_MENU_SHOOT_TICKS) {
        game->menu_shoot_ticks = 0u;
        zomwar_bullet_shoot(game);
    }
}

static void zomwar_update_rank_animation(zomwar_game_t *game) {
    if (game->spider_state == 0u) {
        bool all_arrived = true;

        for (uint8_t index = 0u; index < ZOMWAR_SPIDER_COUNT; index++) {
            if (game->spider_y[index] < zomwar_spider_target_y[index]) {
                game->spider_y[index] = (int8_t)(game->spider_y[index] + 4);
                if (game->spider_y[index] > zomwar_spider_target_y[index]) {
                    game->spider_y[index] = zomwar_spider_target_y[index];
                }
                all_arrived = false;
            }
        }
        if (all_arrived) {
            game->spider_dir[0] = 1;
            game->spider_dir[1] = -1;
            game->spider_dir[2] = 1;
            game->spider_state = 1u;
        }
        return;
    }
    for (uint8_t index = 0u; index < ZOMWAR_SPIDER_COUNT; index++) {
        game->spider_y[index] = (int8_t)(game->spider_y[index] + game->spider_dir[index]);
        if (game->spider_y[index] >= zomwar_spider_target_y[index] + SPIDER_BOB_RANGE) {
            game->spider_dir[index] = -1;
        } else if (game->spider_y[index] <= zomwar_spider_target_y[index] - SPIDER_BOB_RANGE) {
            game->spider_dir[index] = 1;
        }
    }
}

static uint8_t zomwar_lane_tombstones(const zomwar_game_t *game, uint8_t lane) {
    return (uint8_t)(((game->setting.tombstone_lane_1 >> lane) & 1u) +
                     ((game->setting.tombstone_lane_2 >> lane) & 1u));
}

static uint8_t zomwar_menu_step(uint8_t item, uint8_t count, uint8_t pressed) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        return (item == 0u) ? (uint8_t)(count - 1u) : (uint8_t)(item - 1u);
    }
    if ((pressed & GAME_INPUT_DOWN) != 0u) {
        return (item + 1u >= count) ? 0u : (uint8_t)(item + 1u);
    }
    return item;
}

static void zomwar_handle_menu_input(zomwar_game_t *game, uint8_t pressed) {
    if ((pressed & (GAME_INPUT_UP | GAME_INPUT_DOWN)) != 0u) {
        game->menu_item = zomwar_menu_step(game->menu_item, MENU_ITEM_NUMBER, pressed);
        zomwar_sound(game, tones_click);
        return;
    }
    if ((pressed & GAME_INPUT_MODE) == 0u) {
        return;
    }
    zomwar_sound(game, tones_click);
    switch (game->menu_item) {
        case MENU_ITEM_PLAY:
            zomwar_enter_play(game);
            break;
        case MENU_ITEM_SETTING:
            game->setting_item = SETTING_ITEM_CARS;
            game->screen = ZOMWAR_SCREEN_SETTING;
            break;
        case MENU_ITEM_RANK:
            zomwar_enter_rank(game);
            break;
        default:
            game->return_to_menu = true;
            break;
    }
}

static void zomwar_handle_setting_input(zomwar_game_t *game, uint8_t pressed) {
    if ((pressed & (GAME_INPUT_UP | GAME_INPUT_DOWN)) != 0u) {
        game->setting_item = zomwar_menu_step(game->setting_item, SETTING_ITEM_NUMBER, pressed);
        zomwar_sound(game, tones_click);
        return;
    }
    if ((pressed & GAME_INPUT_MODE) == 0u) {
        return;
    }
    switch (game->setting_item) {
        case SETTING_ITEM_CARS:
            game->sub_item = 0u;
            game->screen = ZOMWAR_SCREEN_SETTING_CAR;
            zomwar_sound(game, tones_click);
            break;
        case SETTING_ITEM_TOMBSTONES:
            game->sub_item = 0u;
            game->screen = ZOMWAR_SCREEN_SETTING_TOMBSTONE;
            zomwar_sound(game, tones_click);
            break;
        case SETTING_ITEM_SPEED:
            game->setting.zombie_speed++;
            if (game->setting.zombie_speed > SETTING_SPEED_MAX) {
                game->setting.zombie_speed = SETTING_SPEED_MIN;
            }
            zomwar_sound(game, tones_click);
            break;
        case SETTING_ITEM_SOUND:
            game->setting.silent = !game->setting.silent;
            if (game->setting.silent) {
                audio_stop(&game->audio);
            }
            zomwar_sound(game, tones_click);
            break;
        default:
            zomwar_setting_write(game);
            zomwar_enter_menu(game);
            zomwar_sound(game, tones_startup);
            break;
    }
}

static void zomwar_handle_sub_setting_input(zomwar_game_t *game, uint8_t pressed) {
    uint8_t lane = game->sub_item;

    if ((pressed & (GAME_INPUT_UP | GAME_INPUT_DOWN)) != 0u) {
        game->sub_item = zomwar_menu_step(game->sub_item, SETTING_SUB_ITEM_EXIT + 1u, pressed);
        zomwar_sound(game, tones_click);
        return;
    }
    if ((pressed & GAME_INPUT_MODE) == 0u) {
        return;
    }
    if (lane >= SETTING_SUB_ITEM_EXIT) {
        zomwar_setting_write(game);
        game->screen = ZOMWAR_SCREEN_SETTING;
        zomwar_sound(game, tones_startup);
        return;
    }
    if (game->screen == ZOMWAR_SCREEN_SETTING_CAR) {
        game->setting.num_car ^= (uint8_t)(1u << lane);
    } else {
        /* Cycle the tombstone count of this lane: 0 -> 1 -> 2 -> 0. */
        uint8_t count = (uint8_t)((zomwar_lane_tombstones(game, lane) + 1u) % 3u);

        game->setting.tombstone_lane_1 &= (uint8_t) ~(1u << lane);
        game->setting.tombstone_lane_2 &= (uint8_t) ~(1u << lane);
        if (count >= 1u) {
            game->setting.tombstone_lane_1 |= (uint8_t)(1u << lane);
        }
        if (count == 2u) {
            game->setting.tombstone_lane_2 |= (uint8_t)(1u << lane);
        }
    }
    zomwar_sound(game, tones_click);
}

/*----------------------------------------------------------------------------------------------
 * Drawing
 *--------------------------------------------------------------------------------------------*/
static void zomwar_draw_gunner(const zomwar_game_t *game) {
    if (!game->gunner_visible) {
        return;
    }
    gfx_draw_bitmap_rows(GUNNER_AXIS_X, (int16_t)game->gunner_y - 10,
                         (game->gunner_frame == 2u) ? zomwar_gunner_ii : zomwar_gunner_i,
                         GUNNER_SIZE_BITMAP_X, GUNNER_SIZE_BITMAP_Y, true);
}

static void zomwar_draw_bullets(const zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_BULLET_NUMBER; index++) {
        const zomwar_bullet_t *bullet = &game->bullets[index];

        if (bullet->x != 0u) {
            gfx_draw_bitmap_rows(bullet->x, bullet->y, zomwar_bullet, BULLET_SIZE_BITMAP_X,
                                 BULLET_SIZE_BITMAP_Y, true);
        }
    }
}

static void zomwar_draw_zombies(const zomwar_game_t *game) {
    static const uint8_t *const frames[3] = {zomwar_zombie_i, zomwar_zombie_ii, zomwar_zombie_iii};

    for (uint8_t index = 0u; index < ZOMWAR_ZOMBIE_NUMBER; index++) {
        const zomwar_zombie_t *zombie = &game->zombies[index];

        if (zombie->visible && (zombie->frame >= 1u) && (zombie->frame <= 3u)) {
            gfx_draw_bitmap_rows(zombie->x, zombie->y, frames[zombie->frame - 1u],
                                 ZOMBIE_SIZE_BITMAP_X, ZOMBIE_SIZE_BITMAP_Y, true);
        }
    }
}

static void zomwar_draw_cars(const zomwar_game_t *game) {
    static const uint8_t *const frames[3] = {zomwar_car_i, zomwar_car_ii, zomwar_car_iii};

    for (uint8_t lane = 0u; lane < ZOMWAR_LANE_NUMBER; lane++) {
        const zomwar_car_t *car = &game->cars[lane];

        if (car->visible && (car->frame >= 1u) && (car->frame <= 3u)) {
            gfx_draw_bitmap_rows(car->x, zomwar_lane_y[lane], frames[car->frame - 1u],
                                 CAR_SIZE_BITMAP_X, CAR_SIZE_BITMAP_Y, true);
        }
    }
}

static void zomwar_draw_tombstones(const zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_TOMBSTONE_NUMBER; index++) {
        const zomwar_tombstone_t *tombstone = &game->tombstones[index];

        if (tombstone->active) {
            gfx_draw_bitmap_rows(tombstone->x, zomwar_lane_y[index % ZOMWAR_LANE_NUMBER],
                                 zomwar_tombstone, TOMBSTONE_SIZE_BITMAP_X,
                                 TOMBSTONE_SIZE_BITMAP_Y, true);
        }
    }
}

static void zomwar_draw_bangs(const zomwar_game_t *game) {
    for (uint8_t index = 0u; index < ZOMWAR_BANG_NUMBER; index++) {
        const zomwar_bang_t *bang = &game->bangs[index];

        switch (bang->frame) {
            case 1u:
                gfx_draw_bitmap_rows(bang->x, bang->y, zomwar_bang_i, BANG_SIZE_BITMAP_I_X,
                                     BANG_SIZE_BITMAP_I_Y, true);
                break;
            case 2u:
                gfx_draw_bitmap_rows(bang->x, bang->y, zomwar_bang_ii, BANG_SIZE_BITMAP_II_X,
                                     BANG_SIZE_BITMAP_II_Y, true);
                break;
            case 3u:
                gfx_draw_bitmap_rows(bang->x, bang->y, zomwar_bang_iii, BANG_SIZE_BITMAP_III_X,
                                     BANG_SIZE_BITMAP_III_Y, true);
                break;
            default:
                break;
        }
    }
}

static void zomwar_draw_play(const zomwar_game_t *game) {
    /* Frame and HUD */
    gfx_draw_text_at(8, 55, "Wave:", 1u, true);
    gfx_draw_number_at(38, 55, game->wave_level, 1u, true);
    gfx_draw_text_at(64, 55, "Score:", 1u, true);
    gfx_draw_number_at(100, 55, game->play_score, 1u, true);
    gfx_draw_line(0, ZOMWAR_LCD_HEIGHT - 11, ZOMWAR_LCD_WIDTH, ZOMWAR_LCD_HEIGHT - 11, true);
    gfx_draw_rect(0u, 0u, 128u, 64u, true);

    zomwar_draw_gunner(game);
    zomwar_draw_bullets(game);
    zomwar_draw_zombies(game);
    zomwar_draw_cars(game);
    zomwar_draw_tombstones(game);
    zomwar_draw_bangs(game);

    /* Grass under every lane */
    for (uint8_t lane = 0u; lane < ZOMWAR_LANE_NUMBER; lane++) {
        int16_t grass_y = (int16_t)zomwar_lane_y[lane] + 9;

        for (int16_t x = 0; x < ZOMWAR_LCD_WIDTH; x += 5) {
            gfx_draw_line(x, grass_y, x + 2, grass_y, true);
        }
    }
    if (game->wave_warning_active &&
        (((game->wave_warning_timer / BORDER_WARNING_BLINK_RATE) % 2u) == 0u)) {
        gfx_draw_bitmap_rows((ZOMWAR_LCD_WIDTH - BORDER_SIZE_BITMAP_WARNING_X) / 2,
                             (54 - BORDER_SIZE_BITMAP_WARNING_Y) / 2, zomwar_warning,
                             BORDER_SIZE_BITMAP_WARNING_X, BORDER_SIZE_BITMAP_WARNING_Y, true);
    }
}

static void zomwar_draw_rip(void) {
    gfx_draw_bitmap_rows(0, 0, zomwar_tomb_rip, ZOMWAR_LCD_WIDTH, ZOMWAR_LCD_HEIGHT, true);
    gfx_draw_bitmap_rows(-2, 4, zomwar_branch_left, 50, 17, true);
    gfx_draw_bitmap_rows(85, 8, zomwar_branch_right, 50, 17, true);
    gfx_draw_bitmap_rows(0, 0, zomwar_grass, 64, 64, true);
    gfx_draw_bitmap_rows(ZOMWAR_LCD_WIDTH / 2, 0, zomwar_grass, 64, 64, true);
}

static void zomwar_draw_game_over(const zomwar_game_t *game) {
    gfx_draw_round_rect(29, 0, 70, 54, 18, true);
    gfx_fill_rect(29u, 33u, 21u, 21u, false);
    gfx_draw_line(29, 32, 29, 52, true);
    gfx_fill_rect(78u, 33u, 21u, 21u, false);
    gfx_fill_rect(50u, 53u, 28u, 1u, false);
    gfx_draw_line(98, 32, 98, 52, true);
    gfx_draw_line(29, 52, 98, 52, true);
    gfx_draw_bitmap_rows(60, 3, zomwar_skull, 9, 8, true);
    gfx_draw_line(32, 11, 95, 11, true);
    gfx_draw_text_at(40, 13, "GAME", 2u, true);
    gfx_draw_text_at(40, 29, "OVER", 2u, true);
    gfx_draw_text_at(34, 44, "Score:", 1u, true);
    gfx_draw_number_at(72, 44, game->score.score_now, 1u, true);
    gfx_draw_round_rect(2, 54, 40, 10, 2, true);
    gfx_draw_text_at(7, 55, "Retry", 1u, true);
    gfx_draw_round_rect(44, 54, 40, 10, 2, true);
    gfx_draw_text_at(53, 55, "Rank", 1u, true);
    gfx_draw_round_rect(86, 54, 40, 10, 2, true);
    gfx_draw_text_at(94, 55, "Home", 1u, true);
}

static void zomwar_draw_menu(const zomwar_game_t *game) {
    gfx_draw_text_at(30, 0, "ZOMWAR", 2u, true);
    gfx_draw_text_at(23, 17, zomwar_menu_items[game->menu_item], 1u, true);
    gfx_draw_bitmap_rows(60, ZOMWAR_LCD_HEIGHT - 22, zomwar_tombstone, 8, 10, true);
    for (int16_t x = 0; x < 128; x += 5) {
        gfx_draw_line(x, ZOMWAR_LCD_HEIGHT - 13, x + 2, ZOMWAR_LCD_HEIGHT - 13, true);
    }
    zomwar_draw_bullets(game);
    zomwar_draw_gunner(game);
    zomwar_draw_zombies(game);
    zomwar_draw_bangs(game);
}

/* Draws one setting row; returns the text color to use inside it. */
static bool zomwar_draw_setting_frame(int16_t y, int16_t height, int16_t radius, bool selected) {
    if (selected) {
        gfx_fill_round_rect(0, y, SETTING_FRAMES_SIZE_W, height, radius, true);
    } else {
        gfx_draw_round_rect(0, y, SETTING_FRAMES_SIZE_W, height, radius, true);
    }
    return !selected;
}

static void zomwar_draw_bracket_value(int16_t x, int16_t y, uint8_t value, bool color) {
    gfx_draw_text_at(x, y, "[", 1u, color);
    gfx_draw_number_at(x + 6, y, value, 1u, color);
    gfx_draw_text_at(x + ((value >= 10u) ? 18 : 12), y, "]", 1u, color);
}

static void zomwar_draw_setting(const zomwar_game_t *game) {
    for (uint8_t item = 0u; item < SETTING_ITEM_NUMBER; item++) {
        int16_t frame_y = SETTING_FRAMES_AXIS_Y_1 + SETTING_FRAMES_STEP * (int16_t)item;
        int16_t text_y = frame_y + 2;
        bool color = zomwar_draw_setting_frame(frame_y, SETTING_FRAMES_SIZE_H,
                                               SETTING_FRAMES_SIZE_R, item == game->setting_item);
        uint8_t count = 0u;

        switch (item) {
            case SETTING_ITEM_CARS:
                for (uint8_t lane = 0u; lane < ZOMWAR_LANE_NUMBER; lane++) {
                    count = (uint8_t)(count + ((game->setting.num_car >> lane) & 1u));
                }
                gfx_draw_text_at(2, text_y, "Cars", 1u, color);
                zomwar_draw_bracket_value(104, text_y, count, color);
                break;
            case SETTING_ITEM_TOMBSTONES:
                for (uint8_t lane = 0u; lane < ZOMWAR_LANE_NUMBER; lane++) {
                    count = (uint8_t)(count + zomwar_lane_tombstones(game, lane));
                }
                gfx_draw_text_at(2, text_y, "Tombstones", 1u, color);
                zomwar_draw_bracket_value((count >= 10u) ? 98 : 104, text_y, count, color);
                break;
            case SETTING_ITEM_SPEED:
                gfx_draw_text_at(2, text_y, "Zombies speed", 1u, color);
                zomwar_draw_bracket_value(104, text_y, game->setting.zombie_speed, color);
                break;
            case SETTING_ITEM_SOUND:
                gfx_draw_text_at(2, text_y, "Sound", 1u, color);
                gfx_draw_bitmap_rows(110, text_y,
                                     game->setting.silent ? zomwar_speaker_2 : zomwar_speaker_1, 7,
                                     7, color);
                break;
            default:
                gfx_draw_text_at(45, text_y, " EXIT ", 1u, color);
                break;
        }
    }
}

static void zomwar_draw_sub_setting(const zomwar_game_t *game) {
    bool cars = game->screen == ZOMWAR_SCREEN_SETTING_CAR;

    for (uint8_t item = 0u; item <= SETTING_SUB_ITEM_EXIT; item++) {
        int16_t frame_y = SETTING_SUB_FRAMES_Y_1 + SETTING_SUB_FRAMES_STEP * (int16_t)item;
        bool color = zomwar_draw_setting_frame(frame_y, SETTING_SUB_FRAMES_H, SETTING_SUB_FRAMES_R,
                                               item == game->sub_item);

        if (item >= SETTING_SUB_ITEM_EXIT) {
            gfx_draw_text_at(45, frame_y + 1, " EXIT ", 1u, color);
            continue;
        }
        gfx_draw_text_at(2, frame_y + 1, cars ? "Car " : "Lane ", 1u, color);
        gfx_draw_number_at(cars ? 26 : 32, frame_y + 1, item + 1u, 1u, color);
        zomwar_draw_bracket_value(104, frame_y + 1,
                                  cars ? (uint8_t)((game->setting.num_car >> item) & 1u)
                                       : zomwar_lane_tombstones(game, item),
                                  color);
    }
}

static void zomwar_draw_rank_score(int16_t x, int16_t y, uint16_t score) {
    /* Center the number on the tombstone, as the original did. */
    int16_t offset = (score < 10u) ? 12 : (score < 100u) ? 9 : (score < 1000u) ? 6 : 3;

    gfx_draw_number_at(x + offset, y, score, 1u, false);
}

static void zomwar_draw_rank(const zomwar_game_t *game) {
    gfx_draw_bitmap_rows(0, 0, zomwar_spiderweb_l, 16, 16, true);
    gfx_draw_bitmap_rows(110, 0, zomwar_spiderweb_r, 16, 16, true);
    for (uint8_t index = 0u; index < ZOMWAR_SPIDER_COUNT; index++) {
        int16_t thread_x = (int16_t)zomwar_spider_x[index] + SPIDER_THREAD_COL;

        if (game->spider_y[index] > 0) {
            gfx_draw_line(thread_x, 0, thread_x, game->spider_y[index], true);
        }
        gfx_draw_bitmap_rows(zomwar_spider_x[index], game->spider_y[index], zomwar_spider, 16, 16,
                             true);
    }
    gfx_draw_text_at(55, 28, "1st", 1u, true);
    gfx_draw_bitmap_rows(50, 38, zomwar_tombstone_rank, 30, 22, true);
    zomwar_draw_rank_score(50, 45, game->score.score_1st);
    gfx_draw_text_at(15, 30, "2nd", 1u, true);
    gfx_draw_bitmap_rows(10, 40, zomwar_tombstone_rank, 30, 22, true);
    zomwar_draw_rank_score(10, 47, game->score.score_2nd);
    gfx_draw_text_at(95, 32, "3rd", 1u, true);
    gfx_draw_bitmap_rows(90, 42, zomwar_tombstone_rank, 30, 22, true);
    zomwar_draw_rank_score(90, 49, game->score.score_3rd);
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void zomwar_game_init(void *context, uint32_t seed) {
    zomwar_game_t *game = (zomwar_game_t *)context;

    if (game == NULL) {
        return;
    }
    memset(game, 0, sizeof(*game));
    audio_player_init(&game->audio);
    game->random_state = (seed == 0u) ? 0x5A4F4D57u : seed;
    zomwar_setting_read(game);
    zomwar_score_read(game);
    zomwar_enter_menu(game);
}

void zomwar_game_deinit(void *context) {
    zomwar_game_t *game = (zomwar_game_t *)context;

    if (game != NULL) {
        audio_stop(&game->audio);
    }
}

void zomwar_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms) {
    zomwar_game_t *game = (zomwar_game_t *)context;
    uint8_t pressed;
    uint8_t released;

    if (game == NULL) {
        return;
    }
    pressed = (uint8_t)(input_state & ~game->input_previous);
    released = (uint8_t)(game->input_previous & ~input_state);
    game->input_previous = input_state;
    audio_update(&game->audio, elapsed_ms);

    switch (game->screen) {
        case ZOMWAR_SCREEN_MENU:
            zomwar_handle_menu_input(game, pressed);
            if (game->screen != ZOMWAR_SCREEN_MENU) {
                break;
            }
            game->tick_ms = (uint16_t)(game->tick_ms + elapsed_ms);
            while (game->tick_ms >= ZOMWAR_TICK_MS) {
                game->tick_ms = (uint16_t)(game->tick_ms - ZOMWAR_TICK_MS);
                zomwar_update_menu_tick(game);
            }
            break;

        case ZOMWAR_SCREEN_PLAY:
            if ((pressed & GAME_INPUT_MODE) != 0u) {
                zomwar_bullet_shoot(game);
            }
            game->tick_ms = (uint16_t)(game->tick_ms + elapsed_ms);
            while ((game->tick_ms >= ZOMWAR_TICK_MS) && (game->screen == ZOMWAR_SCREEN_PLAY)) {
                game->tick_ms = (uint16_t)(game->tick_ms - ZOMWAR_TICK_MS);
                zomwar_update_play_tick(game, input_state);
            }
            break;

        case ZOMWAR_SCREEN_RIP:
            game->state_ms = (uint16_t)(game->state_ms + elapsed_ms);
            if (game->state_ms >= ZOMWAR_RIP_MS) {
                zomwar_enter_game_over(game);
            }
            break;

        case ZOMWAR_SCREEN_GAME_OVER:
            /* Buttons left to right as you face the OLED: Retry, Rank, Home. */
            if ((pressed & GAME_INPUT_MODE) != 0u) {
                zomwar_score_write(game);
                zomwar_enter_menu(game);
                zomwar_sound(game, tones_click);
            } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
                zomwar_score_write(game);
                zomwar_enter_play(game);
                zomwar_sound(game, tones_click);
            } else if ((released & GAME_INPUT_UP) != 0u) {
                zomwar_score_write(game);
                zomwar_enter_rank(game);
            }
            break;

        case ZOMWAR_SCREEN_SETTING:
            zomwar_handle_setting_input(game, pressed);
            break;

        case ZOMWAR_SCREEN_SETTING_CAR:
        case ZOMWAR_SCREEN_SETTING_TOMBSTONE:
            zomwar_handle_sub_setting_input(game, pressed);
            break;

        case ZOMWAR_SCREEN_RANK:
            if (((pressed & GAME_INPUT_MODE) != 0u) ||
                ((released & (GAME_INPUT_UP | GAME_INPUT_DOWN)) != 0u)) {
                zomwar_enter_menu(game);
                zomwar_sound(game, tones_click);
                break;
            }
            game->state_ms = (uint16_t)(game->state_ms + elapsed_ms);
            while (game->state_ms >= ZOMWAR_SPIDER_UPDATE_MS) {
                game->state_ms = (uint16_t)(game->state_ms - ZOMWAR_SPIDER_UPDATE_MS);
                zomwar_update_rank_animation(game);
            }
            break;

        default:
            zomwar_enter_menu(game);
            break;
    }
}

void zomwar_game_draw(const void *context) {
    const zomwar_game_t *game = (const zomwar_game_t *)context;

    gfx_clear();
    if (game == NULL) {
        return;
    }
    switch (game->screen) {
        case ZOMWAR_SCREEN_MENU:
            zomwar_draw_menu(game);
            break;
        case ZOMWAR_SCREEN_PLAY:
            zomwar_draw_play(game);
            break;
        case ZOMWAR_SCREEN_RIP:
            zomwar_draw_rip();
            break;
        case ZOMWAR_SCREEN_GAME_OVER:
            zomwar_draw_game_over(game);
            break;
        case ZOMWAR_SCREEN_SETTING:
            zomwar_draw_setting(game);
            break;
        case ZOMWAR_SCREEN_SETTING_CAR:
        case ZOMWAR_SCREEN_SETTING_TOMBSTONE:
            zomwar_draw_sub_setting(game);
            break;
        case ZOMWAR_SCREEN_RANK:
            zomwar_draw_rank(game);
            break;
        default:
            break;
    }
}

bool zomwar_game_wants_menu(const void *context) {
    return ((const zomwar_game_t *)context)->return_to_menu;
}
