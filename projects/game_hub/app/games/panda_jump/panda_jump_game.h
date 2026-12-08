/**
 ******************************************************************************
 * @file    panda_jump_game.h
 * @brief   Panda Jump game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __PANDA_JUMP_GAME_H__
#define __PANDA_JUMP_GAME_H__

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
#define PANDA_JUMP_MAX_BUGS   (5u)
#define PANDA_JUMP_MAX_ARROWS (5u)
#define PANDA_JUMP_RANKS      (3u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/
typedef enum {
    PANDA_JUMP_SCREEN_MENU = 0,
    PANDA_JUMP_SCREEN_SETTING,
    PANDA_JUMP_SCREEN_CHART,
    PANDA_JUMP_SCREEN_PLAY,
    PANDA_JUMP_SCREEN_VICTORY,
    PANDA_JUMP_SCREEN_GAME_OVER,
} panda_jump_screen_t;

typedef struct {
    int16_t x;
    int16_t y;
    int8_t speed;
    uint8_t explosion_ticks;
    bool down;
    bool right;
    bool active;
} panda_jump_bug_t;

typedef struct {
    int16_t x;
    int16_t y;
    int8_t speed;
    bool active;
} panda_jump_arrow_t;

typedef struct {
    uint32_t magic;
    uint8_t difficulty;
    uint8_t sound;
    uint8_t time_limit;
    uint8_t reserved;
    uint32_t best[PANDA_JUMP_RANKS];
} panda_jump_record_t;

typedef struct {
    panda_jump_bug_t bugs[PANDA_JUMP_MAX_BUGS];
    panda_jump_arrow_t arrows[PANDA_JUMP_MAX_ARROWS];
    panda_jump_record_t record;
    audio_player_t audio;
    uint32_t random_state;
    uint32_t score;
    uint32_t tick_count;
    uint16_t survival_ticks;
    uint16_t tick_ms;
    uint16_t mode_held_ms;
    int16_t panda_y;
    uint8_t lane;
    uint8_t side;
    uint8_t menu_index;
    uint8_t setting_index;
    uint8_t input_previous;
    panda_jump_screen_t screen;
    bool return_to_menu;
} panda_jump_game_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void panda_jump_game_init(void *context, uint32_t seed);
void panda_jump_game_deinit(void *context);
void panda_jump_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms);
void panda_jump_game_draw(const void *context);
bool panda_jump_game_wants_menu(const void *context);

#ifdef __cplusplus
}
#endif

#endif /* __PANDA_JUMP_GAME_H__ */
