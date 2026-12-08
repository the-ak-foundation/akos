/**
 ******************************************************************************
 * @file    panda_jump_bitmap.h
 * @brief   Panda Jump bitmaps
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __PANDA_JUMP_BITMAP_H__
#define __PANDA_JUMP_BITMAP_H__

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
/* Play */
extern const uint8_t panda_jump_panda_left[32];
extern const uint8_t panda_jump_panda_right[32];
extern const uint8_t panda_jump_bamboo[64];
extern const uint8_t panda_jump_bug_left_up[10];
extern const uint8_t panda_jump_bug_right_up[10];
extern const uint8_t panda_jump_bug_left_down[8];
extern const uint8_t panda_jump_bug_right_down[8];
extern const uint8_t panda_jump_arrow[10];
extern const uint8_t panda_jump_boom[20];

/* Menu */
extern const uint8_t panda_jump_menu_play[32];
extern const uint8_t panda_jump_menu_setting[32];
extern const uint8_t panda_jump_menu_chart[48];
extern const uint8_t panda_jump_menu_exit[32];

#ifdef __cplusplus
}
#endif

#endif /* __PANDA_JUMP_BITMAP_H__ */
