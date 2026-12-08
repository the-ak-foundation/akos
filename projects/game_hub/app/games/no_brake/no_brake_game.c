/**
 ******************************************************************************
 * @file    no_brake_game.c
 * @brief   No Brake game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

/*
 * Port of No Brake (https://github.com/tranTrungDung05/Project-NoBraKe, MIT, Copyright (c) 2022
 * AK Foundation). The original runs the car, track and obstacles as AK tasks chained from one
 * 35 ms display timer; here the same chain runs in one 35 ms game tick. The road keeps only the
 * curve offset of each segment boundary, because their depths are evenly spaced. Best scores and
 * the difficulty are kept in EEPROM.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "no_brake_game.h"

#include <stddef.h>
#include <string.h>

#include "eeprom.h"
#include "game_input.h"
#include "graphics.h"
#include "no_brake_bitmap.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define NB_LCD_W (128)
#define NB_LCD_H (64)

#define NB_TICK_MS        (35u)
#define NB_FRAMES_PER_SEC ((1000u + NB_TICK_MS - 1u) / NB_TICK_MS)
#define NB_COUNTDOWN      (3u * NB_FRAMES_PER_SEC)
#define NB_FINISH_ANIM_MS (120u)

/* Track */
#define NB_SEGMENT_LENGTH  (200)
#define NB_TRACK_LENGTH    (60000L)
#define NB_ROAD_WIDTH      (1560L)
#define NB_HORIZON_Y       (18)
#define NB_CAMERA_BACKSET  (900L)
#define NB_CAMERA_VERTICAL (45600L)
#define NB_LANE_COUNT      (3)
#define NB_CURVE_LUT_SIZE  (16u)
#define NB_CURVE_GAIN      (2)

/* Car */
#define NB_CAR_W              (24)
#define NB_CAR_H              (24)
#define NB_BASE_STEER_STEP    (4)
#define NB_MIN_STEER_STEP     (1)
#define NB_SPEED_MAX          (180)
#define NB_CLOSE_PASS_SPEED   (110)
#define NB_CLOSE_PASS_GAP     (9)
#define NB_MAX_COMBO          (5u)
#define NB_CLOSE_PASS_POINTS  (250u)
#define NB_CAR_X              ((NB_LCD_W - NB_CAR_W) / 2)
#define NB_CAR_Y              (40)
#define NB_CAR_CONTACT_Y      (NB_CAR_Y + NB_CAR_H - 4)

/* Obstacles */
#define NB_OBSTACLE_W        (16)
#define NB_OBSTACLE_H        (12)
#define NB_OBSTACLE_HIT_HALF (6)
#define NB_ENCOUNTER_DEPTH \
    (NB_CAMERA_VERTICAL / (NB_CAR_CONTACT_Y - NB_HORIZON_Y) - NB_CAMERA_BACKSET)

/* Menu */
#define NB_MENU_ITEMS       (4u)
#define NB_MENU_VISIBLE     (3u)
#define NB_MENU_ITEM_HEIGHT (22)

/* EEPROM: after Zomwar (0x0010, 0x0100), Cat vs Dog (0x0200), Eleven Meter (0x0300) and Mini
 * Clock (0x0400 - 0x04FF). */
#define NB_EEPROM_ADDR  (0x0500u)
#define NB_EEPROM_MAGIC (0x6E62726Bu)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/
enum {
    NB_CRASH_NONE = 0,
    NB_CRASH_OFF_ROAD,
    NB_CRASH_TRAFFIC,
};

enum {
    NB_OBSTACLE_STONE = 0,
    NB_OBSTACLE_BARRIER,
    NB_OBSTACLE_CAR,
    NB_OBSTACLE_TYPE_COUNT,
};

enum {
    NB_RACE_PLAY = 0,
    NB_RACE_FINISHING,
    NB_RACE_COUNTDOWN,
    NB_RACE_CRASHING,
};

typedef struct {
    int16_t x;
    int16_t z;
    int16_t X;
    int16_t Y;
    int16_t W;
} nb_line_t;

/*==================================================================================================
*                                         LOCAL CONSTANTS
==================================================================================================*/
static const uint16_t nb_tree_gaps[] = {520u, 760u, 610u, 900u, 570u, 700u};
static const int8_t nb_tree_sides[] = {-1, 1, 1, -1, -1, 1};
static const int8_t nb_curve_lut[NB_CURVE_LUT_SIZE] = {0,  7,  10, 8,  3,  -7, -11, -8,
                                                       0,  9,  13, 6,  -5, -12, -9, 4};
static const uint16_t nb_time_limit_s[] = {90u, 70u, 60u};
static const uint8_t nb_length_percent[] = {75u, 75u, 100u};
static const uint8_t nb_spacing_segments[] = {22u, 12u, 8u};

static const char *const nb_menu_names[NB_MENU_ITEMS] = {"Play", "Settings", "Charts", "Exit"};
static const uint8_t *const nb_menu_icons[NB_MENU_ITEMS] = {
    no_brake_menu_play, no_brake_menu_settings, no_brake_menu_charts, no_brake_menu_exit};

/* Compact silhouettes keep each obstacle type recognizable near the horizon (6 x 4). */
static const uint8_t nb_distant_sprites[NB_OBSTACLE_TYPE_COUNT][4] = {
    {0x60, 0xD0, 0xBC, 0x78},
    {0xFC, 0xAC, 0xFC, 0x48},
    {0x78, 0x48, 0xFC, 0xCC},
};

static const Tone_TypeDef nb_tones_click[] = {{2000u, 2u}, {0u, 0u}};
static const Tone_TypeDef nb_tones_start_light[] = {{1050u, 10u}, {0u, 0u}};
static const Tone_TypeDef nb_tones_start_signal[] = {{2200u, 15u}, {0u, 0u}};
static const Tone_TypeDef nb_tones_close_pass[] = {{1420u, 4u}, {2090u, 6u}, {0u, 0u}};
static const Tone_TypeDef nb_tones_impact[] = {{490u, 3u}, {245u, 5u}, {0u, 2u},
                                               {310u, 4u}, {155u, 16u}, {0u, 0u}};
static const Tone_TypeDef nb_tones_timeout[] = {{800u, 12u}, {0u, 5u}, {480u, 18u}, {0u, 0u}};
static const Tone_TypeDef nb_tones_finish[] = {{784u, 7u}, {0u, 2u}, {1047u, 7u}, {0u, 2u},
                                               {1319u, 7u}, {1568u, 24u}, {0u, 0u}};

/*==================================================================================================
*                                        PRIVATE FUNCTIONS
==================================================================================================*/

/*----------------------------------------------------------------------------------------------
 * Helpers
 *--------------------------------------------------------------------------------------------*/
static uint8_t nb_random(no_brake_game_t *game, uint8_t max) {
    uint32_t x = game->random_state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->random_state = x;
    return (max == 0u) ? 0u : (uint8_t)(x % max);
}

static void nb_sound(no_brake_game_t *game, const Tone_TypeDef *tones) {
    audio_play_sequence(&game->audio, tones);
}

static void nb_fill(int16_t x, int16_t y, int16_t w, int16_t h, bool on) {
    if (x < 0) {
        w = (int16_t)(w + x);
        x = 0;
    }
    if (y < 0) {
        h = (int16_t)(h + y);
        y = 0;
    }
    if ((x + w) > NB_LCD_W) {
        w = (int16_t)(NB_LCD_W - x);
    }
    if ((y + h) > NB_LCD_H) {
        h = (int16_t)(NB_LCD_H - y);
    }
    if ((w > 0) && (h > 0)) {
        gfx_fill_rect((uint8_t)x, (uint8_t)y, (uint8_t)w, (uint8_t)h, on);
    }
}

static void nb_hline(int16_t x, int16_t y, int16_t w) {
    if (w > 0) {
        gfx_draw_line(x, y, (int16_t)(x + w - 1), y, true);
    }
}

static int16_t nb_text(int16_t x, int16_t y, const char *text, uint8_t size, bool on) {
    gfx_draw_text_at(x, y, text, size, on);
    return (int16_t)(x + (int16_t)strlen(text) * 6 * size);
}

static int16_t nb_number(int16_t x, int16_t y, uint32_t value, uint8_t size) {
    int16_t digits = 1;

    gfx_draw_number_at(x, y, (int32_t)value, size, true);
    while (value >= 10u) {
        value /= 10u;
        digits++;
    }
    return (int16_t)(x + digits * 6 * size);
}

/*----------------------------------------------------------------------------------------------
 * Record
 *--------------------------------------------------------------------------------------------*/
static void nb_record_read(no_brake_game_t *game) {
    if (!eeprom_read(NB_EEPROM_ADDR, &game->record, sizeof(game->record)) ||
        (game->record.magic != NB_EEPROM_MAGIC) || (game->record.difficulty > 2u)) {
        memset(&game->record, 0, sizeof(game->record));
        game->record.magic = NB_EEPROM_MAGIC;
        game->record.difficulty = 1u;
    }
}

static void nb_record_write(const no_brake_game_t *game) {
    (void)eeprom_write(NB_EEPROM_ADDR, &game->record, sizeof(game->record));
}

/*----------------------------------------------------------------------------------------------
 * Track
 *--------------------------------------------------------------------------------------------*/
static int16_t nb_line_z(const no_brake_game_t *game, uint8_t index) {
    return (int16_t)(game->line_z0 + (int16_t)index * NB_SEGMENT_LENGTH);
}

static void nb_project_line(const no_brake_game_t *game, nb_line_t *line) {
    const int32_t camera_distance = (int32_t)line->z + NB_CAMERA_BACKSET;

    line->X = (int16_t)(NB_LCD_W / 2 +
                        ((int32_t)line->x * 58L - (int32_t)game->track.cam_x * 1350L) /
                            camera_distance);
    line->Y = (int16_t)(NB_HORIZON_Y + NB_CAMERA_VERTICAL / camera_distance);
    line->W = (int16_t)((NB_ROAD_WIDTH * 58L) / camera_distance);
}

static int16_t nb_depth_at_y(const no_brake_game_t *game, int16_t y) {
    int32_t depth;

    if (y <= NB_HORIZON_Y) {
        return nb_line_z(game, NO_BRAKE_VISIBLE_LINES - 1u);
    }
    depth = NB_CAMERA_VERTICAL / (y - NB_HORIZON_Y) - NB_CAMERA_BACKSET;
    if (depth < 0) {
        depth = 0;
    } else if (depth > 32767) {
        depth = 32767;
    }
    return (int16_t)depth;
}

static void nb_project_at_depth(const no_brake_game_t *game, int32_t depth, nb_line_t *line) {
    const int16_t first_z = game->line_z0;
    const int16_t last_z = nb_line_z(game, NO_BRAKE_VISIBLE_LINES - 1u);

    if (depth < 0) {
        depth = 0;
    } else if (depth > last_z) {
        depth = last_z;
    }
    line->x = 0;
    if ((first_z != 0) && (depth <= first_z)) {
        line->x = (int16_t)((int32_t)game->line_x[0] * depth / first_z);
    } else if (depth > first_z) {
        const uint8_t near = (uint8_t)((depth - first_z - 1) / NB_SEGMENT_LENGTH);
        const int16_t near_x = game->line_x[near];
        const int16_t far_x = game->line_x[near + 1u];

        line->x = (int16_t)(near_x + ((int32_t)(far_x - near_x) * (depth - nb_line_z(game, near))) /
                                         NB_SEGMENT_LENGTH);
    }
    line->z = (int16_t)depth;
    nb_project_line(game, line);
}

static int16_t nb_lane_center_x(const nb_line_t *line, uint8_t lane) {
    const int16_t left = (int16_t)(line->X - line->W);

    if (lane >= NB_LANE_COUNT) {
        lane = NB_LANE_COUNT - 1u;
    }
    return (int16_t)(left + ((int32_t)line->W * ((lane * 2u) + 1u)) / NB_LANE_COUNT);
}

/* Sample the curve from the camera to each segment boundary. Integrating the partial first
 * segment keeps bends continuous as the camera advances. */
static void nb_update_view(no_brake_game_t *game) {
    int32_t road_x = 0;
    int32_t road_slope = 0;
    const int32_t start_segment = game->track.pos / NB_SEGMENT_LENGTH;
    int16_t step = (int16_t)(NB_SEGMENT_LENGTH - game->track.pos % NB_SEGMENT_LENGTH);
    uint8_t curve_ring = (uint8_t)((start_segment / 7) % NB_CURVE_LUT_SIZE);
    uint8_t curve_step = (uint8_t)(start_segment % 7);
    nb_line_t player_line;

    game->track.cam_x = (int16_t)(game->car.x + NB_CAR_W / 2 - NB_LCD_W / 2);
    game->line_z0 = step;
    for (uint8_t i = 0u; i < NO_BRAKE_VISIBLE_LINES; ++i) {
        const int16_t curve = (int16_t)(nb_curve_lut[curve_ring] * NB_CURVE_GAIN);
        const int32_t slope_change = ((int32_t)curve * 256L * step) / NB_SEGMENT_LENGTH;

        road_x += (road_slope + slope_change / 2) * step / NB_SEGMENT_LENGTH;
        road_slope += slope_change;
        game->line_x[i] = (int16_t)(road_x / 256);
        step = NB_SEGMENT_LENGTH;
        if (++curve_step == 7u) {
            curve_step = 0u;
            curve_ring = (uint8_t)((curve_ring + 1u) % NB_CURVE_LUT_SIZE);
        }
    }

    nb_project_at_depth(game, nb_depth_at_y(game, NB_CAR_CONTACT_Y), &player_line);
    game->track.player_center_x = player_line.X;
    game->track.player_half_width = (int16_t)(player_line.W + 6);
}

static void nb_push_tree(no_brake_game_t *game) {
    no_brake_tree_t *tree = &game->trees[game->tree_tail];

    tree->z = game->next_tree_z;
    tree->side = nb_tree_sides[game->tree_pattern];
    tree->active = 1u;
    game->tree_tail = (uint8_t)((game->tree_tail + 1u) % NO_BRAKE_TREE_COUNT);
    if (game->tree_visible < NO_BRAKE_TREE_COUNT) {
        game->tree_visible++;
    } else {
        game->tree_head = (uint8_t)((game->tree_head + 1u) % NO_BRAKE_TREE_COUNT);
    }
    game->next_tree_z += nb_tree_gaps[game->tree_pattern];
    game->tree_pattern =
        (uint8_t)((game->tree_pattern + 1u) % (sizeof(nb_tree_gaps) / sizeof(nb_tree_gaps[0])));
}

static void nb_update_trees(no_brake_game_t *game) {
    const int16_t last_z = nb_line_z(game, NO_BRAKE_VISIBLE_LINES - 1u);

    for (uint8_t i = 0u; i < NO_BRAKE_TREE_COUNT; ++i) {
        game->trees[i].size = 0u;
    }
    while ((game->tree_visible > 0u) && (game->trees[game->tree_head].z < game->track.pos)) {
        game->trees[game->tree_head].active = 0u;
        game->tree_head = (uint8_t)((game->tree_head + 1u) % NO_BRAKE_TREE_COUNT);
        game->tree_visible--;
    }
    while (game->tree_visible < NO_BRAKE_TREE_COUNT) {
        nb_push_tree(game);
    }

    for (uint8_t i = 0u; i < NO_BRAKE_TREE_COUNT; ++i) {
        no_brake_tree_t *tree = &game->trees[i];
        int32_t depth;
        nb_line_t line;

        if ((tree->active == 0u) || (tree->z < game->track.pos)) {
            continue;
        }
        depth = tree->z - game->track.pos;
        if (depth > last_z) {
            continue;
        }
        nb_project_at_depth(game, depth, &line);
        if (line.Y >= NB_LCD_H) {
            continue;
        }
        tree->x = (int16_t)(line.X + tree->side * (line.W + line.W / 4 + 8));
        tree->y = line.Y;
        tree->size = (uint8_t)(4 + (line.Y - NB_HORIZON_Y) / 2);
    }
}

/*----------------------------------------------------------------------------------------------
 * Obstacles
 *--------------------------------------------------------------------------------------------*/
static void nb_push_obstacle(no_brake_game_t *game, int32_t z) {
    no_brake_obstacle_t *obstacle = &game->obstacles[game->obstacle_tail];

    obstacle->z = z;
    obstacle->lane = nb_random(game, NB_LANE_COUNT);
    obstacle->type = nb_random(game, NB_OBSTACLE_TYPE_COUNT);
    obstacle->active = 1u;
    obstacle->encountered = false;
    game->obstacle_tail = (uint8_t)((game->obstacle_tail + 1u) % NO_BRAKE_OBSTACLE_COUNT);
    if (game->obstacle_visible < NO_BRAKE_OBSTACLE_COUNT) {
        game->obstacle_visible++;
    } else {
        game->obstacle_head = (uint8_t)((game->obstacle_head + 1u) % NO_BRAKE_OBSTACLE_COUNT);
    }
}

static void nb_fill_obstacles(no_brake_game_t *game) {
    const uint8_t target = (game->record.difficulty == 2u) ? 2u : 1u;

    while ((game->obstacle_visible < target) && (game->next_obstacle_z < game->track.length)) {
        nb_push_obstacle(game, game->next_obstacle_z);
        game->next_obstacle_z +=
            (int32_t)NB_SEGMENT_LENGTH * nb_spacing_segments[game->record.difficulty];
    }
}

static no_brake_obstacle_t *nb_obstacle_at(no_brake_game_t *game, uint8_t index) {
    return &game->obstacles[(game->obstacle_head + index) % NO_BRAKE_OBSTACLE_COUNT];
}

static bool nb_obstacle_take_encounter(no_brake_game_t *game, uint8_t index, int16_t *lane_x) {
    no_brake_obstacle_t *obstacle;
    nb_line_t line;

    if (index >= game->obstacle_visible) {
        return false;
    }
    obstacle = nb_obstacle_at(game, index);
    if (obstacle->encountered || ((obstacle->z - game->track.pos) > NB_ENCOUNTER_DEPTH)) {
        return false;
    }
    obstacle->encountered = true;
    nb_project_at_depth(game, NB_ENCOUNTER_DEPTH, &line);
    *lane_x = nb_lane_center_x(&line, obstacle->lane);
    return true;
}

static void nb_update_obstacles(no_brake_game_t *game) {
    const int16_t last_z = nb_line_z(game, NO_BRAKE_VISIBLE_LINES - 1u);

    while ((game->obstacle_visible > 0u) &&
           ((game->obstacles[game->obstacle_head].z + NB_SEGMENT_LENGTH) < game->track.pos)) {
        game->obstacles[game->obstacle_head].active = 0u;
        game->obstacle_head = (uint8_t)((game->obstacle_head + 1u) % NO_BRAKE_OBSTACLE_COUNT);
        game->obstacle_visible--;
    }
    nb_fill_obstacles(game);

    for (uint8_t i = 0u; i < NO_BRAKE_OBSTACLE_COUNT; ++i) {
        no_brake_obstacle_t *obstacle = &game->obstacles[i];
        const int32_t rel_z = obstacle->z - game->track.pos;
        nb_line_t line;
        int16_t width;

        obstacle->width = 0u;
        if ((obstacle->active == 0u) || (rel_z < 0) || (rel_z > last_z)) {
            continue;
        }
        nb_project_at_depth(game, rel_z, &line);
        if (line.Y >= (NB_LCD_H + NB_OBSTACLE_H)) {
            continue;
        }
        width = (int16_t)(6 + (NB_OBSTACLE_W - 6) * (line.Y - NB_HORIZON_Y) /
                                  (NB_CAR_CONTACT_Y - NB_HORIZON_Y));
        obstacle->width = (uint8_t)((width > NB_OBSTACLE_W) ? NB_OBSTACLE_W : width);
        obstacle->x = nb_lane_center_x(&line, obstacle->lane);
        obstacle->y = line.Y;
    }
}

/*----------------------------------------------------------------------------------------------
 * Car
 *--------------------------------------------------------------------------------------------*/
static void nb_update_steer_step(no_brake_car_t *car) {
    car->hard_steer = (int8_t)(car->speed / 12u);
    car->steer_step = (int8_t)(NB_BASE_STEER_STEP - (car->hard_steer / 4));
    if (car->steer_step < NB_MIN_STEER_STEP) {
        car->steer_step = NB_MIN_STEER_STEP;
    }
}

static void nb_update_speed(no_brake_car_t *car) {
    uint16_t speed = (uint16_t)(car->speed * 2u + car->half_speed);

    if (car->throttle) {
        speed = (uint16_t)(speed + 3u);
        if (speed > (NB_SPEED_MAX * 2)) {
            speed = NB_SPEED_MAX * 2;
        }
    } else {
        speed = (speed > 2u) ? (uint16_t)(speed - 2u) : 0u;
    }
    car->speed = (uint8_t)(speed / 2u);
    car->half_speed = (uint8_t)(speed % 2u);
    car->moving = (car->speed > 0u) || car->throttle;
    nb_update_steer_step(car);
}

static void nb_steer(no_brake_car_t *car, int8_t direction) {
    int16_t position;

    if (car->speed == 0u) {
        return;
    }
    position = (int16_t)(car->x * 2 + car->half_steer + direction * car->steer_step);
    if (position < (-NB_CAR_W * 2)) {
        position = -NB_CAR_W * 2;
    } else if (position > (NB_LCD_W * 2)) {
        position = NB_LCD_W * 2;
    }
    car->x = (int16_t)(position / 2);
    car->half_steer = (int8_t)(position % 2);
}

static bool nb_off_road(const no_brake_game_t *game) {
    const int16_t left = (int16_t)(game->track.player_center_x - game->track.player_half_width);
    const int16_t right = (int16_t)(game->track.player_center_x + game->track.player_half_width);
    const int16_t center = (int16_t)(game->car.x + NB_CAR_W / 2);

    return (center < left) || (center > right);
}

static bool nb_check_traffic(no_brake_game_t *game) {
    no_brake_car_t *car = &game->car;
    const int16_t center = (int16_t)(car->x + NB_CAR_W / 2);
    const int16_t collision_distance = NB_CAR_W / 2 - 5 + NB_OBSTACLE_HIT_HALF;

    for (uint8_t i = 0u; i < game->obstacle_visible; ++i) {
        int16_t lane_x;
        int16_t distance;

        if (!nb_obstacle_take_encounter(game, i, &lane_x)) {
            continue;
        }
        distance = (int16_t)(center - lane_x);
        if (distance < 0) {
            distance = (int16_t)-distance;
        }
        if (distance <= collision_distance) {
            return true;
        }
        if ((distance <= (collision_distance + NB_CLOSE_PASS_GAP)) &&
            (car->speed >= NB_CLOSE_PASS_SPEED)) {
            car->close_passes++;
            if (car->combo < NB_MAX_COMBO) {
                car->combo++;
            }
            car->bonus_points = (uint16_t)(car->bonus_points + NB_CLOSE_PASS_POINTS * car->combo);
        } else {
            car->combo = 0u;
        }
    }
    return false;
}

/*----------------------------------------------------------------------------------------------
 * Race
 *--------------------------------------------------------------------------------------------*/
static uint8_t nb_time_left_s(const no_brake_game_t *game) {
    const uint16_t elapsed_s = (uint16_t)(game->track.elapsed_ms / 1000u);

    return (elapsed_s >= game->track.time_limit_s)
               ? 0u
               : (uint8_t)(game->track.time_limit_s - elapsed_s);
}

static uint8_t nb_progress(const no_brake_game_t *game) {
    if (game->track.length == 0) {
        return 0u;
    }
    return (game->track.pos >= game->track.length)
               ? 100u
               : (uint8_t)(game->track.pos * 100 / game->track.length);
}

static void nb_record_finish(no_brake_game_t *game) {
    const uint16_t elapsed_s = (uint16_t)(game->track.elapsed_ms / 1000u);
    const uint16_t remaining =
        (game->track.time_limit_s > elapsed_s) ? (uint16_t)(game->track.time_limit_s - elapsed_s)
                                               : 0u;
    uint32_t *best = game->record.best;

    game->current_score = (1000u + (uint32_t)remaining * 100u + game->car.bonus_points) *
                          ((uint32_t)game->record.difficulty + 1u);
    for (uint8_t i = 0u; i < NO_BRAKE_SCORE_COUNT; ++i) {
        if ((best[i] != 0u) && (game->current_score <= best[i])) {
            continue;
        }
        for (uint8_t j = NO_BRAKE_SCORE_COUNT - 1u; j > i; --j) {
            best[j] = best[j - 1u];
        }
        best[i] = game->current_score;
        nb_record_write(game);
        break;
    }
}

static void nb_stop_engine(no_brake_game_t *game) {
    if (game->audio.continuous) {
        audio_stop(&game->audio);
    }
}

static void nb_update_engine_sound(no_brake_game_t *game) {
    const no_brake_car_t *car = &game->car;
    const uint8_t gear_span = 48u;

    /* The original mixes a quiet engine note under the cues; the buzzer here plays one tone at a
     * time, so the engine only runs with the throttle held and never cuts a cue short. */
    if (game->audio.sequence != NULL) {
        return;
    }
    if (!car->throttle) {
        nb_stop_engine(game);
        return;
    }
    audio_play_tone(&game->audio,
                    (uint16_t)(175u + (car->speed % gear_span) * 11u + (car->speed / gear_span) * 30u +
                               55u),
                    0u);
}

static void nb_start_race(no_brake_game_t *game) {
    no_brake_car_t *car = &game->car;

    memset(car, 0, sizeof(*car));
    car->x = NB_CAR_X;
    car->y = NB_CAR_Y;
    car->visible = true;
    car->steer_step = NB_BASE_STEER_STEP;

    memset(&game->track, 0, sizeof(game->track));
    game->track.length = (NB_TRACK_LENGTH * nb_length_percent[game->record.difficulty]) / 100;
    game->track.player_center_x = NB_LCD_W / 2;
    game->track.player_half_width = NB_LCD_W / 2;
    game->track.time_limit_s = nb_time_limit_s[game->record.difficulty];
    game->travel_remainder = 0u;
    memset(game->trees, 0, sizeof(game->trees));
    game->tree_head = 0u;
    game->tree_tail = 0u;
    game->tree_visible = 0u;
    game->tree_pattern = 0u;
    game->next_tree_z = NB_SEGMENT_LENGTH * 3;
    while (game->tree_visible < NO_BRAKE_TREE_COUNT) {
        nb_push_tree(game);
    }
    nb_update_view(game);
    nb_update_trees(game);

    memset(game->obstacles, 0, sizeof(game->obstacles));
    game->obstacle_head = 0u;
    game->obstacle_tail = 0u;
    game->obstacle_visible = 0u;
    game->next_obstacle_z = NB_SEGMENT_LENGTH * 10;
    nb_fill_obstacles(game);
    nb_update_obstacles(game);

    game->finish_frame = 0u;
    game->countdown = NB_COUNTDOWN;
    game->go_frames = 0u;
    game->crash_frames = 0u;
    game->bonus_frames = 0u;
    game->displayed_passes = 0u;
    game->tick_ms = 0u;
    game->throttle_hold = true; /* a race always starts from a Mode press: holding it is throttle */
    game->race_state = NB_RACE_COUNTDOWN;
    game->screen = NO_BRAKE_SCREEN_RACE;
    nb_sound(game, nb_tones_start_light);
}

static void nb_stop_race(no_brake_game_t *game, no_brake_screen_t next) {
    nb_stop_engine(game);
    game->car.visible = false;
    game->car.throttle = false;
    game->car.speed = 0u;
    game->car.moving = false;
    game->obstacle_visible = 0u;
    game->screen = next;
    game->anim_frame = 0u;
    game->anim_ms = 0u;
}

/* One step of the original timer chain: car -> track -> obstacles -> crash check. */
static void nb_world_step(no_brake_game_t *game) {
    no_brake_car_t *car = &game->car;

    game->track.elapsed_ms += NB_TICK_MS;
    if (car->moving) {
        /* Road units are calibrated to the original 70 ms step. */
        const uint16_t travel = (uint16_t)(car->speed * NB_TICK_MS + game->travel_remainder);

        game->track.pos += travel / 70u;
        game->travel_remainder = (uint8_t)(travel % 70u);
        nb_update_view(game);
        nb_update_trees(game);
        nb_update_obstacles(game);
        if (car->crash_reason == NB_CRASH_NONE) {
            if (nb_off_road(game)) {
                car->crash_reason = NB_CRASH_OFF_ROAD;
            } else if (nb_check_traffic(game)) {
                car->crash_reason = NB_CRASH_TRAFFIC;
            }
        }
        if (car->crash_reason != NB_CRASH_NONE) {
            car->moving = false;
        }
    }
}

static void nb_race_tick(no_brake_game_t *game, uint8_t input_state) {
    no_brake_car_t *car = &game->car;
    const bool steer_right = (input_state & GAME_INPUT_UP) != 0u;
    const bool steer_left = (input_state & GAME_INPUT_DOWN) != 0u;

    switch (game->race_state) {
        case NB_RACE_COUNTDOWN:
            if (--game->countdown == 0u) {
                game->race_state = NB_RACE_PLAY;
                game->go_frames = NB_FRAMES_PER_SEC / 2u;
                nb_sound(game, nb_tones_start_signal);
                if (game->throttle_hold) {
                    car->throttle = true;
                    car->moving = true;
                }
            } else if ((game->countdown % NB_FRAMES_PER_SEC) == 0u) {
                nb_sound(game, nb_tones_start_light);
            }
            return;

        case NB_RACE_FINISHING:
            if (car->speed == 0u) {
                nb_stop_race(game, NO_BRAKE_SCREEN_FINISH);
                return;
            }
            if (game->finish_frame < 34u) {
                game->finish_frame++;
            }
            car->throttle = false;
            car->speed = (car->speed > 6u) ? (uint8_t)(car->speed - 6u) : 0u;
            nb_update_steer_step(car);
            car->moving = false;
            return;

        case NB_RACE_CRASHING:
            if (--game->crash_frames == 0u) {
                nb_stop_race(game, NO_BRAKE_SCREEN_GAME_OVER);
            }
            return;

        case NB_RACE_PLAY:
        default:
            break;
    }

    if ((car->crash_reason != NB_CRASH_NONE) ||
        ((nb_time_left_s(game) == 0u) && (game->track.pos < game->track.length))) {
        game->race_state = NB_RACE_CRASHING;
        game->crash_frames = NB_FRAMES_PER_SEC / 2u;
        game->go_frames = 0u;
        nb_stop_engine(game);
        nb_sound(game, (car->crash_reason == NB_CRASH_NONE) ? nb_tones_timeout : nb_tones_impact);
        return;
    }
    if (game->track.pos >= game->track.length) {
        game->race_state = NB_RACE_FINISHING;
        game->finish_frame = 0u;
        game->go_frames = 0u;
        nb_record_finish(game);
        nb_stop_engine(game);
        nb_sound(game, nb_tones_finish);
        car->throttle = false;
        return;
    }

    nb_update_engine_sound(game);
    if (game->go_frames > 0u) {
        game->go_frames--;
    }
    if (game->displayed_passes != car->close_passes) {
        game->displayed_passes = car->close_passes;
        game->bonus_frames = NB_FRAMES_PER_SEC;
        nb_sound(game, nb_tones_close_pass);
    } else if (game->bonus_frames > 0u) {
        game->bonus_frames--;
    }

    if (car->moving) {
        if (steer_left != steer_right) {
            nb_steer(car, steer_left ? -1 : 1);
        }
        nb_update_speed(car);
    }
    nb_world_step(game);
}

/*----------------------------------------------------------------------------------------------
 * Input
 *--------------------------------------------------------------------------------------------*/
static void nb_menu_input(no_brake_game_t *game, uint8_t pressed) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        if (game->menu_selected > 0u) {
            game->menu_selected--;
            if (game->menu_selected < game->menu_first) {
                game->menu_first = game->menu_selected;
            }
        }
    } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
        if ((game->menu_selected + 1u) < NB_MENU_ITEMS) {
            game->menu_selected++;
            if (game->menu_selected >= (game->menu_first + NB_MENU_VISIBLE)) {
                game->menu_first = (uint8_t)(game->menu_selected - NB_MENU_VISIBLE + 1u);
            }
        }
    } else if ((pressed & GAME_INPUT_MODE) != 0u) {
        nb_sound(game, nb_tones_click);
        switch (game->menu_selected) {
            case 0u:
                nb_start_race(game);
                break;
            case 1u:
                game->screen = NO_BRAKE_SCREEN_SETTINGS;
                break;
            case 2u:
                game->screen = NO_BRAKE_SCREEN_SCORES;
                break;
            default:
                game->return_to_menu = true;
                break;
        }
    }
}

static void nb_race_input(no_brake_game_t *game, uint8_t pressed, uint8_t released) {
    if (((pressed & GAME_INPUT_MODE) != 0u) && !game->throttle_hold &&
        ((game->race_state == NB_RACE_COUNTDOWN) || (game->race_state == NB_RACE_PLAY))) {
        game->throttle_hold = true;
        if (game->race_state == NB_RACE_PLAY) {
            game->car.throttle = true;
            game->car.moving = true;
        }
    }
    if ((released & GAME_INPUT_MODE) != 0u) {
        if (game->throttle_hold && (game->race_state == NB_RACE_PLAY)) {
            game->car.throttle = false;
            if (game->car.speed == 0u) {
                game->car.moving = false;
            }
        }
        game->throttle_hold = false;
    }
}

/*----------------------------------------------------------------------------------------------
 * Drawing
 *--------------------------------------------------------------------------------------------*/
static void nb_draw_sky(const no_brake_game_t *game) {
    const uint8_t drift = (uint8_t)((game->track.pos / 40) % 152);
    int16_t first_cloud_x = (int16_t)(12 - drift);
    int16_t second_cloud_x = (int16_t)(70 - drift);

    if (first_cloud_x < -14) {
        first_cloud_x = (int16_t)(first_cloud_x + 152);
    }
    if (second_cloud_x < -14) {
        second_cloud_x = (int16_t)(second_cloud_x + 152);
    }
    gfx_draw_bitmap_rows(first_cloud_x, 11, no_brake_cloud, 24, 8, true);
    gfx_draw_bitmap_rows(second_cloud_x, 15, no_brake_cloud, 24, 8, true);
    gfx_draw_line(0, 24, 18, 17, true);
    gfx_draw_line(18, 17, 36, 24, true);
    gfx_draw_line(88, 24, 108, 16, true);
    gfx_draw_line(108, 16, 127, 24, true);
}

/* Sample one road cross-section per OLED row so dashes and edges share the same depth mapping as
 * traffic and stay anchored to the track. */
static void nb_draw_track(const no_brake_game_t *game) {
    nb_line_t previous;
    bool previous_dash = false;

    nb_project_at_depth(game, nb_line_z(game, NO_BRAKE_VISIBLE_LINES - 1u), &previous);
    for (int16_t y = (int16_t)(previous.Y + 1); y < NB_LCD_H; ++y) {
        const int16_t depth = nb_depth_at_y(game, y);
        const int32_t world_z = game->track.pos + depth;
        nb_line_t line;
        int16_t left;
        int16_t right;
        bool dash;

        nb_project_at_depth(game, depth, &line);
        left = (int16_t)(line.X - line.W);
        right = (int16_t)(line.X + line.W);
        gfx_draw_line((int16_t)(previous.X - previous.W), (int16_t)(y - 1), left, y, true);
        gfx_draw_line((int16_t)(previous.X + previous.W), (int16_t)(y - 1), right, y, true);
        if ((y >= 36) && ((world_z % 600) < 300)) {
            nb_hline((int16_t)(left - 2), y, 2);
            nb_hline((int16_t)(right + 1), y, 2);
        }
        dash = (y >= 31) && ((world_z % 900) < 480);
        if (dash) {
            for (uint8_t lane = 1u; lane < NB_LANE_COUNT; ++lane) {
                const int16_t x = (int16_t)(left + 2 * line.W * lane / NB_LANE_COUNT);

                if (previous_dash) {
                    const int16_t previous_x = (int16_t)(previous.X - previous.W +
                                                         2 * previous.W * lane / NB_LANE_COUNT);
                    gfx_draw_line(previous_x, (int16_t)(y - 1), x, y, true);
                } else if ((x >= 0) && (x < NB_LCD_W)) {
                    gfx_draw_pixel((uint8_t)x, (uint8_t)y, true);
                }
            }
        }
        previous.X = line.X;
        previous.W = line.W;
        previous_dash = dash;
    }
}

static void nb_draw_trees(const no_brake_game_t *game) {
    for (uint8_t i = 0u; i < NO_BRAKE_TREE_COUNT; ++i) {
        const no_brake_tree_t *tree = &game->trees[i];
        int16_t half;
        int16_t trunk_top;

        if (tree->size == 0u) {
            continue;
        }
        if (tree->size >= 20u) {
            gfx_draw_bitmap_rows((int16_t)(tree->x - 8), (int16_t)(tree->y - 24),
                                 no_brake_tree_large, 16, 24, true);
            continue;
        }
        half = (int16_t)(tree->size / 2);
        trunk_top = (int16_t)(tree->y - tree->size / 3);
        gfx_draw_line(tree->x, tree->y, tree->x, trunk_top, true);
        gfx_draw_triangle(tree->x, (int16_t)(tree->y - tree->size), (int16_t)(tree->x - half),
                          trunk_top, (int16_t)(tree->x + half), trunk_top, true);
    }
}

static const uint8_t *nb_obstacle_bitmap(uint8_t type) {
    switch (type) {
        case NB_OBSTACLE_BARRIER:
            return no_brake_obstacle_barrier;
        case NB_OBSTACLE_CAR:
            return no_brake_obstacle_car;
        case NB_OBSTACLE_STONE:
        default:
            return no_brake_obstacle_stone;
    }
}

static void nb_draw_obstacle_sprite(const uint8_t *bitmap, int16_t x, int16_t y, uint8_t width,
                                    uint8_t height) {
    uint16_t column_step;
    uint16_t row_step;
    uint16_t source_row;

    nb_fill((int16_t)(x - 1), (int16_t)(y - 1), (int16_t)(width + 2), (int16_t)(height + 2),
            false);
    if (width == NB_OBSTACLE_W) {
        gfx_draw_bitmap_rows(x, y, bitmap, NB_OBSTACLE_W, NB_OBSTACLE_H, true);
        return;
    }
    column_step = (uint16_t)((NB_OBSTACLE_W << 8) / width);
    row_step = (uint16_t)((NB_OBSTACLE_H << 8) / height);
    source_row = (uint16_t)(row_step / 2u);
    for (uint8_t row = 0u; row < height; ++row, source_row = (uint16_t)(source_row + row_step)) {
        const uint8_t *pixels = bitmap + (source_row >> 8) * (NB_OBSTACLE_W / 8);
        uint16_t source_col = (uint16_t)(column_step / 2u);

        for (uint8_t col = 0u; col < width; ++col, source_col = (uint16_t)(source_col + column_step)) {
            const uint8_t bit = (uint8_t)(source_col >> 8);
            const int16_t px = (int16_t)(x + col);
            const int16_t py = (int16_t)(y + row);

            if (((pixels[bit / 8u] & (0x80u >> (bit % 8u))) != 0u) && (px >= 0) &&
                (px < NB_LCD_W) && (py >= 0) && (py < NB_LCD_H)) {
                gfx_draw_pixel((uint8_t)px, (uint8_t)py, true);
            }
        }
    }
}

static void nb_draw_traffic(const no_brake_game_t *game) {
    for (uint8_t i = game->obstacle_visible; i > 0u; --i) {
        const no_brake_obstacle_t *obstacle =
            &game->obstacles[(game->obstacle_head + i - 1u) % NO_BRAKE_OBSTACLE_COUNT];
        const uint8_t width = obstacle->width;
        int16_t y;

        if (width == 0u) {
            continue;
        }
        if (width <= 7u) {
            const int16_t x = (int16_t)(obstacle->x - 3);

            y = (int16_t)(obstacle->y - 4);
            nb_fill((int16_t)(x - 1), (int16_t)(y - 1), 8, 6, false);
            gfx_draw_bitmap_rows(x, y, nb_distant_sprites[obstacle->type], 6, 4, true);
        } else {
            const uint8_t height =
                (uint8_t)((width * NB_OBSTACLE_H + NB_OBSTACLE_W / 2) / NB_OBSTACLE_W);

            y = (int16_t)(obstacle->y - height);
            nb_draw_obstacle_sprite(nb_obstacle_bitmap(obstacle->type),
                                    (int16_t)(obstacle->x - width / 2), y, width, height);
        }
        /* A stable footprint ties the sprite to its depth on the road. */
        nb_hline((int16_t)(obstacle->x - width / 4), obstacle->y, (int16_t)(width / 2));

        if ((game->race_state == NB_RACE_PLAY) && !obstacle->encountered &&
            ((obstacle->z - game->track.pos) <= 1800)) {
            const int16_t center = obstacle->x;

            nb_fill((int16_t)(center - 4), (int16_t)(y - 7), 9, 6, false);
            gfx_draw_line((int16_t)(center - 3), (int16_t)(y - 6), center, (int16_t)(y - 3), true);
            gfx_draw_line(center, (int16_t)(y - 3), (int16_t)(center + 3), (int16_t)(y - 6), true);
        }
    }
}

static void nb_draw_finish_gate(const no_brake_game_t *game) {
    int16_t y = (int16_t)(16 + game->finish_frame);

    if (y > 50) {
        y = 50;
    }
    gfx_draw_line(20, y, 20, 63, true);
    gfx_draw_line(108, y, 108, 63, true);
    gfx_draw_rect(24, (uint8_t)y, 80, 12, true);
    for (uint8_t col = 0u; col < 10u; ++col) {
        for (uint8_t row = 0u; row < 3u; ++row) {
            if (((col + row) % 2u) == 0u) {
                nb_fill((int16_t)(25 + col * 8), (int16_t)(y + 1 + row * 3), 8, 3, true);
            }
        }
    }
    if (y < 36) {
        nb_fill(43, (int16_t)(y + 2), 42, 8, false);
        nb_text(45, (int16_t)(y + 3), "FINISH", 1u, true);
    }
}

static void nb_draw_hud(const no_brake_game_t *game) {
    const uint8_t progress = nb_progress(game);
    int16_t x;

    gfx_draw_circle(4, 4, 3, true);
    gfx_draw_line(4, 4, 4, 2, true);
    gfx_draw_line(4, 4, 6, 5, true);
    x = nb_number(10, 0, nb_time_left_s(game), 1u);
    nb_text(x, 0, "s", 1u, true);
    x = nb_number(36, 0, game->car.speed, 1u);
    nb_text(x, 0, "km/h", 1u, true);
    gfx_draw_rect(83, 2, 45, 5, true);
    if (progress > 0u) {
        nb_fill(84, 3, (int16_t)((progress * 43u + 99u) / 100u), 3, true);
    }
    nb_hline(0, 9, NB_LCD_W);
}

static void nb_draw_race_message(const no_brake_game_t *game) {
    if (game->race_state == NB_RACE_COUNTDOWN) {
        gfx_fill_round_rect(44, 13, 40, 20, 3, false);
        gfx_draw_round_rect(44, 13, 40, 20, 3, true);
        nb_number(58, 16, (game->countdown + NB_FRAMES_PER_SEC - 1u) / NB_FRAMES_PER_SEC, 2u);
    } else if (game->go_frames > 0u) {
        nb_fill(51, 11, 26, 10, false);
        gfx_draw_rect(51, 11, 26, 10, true);
        nb_text(55, 13, "GO!", 1u, true);
    } else if ((game->bonus_frames > 0u) && (game->race_state == NB_RACE_PLAY)) {
        int16_t x;

        nb_fill(0, 11, 82, 10, false);
        gfx_draw_rect(0, 11, 82, 10, true);
        x = nb_text(3, 13, "CLOSE PASS x", 1u, true);
        nb_number(x, 13, game->car.combo, 1u);
    }
}

static void nb_draw_race(const no_brake_game_t *game) {
    const no_brake_car_t *car = &game->car;

    nb_draw_sky(game);
    nb_draw_track(game);
    nb_draw_trees(game);
    nb_draw_traffic(game);
    if (game->race_state == NB_RACE_FINISHING) {
        nb_draw_finish_gate(game);
    }
    if (car->visible) {
        nb_fill((int16_t)(car->x + 3), (int16_t)(car->y + 9), NB_CAR_W - 6, NB_CAR_H - 9, false);
        gfx_draw_bitmap_rows(car->x, car->y, no_brake_car, NB_CAR_W, NB_CAR_H, true);
        if (game->race_state == NB_RACE_CRASHING) {
            gfx_draw_round_rect((int16_t)(car->x - 1), (int16_t)(car->y - 1), NB_CAR_W + 2,
                                NB_CAR_H + 2, 0, true);
        }
    }
    nb_draw_hud(game);
    nb_draw_race_message(game);
}

static void nb_draw_menu(const no_brake_game_t *game) {
    nb_fill(125, 0, 2, 64, true);
    nb_fill(125, (int16_t)(game->menu_selected * 16u), 3, 16, true);
    for (uint8_t slot = 0u; slot < NB_MENU_VISIBLE; ++slot) {
        const uint8_t item = (uint8_t)(game->menu_first + slot);
        const int16_t y = (int16_t)(slot * NB_MENU_ITEM_HEIGHT);

        gfx_draw_round_rect(0, y, 123, 20, 3, true);
        if (item == game->menu_selected) {
            gfx_draw_round_rect(2, (int16_t)(y + 2), 118, 16, 3, true);
            nb_fill(2, (int16_t)(y + 5), 3, 10, true);
            gfx_draw_bitmap_rows(99, (int16_t)(y + 5), no_brake_choose_icon, 16, 10, true);
        }
        gfx_draw_bitmap_rows(10, (int16_t)(y + 2), nb_menu_icons[item], 16, 16, true);
        nb_text(32, (int16_t)(y + 7), nb_menu_names[item], 1u, true);
    }
}

static void nb_draw_card(int16_t x, uint8_t width, int16_t label_x, const char *label,
                         bool selected) {
    if (selected) {
        nb_fill(x, 24, width, 16, true);
    } else {
        gfx_draw_rect((uint8_t)x, 24, width, 16, true);
    }
    nb_text(label_x, 29, label, 1u, !selected);
}

static void nb_draw_settings(const no_brake_game_t *game) {
    const uint8_t difficulty = game->record.difficulty;

    gfx_draw_round_rect(3, 3, 122, 58, 4, true);
    nb_text(31, 7, "SETTINGS", 1u, true);
    gfx_draw_line(10, 15, 118, 15, true);
    nb_draw_card(9, 30, 12, "EASY", difficulty == 0u);
    nb_draw_card(47, 38, 48, "NORMAL", difficulty == 1u);
    nb_draw_card(91, 29, 93, "HARD", difficulty == 2u);
}

static void nb_draw_scores(const no_brake_game_t *game) {
    gfx_draw_round_rect(3, 3, 122, 58, 4, true);
    nb_text(31, 6, "HIGH SCORES", 1u, true);
    gfx_draw_line(10, 15, 118, 15, true);
    nb_text(16, 18, "RANK", 1u, true);
    nb_text(64, 18, "SCORE", 1u, true);
    for (uint8_t i = 0u; i < NO_BRAKE_SCORE_COUNT; ++i) {
        const int16_t y = (int16_t)(28 + i * 8);
        const int16_t x = nb_number(18, y, i + 1u, 1u);

        nb_text(x, y, ".", 1u, true);
        if (game->record.best[i] == 0u) {
            nb_text(68, y, "--", 1u, true);
        } else {
            nb_number(68, y, game->record.best[i], 1u);
        }
    }
}

static void nb_draw_footer(void) {
    nb_hline(5, 48, 118);
    nb_text(7, 53, "MODE Retry  DN Menu", 1u, true);
}

static void nb_draw_game_over(const no_brake_game_t *game) {
    int16_t x;

    gfx_draw_round_rect(0, 0, 128, 64, 4, true);
    nb_text(10, 6, "GAME OVER", 2u, true);
    switch (game->car.crash_reason) {
        case NB_CRASH_OFF_ROAD:
            nb_text(28, 26, "LEFT THE ROAD", 1u, true);
            break;
        case NB_CRASH_TRAFFIC:
            nb_text(13, 26, "HIT AN OBSTACLE", 1u, true);
            break;
        default:
            nb_text(40, 26, "TIME UP", 1u, true);
            break;
    }
    x = nb_text(21, 37, "PROGRESS ", 1u, true);
    x = nb_number(x, 37, nb_progress(game), 1u);
    nb_text(x, 37, "%", 1u, true);
    nb_draw_footer();
}

static void nb_draw_checkers(const no_brake_game_t *game, int16_t x) {
    for (uint8_t row = 0u; row < 3u; ++row) {
        for (uint8_t col = 0u; col < 4u; ++col) {
            if (((row + col + game->anim_frame / 3u) % 2u) == 0u) {
                nb_fill((int16_t)(x + col * 3), (int16_t)(5 + row * 3), 3, 3, true);
            }
        }
    }
}

static void nb_draw_finish(const no_brake_game_t *game) {
    const uint32_t score = game->current_score;
    int16_t score_x = 40;
    int16_t x;

    gfx_draw_round_rect(0, 0, 128, 64, 4, true);
    nb_draw_checkers(game, 9);
    nb_draw_checkers(game, 107);
    nb_text(25, 6, "RACE COMPLETE", 1u, true);
    if (score >= 100000u) {
        score_x = 28;
    } else if (score >= 10000u) {
        score_x = 34;
    }
    nb_number(score_x, 18, score, 2u);
    x = nb_text(9, 37, "TIME ", 1u, true);
    x = nb_number(x, 37, game->track.elapsed_ms / 1000u, 1u);
    nb_text(x, 37, "s", 1u, true);
    x = nb_text(71, 37, "PASS ", 1u, true);
    nb_number(x, 37, game->car.close_passes, 1u);
    nb_draw_footer();
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void no_brake_game_init(void *context, uint32_t seed) {
    no_brake_game_t *game = (no_brake_game_t *)context;

    if (game == NULL) {
        return;
    }
    memset(game, 0, sizeof(*game));
    audio_player_init(&game->audio);
    game->random_state = (seed == 0u) ? 0x6E6F6272u : seed;
    nb_record_read(game);
    game->screen = NO_BRAKE_SCREEN_MENU;
}

void no_brake_game_deinit(void *context) {
    no_brake_game_t *game = (no_brake_game_t *)context;

    if (game != NULL) {
        audio_stop(&game->audio);
    }
}

void no_brake_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms) {
    no_brake_game_t *game = (no_brake_game_t *)context;
    uint8_t pressed;
    uint8_t released;

    if (game == NULL) {
        return;
    }
    pressed = (uint8_t)(input_state & ~game->input_previous);
    released = (uint8_t)(game->input_previous & ~input_state);
    game->input_previous = input_state;
    audio_update(&game->audio, elapsed_ms);
    game->random_state ^= elapsed_ms;

    switch (game->screen) {
        case NO_BRAKE_SCREEN_MENU:
            nb_menu_input(game, pressed);
            break;

        case NO_BRAKE_SCREEN_SETTINGS:
            if ((pressed & GAME_INPUT_UP) != 0u) {
                if (game->record.difficulty < 2u) {
                    game->record.difficulty++;
                }
            } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
                if (game->record.difficulty > 0u) {
                    game->record.difficulty--;
                }
            } else if ((pressed & GAME_INPUT_MODE) != 0u) {
                nb_record_write(game);
                game->screen = NO_BRAKE_SCREEN_MENU;
            }
            break;

        case NO_BRAKE_SCREEN_SCORES:
            if ((pressed & (GAME_INPUT_MODE | GAME_INPUT_DOWN)) != 0u) {
                game->screen = NO_BRAKE_SCREEN_MENU;
            }
            break;

        case NO_BRAKE_SCREEN_GAME_OVER:
        case NO_BRAKE_SCREEN_FINISH:
            game->anim_ms = (uint16_t)(game->anim_ms + elapsed_ms);
            while (game->anim_ms >= NB_FINISH_ANIM_MS) {
                game->anim_ms = (uint16_t)(game->anim_ms - NB_FINISH_ANIM_MS);
                game->anim_frame++;
            }
            if ((pressed & GAME_INPUT_MODE) != 0u) {
                nb_start_race(game);
            } else if ((pressed & (GAME_INPUT_UP | GAME_INPUT_DOWN)) != 0u) {
                game->screen = NO_BRAKE_SCREEN_MENU;
            }
            break;

        case NO_BRAKE_SCREEN_RACE:
        default:
            nb_race_input(game, pressed, released);
            game->tick_ms = (uint16_t)(game->tick_ms + elapsed_ms);
            while ((game->screen == NO_BRAKE_SCREEN_RACE) && (game->tick_ms >= NB_TICK_MS)) {
                game->tick_ms = (uint16_t)(game->tick_ms - NB_TICK_MS);
                nb_race_tick(game, input_state);
            }
            break;
    }
}

void no_brake_game_draw(const void *context) {
    const no_brake_game_t *game = (const no_brake_game_t *)context;

    gfx_clear();
    if (game == NULL) {
        return;
    }
    switch (game->screen) {
        case NO_BRAKE_SCREEN_MENU:
            nb_draw_menu(game);
            break;
        case NO_BRAKE_SCREEN_SETTINGS:
            nb_draw_settings(game);
            break;
        case NO_BRAKE_SCREEN_SCORES:
            nb_draw_scores(game);
            break;
        case NO_BRAKE_SCREEN_GAME_OVER:
            nb_draw_game_over(game);
            break;
        case NO_BRAKE_SCREEN_FINISH:
            nb_draw_finish(game);
            break;
        case NO_BRAKE_SCREEN_RACE:
        default:
            nb_draw_race(game);
            break;
    }
}

bool no_brake_game_wants_menu(const void *context) {
    const no_brake_game_t *game = (const no_brake_game_t *)context;

    return (game != NULL) && game->return_to_menu;
}
