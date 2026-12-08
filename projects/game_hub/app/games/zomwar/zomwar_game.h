/**
 ******************************************************************************
 * @file    zomwar_game.h
 * @brief   Zomwar game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __ZOMWAR_GAME_H__
#define __ZOMWAR_GAME_H__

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

#define ZOMWAR_ZOMBIE_NUMBER    (20u)
#define ZOMWAR_BULLET_NUMBER    (15u)
#define ZOMWAR_BANG_NUMBER      (20u)
#define ZOMWAR_LANE_NUMBER      (5u)
#define ZOMWAR_TOMBSTONE_NUMBER (ZOMWAR_LANE_NUMBER * 2u)
#define ZOMWAR_SPIDER_COUNT     (3u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/

typedef enum {
    ZOMWAR_SCREEN_MENU = 0,
    ZOMWAR_SCREEN_PLAY,
    ZOMWAR_SCREEN_RIP,
    ZOMWAR_SCREEN_GAME_OVER,
    ZOMWAR_SCREEN_SETTING,
    ZOMWAR_SCREEN_SETTING_CAR,
    ZOMWAR_SCREEN_SETTING_TOMBSTONE,
    ZOMWAR_SCREEN_RANK,
} zomwar_screen_t;

/* Same layout as the standalone Zomwar EEPROM records, so saved data carries over. */
typedef struct {
    bool silent;
    uint8_t num_car;
    uint8_t tombstone_lane_1;
    uint8_t tombstone_lane_2;
    uint8_t zombie_speed;
} zomwar_setting_t;

typedef struct {
    uint16_t score_now;
    uint16_t score_1st;
    uint16_t score_2nd;
    uint16_t score_3rd;
} zomwar_score_t;

typedef struct {
    int16_t x;
    uint8_t y;
    int8_t dy;
    uint8_t zigzag_timer;
    uint8_t rise_ticks;
    uint8_t frame;
    bool visible;
    bool rising;
} zomwar_zombie_t;

typedef struct {
    uint8_t x; /* 0 = free slot */
    uint8_t y;
} zomwar_bullet_t;

typedef struct {
    uint8_t x;
    uint8_t y;
    uint8_t frame; /* 0 = free slot */
} zomwar_bang_t;

typedef struct {
    uint8_t x;
    uint8_t frame;
    bool visible;
    bool running;
} zomwar_car_t;

typedef struct {
    uint8_t x;
    bool active;
} zomwar_tombstone_t;

typedef struct {
    zomwar_zombie_t zombies[ZOMWAR_ZOMBIE_NUMBER];
    zomwar_bullet_t bullets[ZOMWAR_BULLET_NUMBER];
    zomwar_bang_t bangs[ZOMWAR_BANG_NUMBER];
    zomwar_car_t cars[ZOMWAR_LANE_NUMBER];
    zomwar_tombstone_t tombstones[ZOMWAR_TOMBSTONE_NUMBER];
    zomwar_setting_t setting;
    zomwar_score_t score;
    audio_player_t audio;
    uint32_t random_state;
    uint16_t tick_ms;
    uint16_t state_ms;
    uint16_t play_score;
    uint16_t wave_last_score;
    int8_t spider_y[ZOMWAR_SPIDER_COUNT];
    int8_t spider_dir[ZOMWAR_SPIDER_COUNT];
    uint8_t spider_state;
    uint8_t wave_warning_timer;
    uint8_t wave_level;
    uint8_t zombie_speed;
    uint8_t tombstone_timer;
    uint8_t gunner_y;
    uint8_t gunner_frame;
    uint8_t menu_item;
    uint8_t menu_shoot_ticks;
    uint8_t setting_item;
    uint8_t sub_item;
    uint8_t input_previous;
    zomwar_screen_t screen;
    bool gunner_visible;
    bool wave_warning_active;
    bool return_to_menu;
} zomwar_game_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void zomwar_game_init(void *context, uint32_t seed);
void zomwar_game_deinit(void *context);
void zomwar_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms);
void zomwar_game_draw(const void *context);
bool zomwar_game_wants_menu(const void *context);

#ifdef __cplusplus
}
#endif

#endif /* __ZOMWAR_GAME_H__ */
