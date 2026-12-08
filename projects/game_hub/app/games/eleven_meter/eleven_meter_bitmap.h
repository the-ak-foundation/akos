/**
 ******************************************************************************
 * @file    eleven_meter_bitmap.h
 * @brief   Eleven Meter bitmaps
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __ELEVEN_METER_BITMAP_H__
#define __ELEVEN_METER_BITMAP_H__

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
extern const uint8_t eleven_meter_penalty_ball[7];
extern const uint8_t eleven_meter_penalty_keeper_idle[200];
extern const uint8_t eleven_meter_penalty_keeper_dive_left[200];
extern const uint8_t eleven_meter_penalty_keeper_dive_right[200];
extern const uint8_t eleven_meter_penalty_shooter_prepare[200];
extern const uint8_t eleven_meter_penalty_goal[456];

#ifdef __cplusplus
}
#endif

#endif /* __ELEVEN_METER_BITMAP_H__ */
