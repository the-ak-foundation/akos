/**
 ******************************************************************************
 * @file    mini_clock_bitmap.h
 * @brief   Mini Clock bitmaps
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __MINI_CLOCK_BITMAP_H__
#define __MINI_CLOCK_BITMAP_H__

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
extern const uint8_t mini_clock_clock_menu_clock[66];
extern const uint8_t mini_clock_clock_menu_alarm[66];
extern const uint8_t mini_clock_clock_menu_stopwatch[66];
extern const uint8_t mini_clock_clock_menu_timer[66];
extern const uint8_t mini_clock_world_clock[66];
extern const uint8_t mini_clock_calendar_display[66];
extern const uint8_t mini_clock_clock_menu_setting[66];
extern const uint8_t mini_clock_clock_menu_exit[66];
extern const uint8_t mini_clock_clock_4[22];
extern const uint8_t mini_clock_monitor[22];
extern const uint8_t mini_clock_volume_2[22];
extern const uint8_t mini_clock_rotate_ccw[22];
extern const uint8_t mini_clock_log_out[22];
extern const uint8_t mini_clock_clock_setting_speaker_on[7];
extern const uint8_t mini_clock_clock_setting_speaker_off[7];
extern const uint8_t mini_clock_bell_ring[22];
extern const uint8_t mini_clock_bell_off[22];

#ifdef __cplusplus
}
#endif

#endif /* __MINI_CLOCK_BITMAP_H__ */
