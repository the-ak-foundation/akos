/**
 ******************************************************************************
 * @file    in_the_depth_game.h
 * @brief   In The Depth game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __IN_THE_DEPTH_GAME_H__
#define __IN_THE_DEPTH_GAME_H__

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
#define IN_THE_DEPTH_BOMB_COUNT  (6u)
#define IN_THE_DEPTH_SPIKE_COUNT (3u)
#define IN_THE_DEPTH_COIN_COUNT  (8u)
#define IN_THE_DEPTH_GIFT_COUNT  (2u)
#define IN_THE_DEPTH_BOOM_COUNT  (4u)
#define IN_THE_DEPTH_FISH_COUNT  (3u)
#define IN_THE_DEPTH_RANK_COUNT  (3u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/
typedef enum {
    IN_THE_DEPTH_SCREEN_MENU = 0,
    IN_THE_DEPTH_SCREEN_SETTING,
    IN_THE_DEPTH_SCREEN_RANK,
    IN_THE_DEPTH_SCREEN_PLAY,
    IN_THE_DEPTH_SCREEN_SINK,
    IN_THE_DEPTH_SCREEN_GAME_OVER,
} in_the_depth_screen_t;

/* One sea object: a bomb, spike, coin, gift or explosion. `kind` is the bomb frame, the spike
 * type, the gift reward or the explosion frame. */
typedef struct {
    int16_t x;
    uint8_t y;
    uint8_t kind;
    bool visible;
} in_the_depth_item_t;

typedef struct {
    uint32_t magic;
    uint8_t mode;
    uint8_t speed;
    uint8_t sound;
    uint8_t reserved;
    uint16_t best[IN_THE_DEPTH_RANK_COUNT];
    uint16_t reserved2;
} in_the_depth_record_t;

typedef struct {
    in_the_depth_item_t bombs[IN_THE_DEPTH_BOMB_COUNT];
    in_the_depth_item_t spikes[IN_THE_DEPTH_SPIKE_COUNT];
    in_the_depth_item_t coins[IN_THE_DEPTH_COIN_COUNT];
    in_the_depth_item_t gifts[IN_THE_DEPTH_GIFT_COUNT];
    in_the_depth_item_t booms[IN_THE_DEPTH_BOOM_COUNT];
    in_the_depth_record_t record;
    audio_player_t audio;
    uint32_t random_state;
    uint16_t coins_taken;
    uint16_t play_ticks;
    uint16_t score_last;
    uint16_t time_last;
    uint16_t tick_ms;
    uint16_t anim_ms;
    uint16_t sink_ms;
    uint16_t bubble;
    int16_t fish_x[IN_THE_DEPTH_FISH_COUNT];
    uint8_t fish_y[IN_THE_DEPTH_FISH_COUNT];
    uint8_t fish_speed[IN_THE_DEPTH_FISH_COUNT];
    uint8_t rank_y[IN_THE_DEPTH_RANK_COUNT];
    int8_t rank_dir[IN_THE_DEPTH_RANK_COUNT];
    uint8_t sub_y;
    uint8_t hearts;
    uint8_t shield;
    uint8_t damage;
    uint8_t invincible;
    uint8_t bomb_limit;
    uint8_t coin_limit;
    uint8_t gift_limit;
    uint8_t bomb_cooldown;
    uint8_t coin_cooldown;
    uint8_t gift_cooldown;
    uint8_t bonus_speed;
    uint8_t buff_last;
    uint8_t buff_ticks;
    uint8_t grid_offset;
    uint8_t rank_grid;
    uint8_t seagrass;
    uint8_t move_dir;
    uint8_t menu_index;
    uint8_t setting_index;
    uint8_t input_previous;
    in_the_depth_screen_t screen;
    bool sub_visible;
    bool return_to_menu;
} in_the_depth_game_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void in_the_depth_game_init(void *context, uint32_t seed);
void in_the_depth_game_deinit(void *context);
void in_the_depth_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms);
void in_the_depth_game_draw(const void *context);
bool in_the_depth_game_wants_menu(const void *context);

#ifdef __cplusplus
}
#endif

#endif /* __IN_THE_DEPTH_GAME_H__ */
