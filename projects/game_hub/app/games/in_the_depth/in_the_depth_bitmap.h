/**
 ******************************************************************************
 * @file    in_the_depth_bitmap.h
 * @brief   In The Depth bitmaps
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __IN_THE_DEPTH_BITMAP_H__
#define __IN_THE_DEPTH_BITMAP_H__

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
/* Play, sizes in the game source */
extern const uint8_t in_the_depth_sub[64];
extern const uint8_t in_the_depth_bomb_1[24];
extern const uint8_t in_the_depth_bomb_2[24];
extern const uint8_t in_the_depth_bomb_3[24];
extern const uint8_t in_the_depth_bomb_4[24];
extern const uint8_t in_the_depth_boom_1[32];
extern const uint8_t in_the_depth_boom_2[32];
extern const uint8_t in_the_depth_boom_3[32];
extern const uint8_t in_the_depth_boom_4[32];
extern const uint8_t in_the_depth_boom_5[32];
extern const uint8_t in_the_depth_coin[24];
extern const uint8_t in_the_depth_spike_short[32];
extern const uint8_t in_the_depth_spike_tall[64];
extern const uint8_t in_the_depth_gift[8];
extern const uint8_t in_the_depth_heart[20];
extern const uint8_t in_the_depth_shield[24];
extern const uint8_t in_the_depth_buff_heart[20];
extern const uint8_t in_the_depth_buff_shield[20];
extern const uint8_t in_the_depth_buff_coin[20];
extern const uint8_t in_the_depth_buff_nuke[20];
extern const uint8_t in_the_depth_seabottom[160];

/* Menus */
extern const uint8_t in_the_depth_menu_setting[72];
extern const uint8_t in_the_depth_menu_rank[66];
extern const uint8_t in_the_depth_menu_exit[66];
extern const uint8_t in_the_depth_fish[16];
extern const uint8_t in_the_depth_seagrass_1[32];
extern const uint8_t in_the_depth_seagrass_2[32];
extern const uint8_t in_the_depth_seagrass_3[32];
extern const uint8_t in_the_depth_seagrass_4[32];
extern const uint8_t in_the_depth_seagrass_5[32];
extern const uint8_t in_the_depth_seagrass_6[32];
extern const uint8_t in_the_depth_setting_cursor[24];
extern const uint8_t in_the_depth_skull[24];
extern const uint8_t in_the_depth_chain[80];

/* Game over */
extern const uint8_t in_the_depth_sub_sinking[512];
extern const uint8_t in_the_depth_game_over[600];
extern const uint8_t in_the_depth_retry[66];
extern const uint8_t in_the_depth_home[66];

#ifdef __cplusplus
}
#endif

#endif /* __IN_THE_DEPTH_BITMAP_H__ */
