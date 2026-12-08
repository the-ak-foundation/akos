/**
 ******************************************************************************
 * @file    mini_clock_game.h
 * @brief   Mini Clock app module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __MINI_CLOCK_GAME_H__
#define __MINI_CLOCK_GAME_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdbool.h>
#include <stdint.h>

#include "audio.h"
#include "rtc_pcf85063a.h"

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define MINI_CLOCK_ALARM_NUMBER    (10u)
#define MINI_CLOCK_EVENT_NUMBER    (10u)
#define MINI_CLOCK_LAP_NUMBER      (10u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/

typedef enum {
    MINI_CLOCK_SCREEN_MAIN = 0,
    MINI_CLOCK_SCREEN_MENU,
    MINI_CLOCK_SCREEN_ANALOG,
    MINI_CLOCK_SCREEN_ALARM,
    MINI_CLOCK_SCREEN_STOPWATCH,
    MINI_CLOCK_SCREEN_TIMER,
    MINI_CLOCK_SCREEN_WORLD,
    MINI_CLOCK_SCREEN_CALENDAR,
    MINI_CLOCK_SCREEN_SETTING,
    MINI_CLOCK_SCREEN_TIME_SETTING,
    MINI_CLOCK_SCREEN_SETTING_DISPLAY,
    MINI_CLOCK_SCREEN_SETTING_SOUND,
    MINI_CLOCK_SCREEN_RINGING,
} mini_clock_screen_t;

/* Same fields as the standalone Mini Clock EEPROM records. */
typedef struct {
    uint8_t format_12h;
    uint8_t sound_off;
    uint8_t chime_enabled;
    uint8_t alarm_sound;
    uint8_t world_country;
    uint8_t bright_level;
    uint8_t color_invert;
} mini_clock_setting_t;

typedef struct {
    uint8_t hour;
    uint8_t minute;
    uint8_t enabled;
} mini_clock_alarm_item_t;

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t start_hour;
    uint8_t start_min;
    uint8_t end_hour;
    uint8_t end_min;
    uint8_t category;
    uint8_t alarm_enabled;
    uint8_t alarm_sound;
    uint8_t repeat;
    uint8_t alarm_fired;
} mini_clock_event_t;

typedef struct {
    mini_clock_alarm_item_t alarm[MINI_CLOCK_ALARM_NUMBER];
    mini_clock_alarm_item_t edit_backup;
    uint8_t total;
    uint8_t current_item;
    uint8_t scroll_offset;
    uint8_t editing;
    uint8_t editing_alarm;
    uint8_t editing_field;
    uint8_t editing_new;
    uint8_t ringing;
} mini_clock_alarm_t;

typedef struct {
    mini_clock_event_t events[MINI_CLOCK_EVENT_NUMBER];
    mini_clock_event_t edit_backup;
    uint16_t today_year;
    uint16_t view_year;
    uint8_t today_month;
    uint8_t today_day;
    uint8_t view_month;
    uint8_t selected_day;
    uint8_t total;
    uint8_t current_event;
    uint8_t scroll_offset;
    uint8_t editing_event;
    uint8_t editing_field;
    uint8_t is_new_event;
    uint8_t ringing;
    uint8_t ringing_event;
    uint8_t mode;
} mini_clock_calendar_t;

typedef struct {
    uint32_t elapsed_ms;
    uint32_t lap_ms[MINI_CLOCK_LAP_NUMBER];
    uint8_t lap_count;
    uint8_t lap_scroll;
    bool running;
} mini_clock_stopwatch_t;

typedef struct {
    uint8_t set_hour;
    uint8_t set_min;
    uint8_t set_sec;
    uint8_t remaining_hour;
    uint8_t remaining_min;
    uint8_t remaining_sec;
    uint8_t edit_field;
    bool running;
    bool finished;
} mini_clock_timer_t;

typedef struct {
    mini_clock_alarm_t alarm;
    mini_clock_calendar_t calendar;
    mini_clock_stopwatch_t stopwatch;
    mini_clock_timer_t timer;
    mini_clock_setting_t setting;
    audio_player_t audio;
    rtc_time_t local_time;      /* time of the selected city */
    rtc_date_t local_date;
    rtc_time_t edit_time;       /* time setting screen */
    rtc_date_t edit_date;
    uint32_t last_tick;
    uint16_t rtc_poll_ms;
    uint16_t anim_ms;
    uint16_t help_ms;
    uint16_t hold_ms[3];        /* Up, Down, Mode */
    int16_t world_offset;
    uint8_t last_second;
    uint8_t screen;
    uint8_t back_screen;
    uint8_t menu_item;
    uint8_t menu_target;
    int8_t menu_direction;
    uint8_t menu_step;
    int8_t world_direction;
    uint8_t world_old_country;
    uint8_t list_item;
    uint8_t edit_field;
    uint8_t ring_source;
    uint8_t ring_elapsed_s;
    uint8_t input_previous;
    uint8_t long_fired;
    bool mode_combined;
    bool mode_used;             /* Mode was part of a combo or a long press */
    bool menu_animating;
    bool world_animating;
    bool help;
    bool ring_blink;
    bool return_to_menu;
} mini_clock_game_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void mini_clock_game_init(void *context, uint32_t seed);
void mini_clock_game_deinit(void *context);
void mini_clock_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms);
void mini_clock_game_draw(const void *context);
bool mini_clock_game_wants_menu(const void *context);

#ifdef __cplusplus
}
#endif

#endif /* __MINI_CLOCK_GAME_H__ */
