/**
 ******************************************************************************
 * @file    pig_fury_bitmap.h
 * @brief   Pig Fury bitmaps
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __PIG_FURY_BITMAP_H__
#define __PIG_FURY_BITMAP_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                         GLOBAL CONSTANTS
==================================================================================================*/
/* Pig, 18 x 27 */
extern const uint8_t pig_fury_pig_idle_left[81];
extern const uint8_t pig_fury_pig_idle_right[81];
extern const uint8_t pig_fury_pig_atk_1_left[81];
extern const uint8_t pig_fury_pig_atk_1_right[81];
extern const uint8_t pig_fury_pig_atk_2_left[81];
extern const uint8_t pig_fury_pig_atk_2_right[81];
extern const uint8_t pig_fury_pig_atk_3_left[81];
extern const uint8_t pig_fury_pig_atk_3_right[81];
extern const uint8_t pig_fury_pig_jump[81];
extern const uint8_t pig_fury_pig_fall[81];
extern const uint8_t pig_fury_pig_kick_left[81];
extern const uint8_t pig_fury_pig_kick_right[81];
extern const uint8_t pig_fury_pig_atk_throw_left[81];
extern const uint8_t pig_fury_pig_atk_throw_right[81];

/* Wolf, 18 x 27 */
extern const uint8_t pig_fury_wolf_run_1_left[81];
extern const uint8_t pig_fury_wolf_run_2_left[81];
extern const uint8_t pig_fury_wolf_run_3_left[81];
extern const uint8_t pig_fury_wolf_run_4_left[81];
extern const uint8_t pig_fury_wolf_run_1_right[81];
extern const uint8_t pig_fury_wolf_run_2_right[81];
extern const uint8_t pig_fury_wolf_run_3_right[81];
extern const uint8_t pig_fury_wolf_run_4_right[81];
extern const uint8_t pig_fury_wolf_hit_left[81];
extern const uint8_t pig_fury_wolf_hit_right[81];
extern const uint8_t pig_fury_wolf_knockback_left[81];
extern const uint8_t pig_fury_wolf_knockback_right[81];
extern const uint8_t pig_fury_wolf_dead[81];
extern const uint8_t pig_fury_wolf_atk_left_1[81];
extern const uint8_t pig_fury_wolf_atk_left_2[81];
extern const uint8_t pig_fury_wolf_atk_left_3[81];
extern const uint8_t pig_fury_wolf_atk_right_1[81];
extern const uint8_t pig_fury_wolf_atk_right_2[81];
extern const uint8_t pig_fury_wolf_atk_right_3[81];

/* Axe, 13 x 6 */
extern const uint8_t pig_fury_axe_left[12];
extern const uint8_t pig_fury_axe_right[12];

/* Menu */
extern const uint8_t pig_fury_menu_gameplay[320];
extern const uint8_t pig_fury_menu_config[320];
extern const uint8_t pig_fury_menu_arrow_left[11];
extern const uint8_t pig_fury_menu_arrow_right[11];
extern const uint8_t pig_fury_heart[6];

/* Config */
extern const uint8_t pig_fury_menu_config_gamemode_white[39];
extern const uint8_t pig_fury_menu_config_gamemode_black[39];
extern const uint8_t pig_fury_menu_config_sound_white[39];
extern const uint8_t pig_fury_menu_config_sound_black[39];
extern const uint8_t pig_fury_menu_config_exit_white[39];
extern const uint8_t pig_fury_menu_config_exit_black[39];
extern const uint8_t pig_fury_config_gamemode[63];
extern const uint8_t pig_fury_config_gamemode_normal[42];
extern const uint8_t pig_fury_config_gamemode_hard[28];
extern const uint8_t pig_fury_config_gamesound[70];
extern const uint8_t pig_fury_config_gamesound_on[14];
extern const uint8_t pig_fury_config_gamesound_off[21];
extern const uint8_t pig_fury_config_exit[70];

/* Game over */
extern const uint8_t pig_fury_gameover[304];
extern const uint8_t pig_fury_head_wolf[72];

#ifdef __cplusplus
}
#endif

#endif /* __PIG_FURY_BITMAP_H__ */
