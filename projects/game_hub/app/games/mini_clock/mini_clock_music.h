/**
 ******************************************************************************
 * @file    mini_clock_music.h
 * @brief   Mini Clock alarm melodies
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __MINI_CLOCK_MUSIC_H__
#define __MINI_CLOCK_MUSIC_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "buzzer_music.h"

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                       GLOBAL VARIABLES
==================================================================================================*/

/* Alarm melodies, in the order of the Sound > Alarm setting. Duration unit is 10 ms. */
extern const Tone_TypeDef mini_clock_tones_adventure_theme[56];
extern const Tone_TypeDef mini_clock_tones_space_trip[45];
extern const Tone_TypeDef mini_clock_tones_battle_ready[40];
extern const Tone_TypeDef mini_clock_tones_alarm_classic[37];
extern const Tone_TypeDef mini_clock_tones_alarm_rising[35];
extern const Tone_TypeDef mini_clock_tones_alarm_beep_beep[27];
extern const Tone_TypeDef mini_clock_tones_alarm_morning[26];
extern const Tone_TypeDef mini_clock_tones_alarm_urgent[27];

#ifdef __cplusplus
}
#endif

#endif /* __MINI_CLOCK_MUSIC_H__ */
