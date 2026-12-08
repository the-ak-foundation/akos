/**
 ******************************************************************************
 * @file    pig_fury_game.h
 * @brief   Pig Fury game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __PIG_FURY_GAME_H__
#define __PIG_FURY_GAME_H__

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
#define PIG_FURY_MAX_WOLF   (4u)
#define PIG_FURY_MAX_AXE    (PIG_FURY_MAX_WOLF + 4u)
#define PIG_FURY_MENU_ITEMS (3u)
#define PIG_FURY_ICON_COUNT (3u)
#define PIG_FURY_NO_AXE     (-1)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/
typedef enum {
    PIG_FURY_SCREEN_MENU = 0,
    PIG_FURY_SCREEN_CONFIG,
    PIG_FURY_SCREEN_PLAY,
    PIG_FURY_SCREEN_GAME_OVER,
} pig_fury_screen_t;

typedef struct {
    int16_t y;
    int8_t hp;
    int8_t axe;
    uint8_t dir;
    uint8_t state;
    uint8_t attack;
    uint8_t attack_ticks;
    uint8_t hit_ticks;
    bool hurt;
} pig_fury_pig_t;

typedef struct {
    int16_t x;
    int16_t y;
    int8_t hp;
    int8_t axe;
    uint8_t dir;
    uint8_t state;
    uint8_t move_frame;
    uint8_t attack_frame;
    uint8_t anim_ticks;
} pig_fury_wolf_t;

typedef struct {
    int16_t x;
    int16_t y;
    uint16_t rotation;
    uint8_t dir;
    uint8_t state;
    bool visible;
    bool picked;
} pig_fury_axe_t;

typedef struct {
    uint32_t magic;
    uint8_t hard;
    uint8_t sound;
    uint8_t reserved[2];
} pig_fury_record_t;

typedef struct {
    int8_t heart_y[PIG_FURY_ICON_COUNT];
    uint8_t heart_phase;
    uint8_t heart_ticks;
    bool heart_idle;
    int8_t dot_x[PIG_FURY_ICON_COUNT];
    int8_t dot_target[PIG_FURY_ICON_COUNT];
    uint8_t dot_seq[PIG_FURY_ICON_COUNT];
    uint8_t dot_arrived;
    uint8_t dot_ticks;
    bool dot_idle;
} pig_fury_icons_t;

typedef struct {
    pig_fury_pig_t pig;
    pig_fury_wolf_t wolves[PIG_FURY_MAX_WOLF];
    pig_fury_axe_t axes[PIG_FURY_MAX_AXE];
    uint8_t wolf_order[PIG_FURY_MAX_WOLF]; /* live wolves, oldest first */
    uint8_t axe_order[PIG_FURY_MAX_AXE];   /* live axes, oldest first */
    uint8_t wolf_count;
    uint8_t axe_count;
    pig_fury_icons_t icons;
    pig_fury_record_t record;
    audio_player_t audio;
    uint32_t random_state;
    uint16_t score;
    uint16_t tick_ms;
    uint16_t over_ms;
    int16_t menu_offset;
    uint8_t menu_index;
    uint8_t menu_target;
    uint8_t menu_slide;
    uint8_t arrow_ticks;
    uint8_t config_item;
    uint8_t blink_ticks;
    uint8_t input_previous;
    pig_fury_screen_t screen;
    bool menu_animating;
    bool arrow_visible;
    bool value_visible;
    bool return_to_menu;
} pig_fury_game_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void pig_fury_game_init(void *context, uint32_t seed);
void pig_fury_game_deinit(void *context);
void pig_fury_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms);
void pig_fury_game_draw(const void *context);
bool pig_fury_game_wants_menu(const void *context);

#ifdef __cplusplus
}
#endif

#endif /* __PIG_FURY_GAME_H__ */
