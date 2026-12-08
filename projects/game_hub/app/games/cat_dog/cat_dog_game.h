/**
 ******************************************************************************
 * @file    cat_dog_game.h
 * @brief   Cat vs Dog Fight game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __CAT_DOG_GAME_H__
#define __CAT_DOG_GAME_H__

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
    CAT_DOG_SCREEN_MENU = 0,
    CAT_DOG_SCREEN_PLAY,
    CAT_DOG_SCREEN_GAME_OVER,
} cat_dog_screen_t;

/* Same layout as the standalone Cat vs Dog Fight EEPROM record, so saved data carries over. */
typedef struct __attribute__((packed)) {
    uint8_t silent;
    uint8_t level;
    uint16_t cat_wins;
    uint16_t dog_wins;
} cat_dog_record_t;

typedef struct {
    uint8_t x;
    uint8_t y;
    uint8_t hp;
    uint8_t angle;
    uint8_t hit_ticks;
} cat_dog_player_t;

typedef struct {
    int16_t hit_x;
    int16_t hit_y;
    uint8_t hit_ticks;
} cat_dog_border_t;

typedef struct {
    int32_t x;
    int32_t y;
    int32_t vx;
    int32_t vy;
    uint8_t type;
    uint8_t state;
    uint8_t result;
} cat_dog_missile_t;

typedef struct {
    uint8_t state;
    uint8_t value;
    bool rising;
} cat_dog_power_t;

typedef struct {
    uint8_t angle;
    uint8_t power;
    uint8_t hit_from;
    uint8_t hit_to;
} cat_dog_cpu_t;

typedef struct {
    cat_dog_player_t cat;
    cat_dog_player_t dog;
    cat_dog_border_t border;
    cat_dog_missile_t missile;
    cat_dog_power_t power;
    cat_dog_cpu_t cpu;
    cat_dog_record_t record;
    audio_player_t audio;
    uint32_t random_state;
    uint16_t tick_ms;
    uint16_t cpu_think_ms;
    uint16_t over_ms;
    int8_t wind;
    uint8_t match_state;
    uint8_t turn;
    uint8_t phase;
    uint8_t winner;
    uint8_t menu_item;
    uint8_t input_previous;
    cat_dog_screen_t screen;
    bool cpu_thinking;
    bool return_to_menu;
} cat_dog_game_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void cat_dog_game_init(void *context, uint32_t seed);
void cat_dog_game_deinit(void *context);
void cat_dog_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms);
void cat_dog_game_draw(const void *context);
bool cat_dog_game_wants_menu(const void *context);

#ifdef __cplusplus
}
#endif

#endif /* __CAT_DOG_GAME_H__ */
