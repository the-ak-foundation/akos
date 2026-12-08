/**
 ******************************************************************************
 * @file    no_brake_game.h
 * @brief   No Brake game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __NO_BRAKE_GAME_H__
#define __NO_BRAKE_GAME_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdbool.h>
#include <stdint.h>

#include "audio.h"

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define NO_BRAKE_VISIBLE_LINES  (24u)
#define NO_BRAKE_TREE_COUNT     (6u)
#define NO_BRAKE_OBSTACLE_COUNT (4u)
#define NO_BRAKE_SCORE_COUNT    (3u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/

typedef enum {
    NO_BRAKE_SCREEN_MENU = 0,
    NO_BRAKE_SCREEN_SETTINGS,
    NO_BRAKE_SCREEN_SCORES,
    NO_BRAKE_SCREEN_RACE,
    NO_BRAKE_SCREEN_GAME_OVER,
    NO_BRAKE_SCREEN_FINISH,
} no_brake_screen_t;

typedef struct {
    int32_t pos;
    int32_t length;
    uint32_t elapsed_ms;
    int16_t cam_x;
    int16_t player_center_x;
    int16_t player_half_width;
    uint16_t time_limit_s;
} no_brake_track_t;

typedef struct {
    int32_t z;
    int16_t x;
    int16_t y;
    int8_t side;
    uint8_t active;
    uint8_t size;
} no_brake_tree_t;

typedef struct {
    int32_t z;
    int16_t x;
    int16_t y;
    uint8_t lane;
    uint8_t type;
    uint8_t width;
    uint8_t active;
    bool encountered;
} no_brake_obstacle_t;

typedef struct {
    int16_t x;
    int16_t y;
    uint16_t bonus_points;
    uint8_t speed;
    uint8_t half_speed;
    uint8_t crash_reason;
    uint8_t close_passes;
    uint8_t combo;
    int8_t hard_steer;
    int8_t steer_step;
    int8_t half_steer;
    bool throttle;
    bool visible;
    bool moving;
} no_brake_car_t;

typedef struct {
    uint32_t magic;
    uint32_t best[NO_BRAKE_SCORE_COUNT];
    uint8_t difficulty;
    uint8_t reserved[3];
} no_brake_record_t;

typedef struct {
    no_brake_track_t track;
    no_brake_car_t car;
    no_brake_tree_t trees[NO_BRAKE_TREE_COUNT];
    no_brake_obstacle_t obstacles[NO_BRAKE_OBSTACLE_COUNT];
    int16_t line_x[NO_BRAKE_VISIBLE_LINES]; /* road center offset at each segment boundary */
    int16_t line_z0;                        /* depth of the first segment boundary */
    int32_t next_tree_z;
    int32_t next_obstacle_z;
    no_brake_record_t record;
    uint32_t current_score;
    audio_player_t audio;
    uint32_t random_state;
    uint16_t tick_ms;
    uint16_t anim_ms;
    uint8_t tree_head;
    uint8_t tree_tail;
    uint8_t tree_visible;
    uint8_t tree_pattern;
    uint8_t obstacle_head;
    uint8_t obstacle_tail;
    uint8_t obstacle_visible;
    uint8_t travel_remainder;
    uint8_t race_state;
    uint8_t finish_frame;
    uint8_t countdown;
    uint8_t go_frames;
    uint8_t crash_frames;
    uint8_t bonus_frames;
    uint8_t displayed_passes;
    uint8_t anim_frame;
    uint8_t menu_selected;
    uint8_t menu_first;
    uint8_t input_previous;
    no_brake_screen_t screen;
    bool throttle_hold;
    bool return_to_menu;
} no_brake_game_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void no_brake_game_init(void *context, uint32_t seed);
void no_brake_game_deinit(void *context);
void no_brake_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms);
void no_brake_game_draw(const void *context);
bool no_brake_game_wants_menu(const void *context);

#ifdef __cplusplus
}
#endif

#endif /* __NO_BRAKE_GAME_H__ */
