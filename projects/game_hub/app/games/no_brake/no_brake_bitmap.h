/**
 ******************************************************************************
 * @file    no_brake_bitmap.h
 * @brief   No Brake bitmaps
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __NO_BRAKE_BITMAP_H__
#define __NO_BRAKE_BITMAP_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                   GLOBAL VARIABLE DECLARATIONS
==================================================================================================*/
/* Row-major bitmaps, MSB first (Adafruit GFX drawBitmap format). */
extern const uint8_t no_brake_car[];            /* 24 x 24 */
extern const uint8_t no_brake_choose_icon[];    /* 16 x 10 */
extern const uint8_t no_brake_tree_large[];     /* 16 x 24 */
extern const uint8_t no_brake_cloud[];          /* 24 x 8 */
extern const uint8_t no_brake_obstacle_stone[]; /* 16 x 12 */
extern const uint8_t no_brake_obstacle_barrier[];
extern const uint8_t no_brake_obstacle_car[];
extern const uint8_t no_brake_menu_play[];      /* 16 x 16 */
extern const uint8_t no_brake_menu_settings[];
extern const uint8_t no_brake_menu_charts[];
extern const uint8_t no_brake_menu_exit[];

#ifdef __cplusplus
}
#endif

#endif /* __NO_BRAKE_BITMAP_H__ */
