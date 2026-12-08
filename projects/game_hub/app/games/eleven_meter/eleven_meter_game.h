/**
 ******************************************************************************
 * @file    eleven_meter_game.h
 * @brief   Eleven Meter game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __ELEVEN_METER_GAME_H__
#define __ELEVEN_METER_GAME_H__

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
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/

typedef enum {
    ELEVEN_METER_STATE_MENU = 0,
    ELEVEN_METER_STATE_SHOOTER_WAIT,
    ELEVEN_METER_STATE_REVEAL,
    ELEVEN_METER_STATE_ROUND_END,
    ELEVEN_METER_STATE_FULL_TIME,
    ELEVEN_METER_STATE_GAME_OVER,
} eleven_meter_state_t;

typedef struct {
    int16_t x;
    uint8_t frame;
    uint8_t anim_ms;
    uint16_t selection_ms;
    bool moving;
    bool kicked;
} eleven_meter_shooter_t;

typedef struct {
    int16_t x;
    int16_t y;
    int16_t target_x;
    uint8_t frame;
    uint8_t target;
    bool moving;
} eleven_meter_ball_t;

typedef struct {
    int16_t x;
    int16_t target_x;
    uint8_t frame;
    uint8_t dive;
    bool moving;
} eleven_meter_keeper_t;

typedef struct {
    uint8_t ball_zone;
    uint8_t keeper_zone;
    bool ball_wide;
    bool ball_ready;
    bool keeper_ready;
    bool resolved;
} eleven_meter_goal_t;

typedef struct {
    eleven_meter_shooter_t shooter;
    eleven_meter_ball_t ball;
    eleven_meter_keeper_t keeper;
    eleven_meter_goal_t goal;
    audio_player_t audio;
    uint32_t random_state;
    uint16_t tick_ms;
    uint16_t state_ms;
    uint16_t mode_hold_ms;
    uint8_t round;
    uint8_t goals;
    uint8_t saves;
    uint8_t misses;
    uint8_t winner;
    uint8_t countdown;
    uint8_t difficulty;
    uint8_t best_goals;
    uint8_t best_difficulty;
    uint8_t last_result;
    uint8_t input_previous;
    eleven_meter_state_t state;
    bool mode_armed;
    bool return_to_menu;
} eleven_meter_game_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void eleven_meter_game_init(void *context, uint32_t seed);
void eleven_meter_game_deinit(void *context);
void eleven_meter_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms);
void eleven_meter_game_draw(const void *context);
bool eleven_meter_game_wants_menu(const void *context);

#ifdef __cplusplus
}
#endif

#endif /* __ELEVEN_METER_GAME_H__ */
