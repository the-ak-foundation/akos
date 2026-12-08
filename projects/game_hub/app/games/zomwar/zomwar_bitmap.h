/**
 ******************************************************************************
 * @file    zomwar_bitmap.h
 * @brief   Zomwar bitmaps
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __ZOMWAR_BITMAP_H__
#define __ZOMWAR_BITMAP_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                       GLOBAL VARIABLES
==================================================================================================*/

/* Row-major, MSB-first bitmaps (draw with gfx_draw_bitmap_rows). */
extern const uint8_t zomwar_gunner_i[40];
extern const uint8_t zomwar_gunner_ii[40];
extern const uint8_t zomwar_bullet[5];
extern const uint8_t zomwar_zombie_i[40];
extern const uint8_t zomwar_zombie_ii[40];
extern const uint8_t zomwar_zombie_iii[40];
extern const uint8_t zomwar_car_i[20];
extern const uint8_t zomwar_car_ii[20];
extern const uint8_t zomwar_car_iii[20];
extern const uint8_t zomwar_tombstone[10];
extern const uint8_t zomwar_bang_i[30];
extern const uint8_t zomwar_bang_ii[30];
extern const uint8_t zomwar_bang_iii[20];
extern const uint8_t zomwar_warning[28];
extern const uint8_t zomwar_tomb_rip[1024];
extern const uint8_t zomwar_branch_right[119];
extern const uint8_t zomwar_branch_left[119];
extern const uint8_t zomwar_grass[512];
extern const uint8_t zomwar_speaker_1[7];
extern const uint8_t zomwar_speaker_2[7];
extern const uint8_t zomwar_skull[16];
extern const uint8_t zomwar_spider[32];
extern const uint8_t zomwar_tombstone_rank[88];
extern const uint8_t zomwar_spiderweb_l[32];
extern const uint8_t zomwar_spiderweb_r[32];

#ifdef __cplusplus
}
#endif

#endif /* __ZOMWAR_BITMAP_H__ */
