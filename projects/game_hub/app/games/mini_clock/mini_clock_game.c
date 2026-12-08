/**
 ******************************************************************************
 * @file    mini_clock_game.c
 * @brief   Mini Clock app module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

/*
 * Port of Mini Clock (https://github.com/caotrongphuoc/mini-clock, MIT, Copyright (c) 2022
 * AK Foundation). The original runs each clock object as an AK task; here the same object logic
 * runs from the Game Hub update loop.
 *
 * Time keeping: the original reads a PCF85063A RTC on the Qwiic/Grove connector. When that module
 * is plugged in, it is read here too. Without it, the clock counts from the kernel tick after the
 * time has been set once, and keeps counting while other games run, until the kit is powered off.
 * As in the original, the time base is Vietnam time (UTC+7) and the selected city sets the time
 * zone of every screen.
 *
 * Alarms, the countdown timer and calendar reminders ring only while the Mini Clock app is open,
 * since the Game Hub runs one app at a time.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "mini_clock_game.h"

#include <stddef.h>
#include <string.h>

#include "akos.h"
#include "display.h"
#include "eeprom.h"
#include "game_input.h"
#include "graphics.h"
#include "mini_clock_bitmap.h"
#include "mini_clock_music.h"
#include "xprintf.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/

/* Screen */
#define MC_LCD_WIDTH  (128)
#define MC_LCD_HEIGHT (64)
#define MC_CHAR_W     (6)

/* Buttons */
#define MC_LONG_PRESS_MS (2000u)
#define MC_BUTTON_UP     (0u)
#define MC_BUTTON_DOWN   (1u)
#define MC_BUTTON_MODE   (2u)

/* Button events, in the order they are handled within one update */
#define MC_EV_MODE      (0x01u)
#define MC_EV_UP        (0x02u)
#define MC_EV_DOWN      (0x04u)
#define MC_EV_MODE_UP   (0x08u)
#define MC_EV_MODE_DOWN (0x10u)
#define MC_EV_LONG_MODE (0x20u)
#define MC_EV_LONG_UP   (0x40u)
#define MC_EV_LONG_DOWN (0x80u)

/* Timing */
#define MC_RTC_POLL_MS       (100u)
#define MC_RTC_RETRY_MS      (5000u)
#define MC_ANIM_TICK_MS      (50u)
#define MC_HELP_MS           (5000u)
#define MC_RING_REPEAT_S     (5u)
#define MC_RING_TIMEOUT_S    (60u)

/* EEPROM: the standalone addresses (0x0010, 0x0100, 0x0200) are used by other Game Hub games. */
#define MC_EEPROM_SETTING_ADDR  (0x0400u)
#define MC_EEPROM_ALARM_ADDR    (0x0420u)
#define MC_EEPROM_CALENDAR_ADDR (0x0460u)
#define MC_EEPROM_MAGIC         (0x6D63636Bu) /* "mcck" */

/* Main screen */
#define MAIN_CONTENT_X     (1)
#define MAIN_WEEKDAY_SEG_W ((MC_LCD_WIDTH - 2 * MAIN_CONTENT_X) / 7)
#define MAIN_TIME_X        (16)
#define MAIN_TIME_Y        (27)
#define MAIN_DATE_X        (34)
#define MAIN_DATE_Y        (54)
#define MAIN_SELECT_PAD_X  (2)
#define MAIN_SELECT_PAD_Y  (1)

/* Menu */
#define MENU_ITEM_NUMBER   (9u)
#define MENU_ICON_X        (53)
#define MENU_ICON_Y        (17)
#define MENU_ICON_SIZE     (22)
#define MENU_ANIMATION_END (64)
#define MENU_ANIM_FRAMES   (8u)

/* Analog */
#define ANALOG_CX         (64)
#define ANALOG_CY         (32)
#define ANALOG_R          (30)
#define ANALOG_TICK_MAJOR (5)
#define ANALOG_TICK_MINOR (3)
#define ANALOG_HOUR_LEN   (13)
#define ANALOG_MIN_LEN    (20)
#define ANALOG_SEC_LEN    (27)
#define ANALOG_HUB_R      (2)
#define ANALOG_NUM_R      (21)

/* Alarm */
#define ALARM_LIST_VISIBLE (3u)
#define ALARM_NEW_HOUR     (8u)
#define ALARM_NEW_MINUTE   (0u)

/* Calendar */
#define CALENDAR_LIST_VISIBLE   (2u)
#define CALENDAR_EVENT_NONE     (255u)
#define CALENDAR_NEW_START_HOUR (8u)
#define CALENDAR_NEW_END_HOUR   (9u)
#define CALENDAR_COL_W          (18)
#define CALENDAR_ROW_H          (9)
#define CALENDAR_GRID_Y         (19)

/* Timer */
#define TIMER_HOUR_MAX (23u)

/* Setting lists */
#define SETTING_FRAME_X    (2)
#define SETTING_FRAME_Y_1  (2)
#define SETTING_FRAME_STEP (12)
#define SETTING_FRAME_W    (124)
#define SETTING_FRAME_H    (11)
#define SETTING_FRAME_R    (2)
#define SETTING_ITEM_NUMBER         (5u)
#define SETTING_DISPLAY_ITEM_NUMBER (4u)
#define SETTING_SOUND_ITEM_NUMBER   (4u)
#define BRIGHT_LEVEL_NUMBER         (3u)
#define ALARM_SOUND_NUMBER          (8u)
#define DEFAULT_CONTRAST            (0xCFu)

/* Time setting */
#define TIME_SETTING_YEAR_MIN (2000u)
#define TIME_SETTING_YEAR_MAX (2099u)
#define TIME_SETTING_SAVE_X   (110)

/* Ringing */
#define RINGING_TITLE_Y (5)
#define RINGING_TIME_Y  (30)
#define RINGING_HINT_Y  (52)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/

enum {
    MENU_CLOCK = 0,
    MENU_ANALOG,
    MENU_ALARM,
    MENU_STOPWATCH,
    MENU_TIMER,
    MENU_WORLD_CLOCK,
    MENU_CALENDAR,
    MENU_SETTING,
    MENU_EXIT,
};

enum {
    ALARM_EDIT_HOUR = 0,
    ALARM_EDIT_MINUTE,
    ALARM_EDIT_ENABLE,
    ALARM_EDIT_DELETE,
    ALARM_EDIT_SAVE,
};

enum {
    TIMER_EDIT_HOUR = 0,
    TIMER_EDIT_MIN,
    TIMER_EDIT_SEC,
};

enum {
    CALENDAR_MODE_MONTH = 0,
    CALENDAR_MODE_LIST,
    CALENDAR_MODE_EDIT,
};

enum {
    CALENDAR_FIELD_YEAR = 0,
    CALENDAR_FIELD_MONTH,
    CALENDAR_FIELD_DAY,
    CALENDAR_FIELD_CATEGORY,
    CALENDAR_FIELD_START_HOUR,
    CALENDAR_FIELD_START_MIN,
    CALENDAR_FIELD_END_HOUR,
    CALENDAR_FIELD_END_MIN,
    CALENDAR_FIELD_ALARM,
    CALENDAR_FIELD_MAX,
};

enum {
    CALENDAR_CATEGORY_WORK = 0,
    CALENDAR_CATEGORY_MEETING,
    CALENDAR_CATEGORY_PERSONAL,
    CALENDAR_CATEGORY_REMINDER,
    CALENDAR_CATEGORY_MAX,
};

enum {
    SETTING_TIME = 0,
    SETTING_DISPLAY,
    SETTING_SOUND,
    SETTING_RESET,
    SETTING_EXIT,
};

enum {
    SETTING_DISPLAY_FORMAT = 0,
    SETTING_DISPLAY_COLOR,
    SETTING_DISPLAY_BRIGHT,
    SETTING_DISPLAY_BACK,
};

enum {
    SETTING_SOUND_MUTE = 0,
    SETTING_SOUND_CHIME,
    SETTING_SOUND_ALARM,
    SETTING_SOUND_BACK,
};

enum {
    TIME_SETTING_YEAR = 0,
    TIME_SETTING_MONTH,
    TIME_SETTING_DATE,
    TIME_SETTING_WEEKDAY,
    TIME_SETTING_HOUR,
    TIME_SETTING_MIN,
    TIME_SETTING_SEC,
    TIME_SETTING_SAVE,
};

enum {
    RING_SOURCE_ALARM = 0,
    RING_SOURCE_TIMER,
    RING_SOURCE_CALENDAR,
    RING_SOURCE_NONE,
};

typedef struct {
    const char *name;
    int16_t offset_minutes; /* offset from Vietnam (UTC+7) */
    const char *utc_label;
} mc_country_t;

typedef struct {
    uint32_t magic_number;
    mini_clock_setting_t data;
    uint8_t check_sum;
} mc_setting_record_t;

typedef struct {
    uint8_t total;
    mini_clock_alarm_item_t alarm[MINI_CLOCK_ALARM_NUMBER];
} mc_alarm_bank_t;

typedef struct {
    uint32_t magic_number;
    mc_alarm_bank_t data;
    uint8_t check_sum;
} mc_alarm_record_t;

typedef struct {
    uint8_t total;
    mini_clock_event_t events[MINI_CLOCK_EVENT_NUMBER];
} mc_calendar_bank_t;

typedef struct {
    uint32_t magic_number;
    mc_calendar_bank_t data;
    uint8_t check_sum;
} mc_calendar_record_t;

/* Wall clock kept outside the app context so it keeps counting while other games run. */
typedef struct {
    rtc_time_t time; /* Vietnam time */
    rtc_date_t date;
    uint32_t tick;   /* kernel tick (ms) that matches time */
    uint32_t rtc_tick;
    uint8_t rtc_last_sec;
    bool valid;      /* the time was set or read from the RTC */
    bool rtc_present;
    bool started;
    /* Minute of the day + 1 when an alarm or a reminder last rang, 0 = none. Kept here so that
     * leaving and reopening the app within that minute does not ring again. */
    uint16_t alarm_fired_minute;
    uint16_t event_fired_minute;
} mc_wall_clock_t;

/*==================================================================================================
*                                       LOCAL CONSTANTS
==================================================================================================*/

static const mc_country_t mc_country[] = {
    {"Vietnam", 0, "UTC+7"},       {"England", -420, "UTC+0"},    {"Portugal", -420, "UTC+0"},
    {"France", -360, "UTC+1"},     {"Germany", -360, "UTC+1"},    {"Egypt", -300, "UTC+2"},
    {"Greece", -300, "UTC+2"},     {"Moscow", -240, "UTC+3"},     {"Dubai", -180, "UTC+4"},
    {"Iran", -210, "UTC+3:30"},    {"Pakistan", -120, "UTC+5"},   {"India", -90, "UTC+5:30"},
    {"Dhaka", -60, "UTC+6"},       {"Myanmar", -30, "UTC+6:30"},  {"Thailand", 0, "UTC+7"},
    {"Jakarta", 0, "UTC+7"},       {"Singapore", 60, "UTC+8"},    {"China", 60, "UTC+8"},
    {"Korea", 120, "UTC+9"},       {"Japan", 120, "UTC+9"},       {"Adelaide", 150, "UTC+9:30"},
    {"Sydney", 180, "UTC+10"},     {"Auckland", 300, "UTC+12"},   {"Azores", -480, "UTC-1"},
    {"Brazil", -600, "UTC-3"},     {"Caracas", -660, "UTC-4"},    {"USA", -720, "UTC-5"},
    {"Chicago", -780, "UTC-6"},    {"Denver", -840, "UTC-7"},     {"LA", -900, "UTC-8"},
    {"Alaska", -960, "UTC-9"},     {"Hawaii", -1020, "UTC-10"},
};
#define MC_COUNTRY_NUMBER ((uint8_t)(sizeof(mc_country) / sizeof(mc_country[0])))

static const Tone_TypeDef *const mc_alarm_tones[ALARM_SOUND_NUMBER] = {
    mini_clock_tones_adventure_theme, mini_clock_tones_space_trip,
    mini_clock_tones_battle_ready,    mini_clock_tones_alarm_classic,
    mini_clock_tones_alarm_rising,    mini_clock_tones_alarm_beep_beep,
    mini_clock_tones_alarm_morning,   mini_clock_tones_alarm_urgent,
};

static const char *const mc_alarm_sound_name[ALARM_SOUND_NUMBER] = {
    "Adventure", "Space", "Battle", "Alarm 1", "Alarm 2", "Beep", "Morning", "Urgent",
};

static const uint8_t mc_ease_offsets[MENU_ANIM_FRAMES + 1u] = {0, 2, 8, 20, 32, 44, 56, 62, 64};

static const uint8_t *const mc_menu_bitmap[MENU_ITEM_NUMBER] = {
    mini_clock_clock_menu_clock,     mini_clock_clock_menu_clock, mini_clock_clock_menu_alarm,
    mini_clock_clock_menu_stopwatch, mini_clock_clock_menu_timer, mini_clock_world_clock,
    mini_clock_calendar_display,     mini_clock_clock_menu_setting, mini_clock_clock_menu_exit,
};

static const char *const mc_menu_name[MENU_ITEM_NUMBER] = {
    "Digital", "Analog", "Alarm", "Stopwatch", "Timer", "World Clock", "Calendar", "Setting",
    "Exit",
};

static const char *const mc_weekday_short[8] = {"--", "MO", "TU", "WE", "TH", "FR", "SA", "SU"};

static const char *const mc_month_name[13] = {"",    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                              "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static const char *const mc_dow_name[7] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"};

static const char *const mc_category_name[CALENDAR_CATEGORY_MAX] = {
    "Work", "Meeting", "Personal", "Reminder",
};

static const char *const mc_field_label[CALENDAR_FIELD_MAX] = {
    "Year", "Month", "Day", "Category", "Start H", "Start M", "End H", "End M", "Alarm",
};

static const char *const mc_setting_name[SETTING_ITEM_NUMBER] = {
    "Time", "Display", "Sound", "Reset", "Exit",
};

static const uint8_t *const mc_setting_bitmap[SETTING_ITEM_NUMBER] = {
    mini_clock_clock_4, mini_clock_monitor, mini_clock_volume_2, mini_clock_rotate_ccw,
    mini_clock_log_out,
};

static const char *const mc_setting_display_name[SETTING_DISPLAY_ITEM_NUMBER] = {
    "Format", "Color", "Bright", "Back",
};

static const uint8_t mc_bright_value[BRIGHT_LEVEL_NUMBER] = {0x20u, 0x80u, 0xCFu};

static const char *const mc_bright_label[BRIGHT_LEVEL_NUMBER] = {"[LO]", "[MD]", "[HI]"};

static const char *const mc_setting_sound_name[SETTING_SOUND_ITEM_NUMBER] = {
    "Mute", "Chime", "Alarm", "Back",
};

static const char *const mc_ring_title[RING_SOURCE_NONE] = {"ALARM", "TIMER", "EVENT"};

/* sin(k * 6 degrees) * 10000 for k = 0..15 */
static const int16_t mc_sine_quarter[16] = {0,    1045, 2079, 3090, 4067, 5000, 5878, 6691,
                                            7431, 8090, 8660, 9135, 9511, 9781, 9945, 10000};

/*==================================================================================================
*                                         LOCAL VARIABLES
==================================================================================================*/
static mc_wall_clock_t mc_wall;

/*==================================================================================================
*                                       LOCAL FUNCTIONS
==================================================================================================*/

/*----------------------------------------------------------------------------------------------
 * Date helpers
 *--------------------------------------------------------------------------------------------*/
static uint8_t mc_is_leap(uint16_t year) {
    return (((year % 4u) == 0u) && (((year % 100u) != 0u) || ((year % 400u) == 0u))) ? 1u : 0u;
}

static uint8_t mc_days_in_month(uint16_t year, uint8_t month) {
    static const uint8_t days[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if ((month < 1u) || (month > 12u)) {
        return 30u;
    }
    if ((month == 2u) && (mc_is_leap(year) != 0u)) {
        return 29u;
    }
    return days[month];
}

/* RTC_WEEKDAY_MON (1) .. RTC_WEEKDAY_SUN (7), Sakamoto's method */
static uint8_t mc_weekday(uint16_t year, uint8_t month, uint8_t day) {
    static const uint8_t offset[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    uint8_t dow;

    if (month < 3u) {
        year--;
    }
    dow = (uint8_t)((year + year / 4u - year / 100u + year / 400u + offset[month - 1u] + day) % 7u);
    return (dow == 0u) ? RTC_WEEKDAY_SUN : dow;
}

static void mc_next_day(rtc_date_t *date) {
    date->weekday = (date->weekday >= RTC_WEEKDAY_SUN) ? RTC_WEEKDAY_MON
                                                       : (uint8_t)(date->weekday + 1u);
    if (++date->date <= mc_days_in_month(date->year, date->month)) {
        return;
    }
    date->date = 1u;
    if (++date->month <= 12u) {
        return;
    }
    date->month = 1u;
    date->year++;
}

static void mc_add_seconds(rtc_time_t *time, rtc_date_t *date, uint32_t seconds) {
    uint32_t total = (uint32_t)time->hour * 3600u + (uint32_t)time->min * 60u + time->sec + seconds;
    uint32_t days = total / 86400u;

    total %= 86400u;
    time->hour = (uint8_t)(total / 3600u);
    time->min = (uint8_t)((total / 60u) % 60u);
    time->sec = (uint8_t)(total % 60u);
    while (days-- > 0u) {
        mc_next_day(date);
    }
}

static void mc_adjust_timezone(const rtc_time_t *in_time, const rtc_date_t *in_date,
                               int16_t offset_minutes, rtc_time_t *out_time,
                               rtc_date_t *out_date) {
    int32_t total = (int32_t)in_time->hour * 60 + in_time->min + offset_minutes;

    *out_time = *in_time;
    *out_date = *in_date;
    if (total >= 1440) {
        total -= 1440;
        mc_next_day(out_date);
    } else if (total < 0) {
        total += 1440;
        out_date->weekday = (out_date->weekday <= RTC_WEEKDAY_MON) ? RTC_WEEKDAY_SUN
                                                                   : (uint8_t)(out_date->weekday - 1u);
        if (out_date->date > 1u) {
            out_date->date--;
        } else {
            if (out_date->month <= 1u) {
                out_date->month = 12u;
                out_date->year--;
            } else {
                out_date->month--;
            }
            out_date->date = mc_days_in_month(out_date->year, out_date->month);
        }
    }
    out_time->hour = (uint8_t)(total / 60);
    out_time->min = (uint8_t)(total % 60);
}

/*----------------------------------------------------------------------------------------------
 * Wall clock: PCF85063A when present, kernel tick otherwise
 *--------------------------------------------------------------------------------------------*/
static void mc_wall_advance(uint32_t now) {
    uint32_t seconds = (now - mc_wall.tick) / 1000u;

    if (seconds > 0u) {
        mc_add_seconds(&mc_wall.time, &mc_wall.date, seconds);
        mc_wall.tick += seconds * 1000u;
    }
}

static void mc_wall_rtc_sync(uint32_t now) {
    rtc_time_t time;
    rtc_date_t date;
    bool time_lost = false;

    mc_wall.rtc_tick = now;
    if (!rtc_pcf85063a_read(&time, &date, &time_lost)) {
        mc_wall.rtc_present = false;
        return;
    }
    mc_wall.rtc_present = true;
    if (time_lost) {
        /* The module lost power: give it the time we still count, if any. */
        if (mc_wall.valid) {
            mc_wall_advance(now);
            (void)rtc_pcf85063a_write(&mc_wall.time, &mc_wall.date);
        }
        return;
    }
    /* Align the counter to the RTC second edge. */
    if (!mc_wall.valid || (time.sec != mc_wall.rtc_last_sec)) {
        mc_wall.time = time;
        mc_wall.date = date;
        if ((mc_wall.date.weekday < RTC_WEEKDAY_MON) || (mc_wall.date.weekday > RTC_WEEKDAY_SUN)) {
            mc_wall.date.weekday = mc_weekday(date.year, date.month, date.date);
        }
        mc_wall.tick = now;
        mc_wall.valid = true;
    }
    mc_wall.rtc_last_sec = time.sec;
}

static void mc_wall_service(uint32_t now) {
    uint32_t period = mc_wall.rtc_present ? MC_RTC_POLL_MS : MC_RTC_RETRY_MS;

    if ((uint32_t)(now - mc_wall.rtc_tick) >= period) {
        mc_wall_rtc_sync(now);
    }
    mc_wall_advance(now);
}

static void mc_wall_set(const rtc_time_t *time, const rtc_date_t *date, uint32_t now) {
    mc_wall.time = *time;
    mc_wall.date = *date;
    mc_wall.tick = now;
    mc_wall.valid = true;
    mc_wall.rtc_last_sec = time->sec;
    if (rtc_pcf85063a_write(time, date)) {
        mc_wall.rtc_present = true;
        mc_wall.rtc_tick = now;
    }
}

/*----------------------------------------------------------------------------------------------
 * Helpers
 *--------------------------------------------------------------------------------------------*/
static uint32_t mc_now(void) {
    return akos_thread_get_tick();
}

static int16_t mc_offset_minutes(const mini_clock_game_t *game) {
    return mc_country[(game->setting.world_country < MC_COUNTRY_NUMBER) ? game->setting.world_country
                                                                        : 0u]
        .offset_minutes;
}

static void mc_update_local(mini_clock_game_t *game) {
    mc_adjust_timezone(&mc_wall.time, &mc_wall.date, mc_offset_minutes(game), &game->local_time,
                       &game->local_date);
}

static void mc_sound(mini_clock_game_t *game, const Tone_TypeDef *tones) {
    if (game->setting.sound_off == 0u) {
        audio_play_sequence(&game->audio, tones);
    }
}

static const Tone_TypeDef *mc_alarm_tone(const mini_clock_game_t *game) {
    return mc_alarm_tones[(game->setting.alarm_sound < ALARM_SOUND_NUMBER) ? game->setting.alarm_sound
                                                                           : 0u];
}

static void mc_text(int16_t x, int16_t y, const char *text, uint8_t size, bool on) {
    gfx_draw_text_at(x, y, text, size, on);
}

static void mc_text_center(int16_t y, const char *text, uint8_t size, bool on) {
    int16_t width = (int16_t)(strlen(text) * MC_CHAR_W * size);

    mc_text((int16_t)((MC_LCD_WIDTH - width) / 2), y, text, size, on);
}

static void mc_format_time(char *buffer, const rtc_time_t *time, uint8_t use_12h) {
    uint8_t hour = time->hour;

    if (use_12h != 0u) {
        hour = (uint8_t)(hour % 12u);
        if (hour == 0u) {
            hour = 12u;
        }
    }
    xsprintf(buffer, "%02u:%02u:%02u", hour, time->min, time->sec);
}

static void mc_format_date(char *buffer, const rtc_date_t *date) {
    xsprintf(buffer, "%04u-%02u-%02u", date->year, date->month, date->date);
}

static void mc_enter(mini_clock_game_t *game, mini_clock_screen_t screen);

/*----------------------------------------------------------------------------------------------
 * EEPROM
 *--------------------------------------------------------------------------------------------*/
static uint8_t mc_checksum(const void *data, uint32_t size) {
    const uint8_t *bytes = (const uint8_t *)data;
    uint8_t check_sum = 0u;

    for (uint32_t index = 0u; index < size; index++) {
        check_sum = (uint8_t)(check_sum + bytes[index]);
    }
    return check_sum;
}

static void mc_setting_default(mini_clock_setting_t *setting) {
    memset(setting, 0, sizeof(*setting));
    setting->bright_level = BRIGHT_LEVEL_NUMBER - 1u;
}

static void mc_setting_read(mini_clock_game_t *game) {
    mc_setting_record_t record;

    if (eeprom_read(MC_EEPROM_SETTING_ADDR, &record, sizeof(record)) &&
        (record.magic_number == MC_EEPROM_MAGIC) &&
        (record.check_sum ==
         mc_checksum(&record, sizeof(uint32_t) + sizeof(mini_clock_setting_t)))) {
        game->setting = record.data;
    } else {
        mc_setting_default(&game->setting);
    }
    if (game->setting.alarm_sound >= ALARM_SOUND_NUMBER) {
        game->setting.alarm_sound = 0u;
    }
    if (game->setting.world_country >= MC_COUNTRY_NUMBER) {
        game->setting.world_country = 0u;
    }
    if (game->setting.bright_level >= BRIGHT_LEVEL_NUMBER) {
        game->setting.bright_level = BRIGHT_LEVEL_NUMBER - 1u;
    }
}

static void mc_setting_write(const mini_clock_game_t *game) {
    mc_setting_record_t record;

    memset(&record, 0, sizeof(record));
    record.magic_number = MC_EEPROM_MAGIC;
    record.data = game->setting;
    record.check_sum = mc_checksum(&record, sizeof(uint32_t) + sizeof(mini_clock_setting_t));
    (void)eeprom_write(MC_EEPROM_SETTING_ADDR, &record, sizeof(record));
}

static void mc_alarm_load(mini_clock_game_t *game) {
    mc_alarm_record_t record;

    if (eeprom_read(MC_EEPROM_ALARM_ADDR, &record, sizeof(record)) &&
        (record.magic_number == MC_EEPROM_MAGIC) &&
        (record.check_sum == mc_checksum(&record, sizeof(uint32_t) + sizeof(mc_alarm_bank_t))) &&
        (record.data.total <= MINI_CLOCK_ALARM_NUMBER)) {
        game->alarm.total = record.data.total;
        memcpy(game->alarm.alarm, record.data.alarm, sizeof(game->alarm.alarm));
    }
}

static void mc_alarm_save(const mini_clock_game_t *game) {
    mc_alarm_record_t record;

    memset(&record, 0, sizeof(record));
    record.magic_number = MC_EEPROM_MAGIC;
    record.data.total = game->alarm.total;
    memcpy(record.data.alarm, game->alarm.alarm, sizeof(record.data.alarm));
    record.check_sum = mc_checksum(&record, sizeof(uint32_t) + sizeof(mc_alarm_bank_t));
    (void)eeprom_write(MC_EEPROM_ALARM_ADDR, &record, sizeof(record));
}

static void mc_calendar_load(mini_clock_game_t *game) {
    mc_calendar_record_t record;

    if (eeprom_read(MC_EEPROM_CALENDAR_ADDR, &record, sizeof(record)) &&
        (record.magic_number == MC_EEPROM_MAGIC) &&
        (record.check_sum ==
         mc_checksum(&record, sizeof(uint32_t) + sizeof(mc_calendar_bank_t))) &&
        (record.data.total <= MINI_CLOCK_EVENT_NUMBER)) {
        game->calendar.total = record.data.total;
        memcpy(game->calendar.events, record.data.events, sizeof(game->calendar.events));
    }
}

static void mc_calendar_save(const mini_clock_game_t *game) {
    mc_calendar_record_t record;

    memset(&record, 0, sizeof(record));
    record.magic_number = MC_EEPROM_MAGIC;
    record.data.total = game->calendar.total;
    memcpy(record.data.events, game->calendar.events, sizeof(record.data.events));
    record.check_sum = mc_checksum(&record, sizeof(uint32_t) + sizeof(mc_calendar_bank_t));
    (void)eeprom_write(MC_EEPROM_CALENDAR_ADDR, &record, sizeof(record));
}

/*----------------------------------------------------------------------------------------------
 * Display settings
 *--------------------------------------------------------------------------------------------*/
static void mc_display_apply(const mini_clock_game_t *game) {
    (void)display_set_contrast(mc_bright_value[game->setting.bright_level]);
    (void)display_set_invert(game->setting.color_invert != 0u);
}

/*----------------------------------------------------------------------------------------------
 * Ringing (one screen for the alarm, the timer and calendar reminders)
 *--------------------------------------------------------------------------------------------*/
static void mc_timer_reload(mini_clock_timer_t *timer) {
    timer->remaining_hour = timer->set_hour;
    timer->remaining_min = timer->set_min;
    timer->remaining_sec = timer->set_sec;
}

static void mc_timer_dismiss(mini_clock_game_t *game) {
    game->timer.running = false;
    game->timer.finished = false;
    mc_timer_reload(&game->timer);
    audio_stop(&game->audio);
}

/* Tell the source to stop ringing. */
static void mc_ring_dismiss_source(mini_clock_game_t *game) {
    switch (game->ring_source) {
        case RING_SOURCE_ALARM:
            game->alarm.ringing = 0u;
            audio_stop(&game->audio);
            break;
        case RING_SOURCE_TIMER:
            mc_timer_dismiss(game);
            break;
        case RING_SOURCE_CALENDAR:
            game->calendar.ringing = 0u;
            audio_stop(&game->audio);
            break;
        default:
            break;
    }
    game->ring_source = RING_SOURCE_NONE;
}

static void mc_ring_request(mini_clock_game_t *game, uint8_t source) {
    /* A second source pre-empts the first, which is dismissed so it does not stay latched. */
    mc_ring_dismiss_source(game);
    game->ring_source = source;
    game->ring_elapsed_s = 0u;
    mc_sound(game, mc_alarm_tone(game));
    mc_enter(game, MINI_CLOCK_SCREEN_RINGING);
}

static void mc_ring_leave(mini_clock_game_t *game) {
    mc_ring_dismiss_source(game);
    mc_enter(game, MINI_CLOCK_SCREEN_MAIN);
}

/*----------------------------------------------------------------------------------------------
 * Alarm object
 *--------------------------------------------------------------------------------------------*/
static void mc_alarm_scroll_to_current(mini_clock_alarm_t *alarm) {
    if (alarm->current_item >= alarm->total) {
        return;
    }
    if (alarm->current_item < alarm->scroll_offset) {
        alarm->scroll_offset = alarm->current_item;
    } else if (alarm->current_item >= alarm->scroll_offset + ALARM_LIST_VISIBLE) {
        alarm->scroll_offset = (uint8_t)(alarm->current_item - (ALARM_LIST_VISIBLE - 1u));
    }
}

static void mc_alarm_begin_edit(mini_clock_alarm_t *alarm, uint8_t index, uint8_t is_new) {
    alarm->editing = 1u;
    alarm->editing_alarm = index;
    alarm->editing_field = ALARM_EDIT_HOUR;
    alarm->edit_backup = alarm->alarm[index];
    alarm->editing_new = is_new;
}

static uint8_t mc_alarm_add(mini_clock_alarm_t *alarm) {
    uint8_t index = alarm->total;

    alarm->alarm[index].hour = ALARM_NEW_HOUR;
    alarm->alarm[index].minute = ALARM_NEW_MINUTE;
    alarm->alarm[index].enabled = 1u;
    alarm->total++;
    alarm->current_item = index;
    mc_alarm_scroll_to_current(alarm);
    return index;
}

/* Entering the alarm screen: an edit left unfinished is discarded. */
static void mc_alarm_setup(mini_clock_alarm_t *alarm) {
    if ((alarm->editing != 0u) && (alarm->editing_alarm < alarm->total)) {
        if (alarm->editing_new != 0u) {
            alarm->total--;
        } else {
            alarm->alarm[alarm->editing_alarm] = alarm->edit_backup;
        }
    }
    alarm->editing_new = 0u;
    alarm->current_item = 0u;
    alarm->scroll_offset = 0u;
    alarm->editing = 0u;
    alarm->editing_field = ALARM_EDIT_HOUR;
}

static void mc_alarm_delete_editing(mini_clock_game_t *game) {
    mini_clock_alarm_t *alarm = &game->alarm;
    uint8_t index = alarm->editing_alarm;

    if (index >= alarm->total) {
        return;
    }
    for (uint8_t i = index; (uint8_t)(i + 1u) < alarm->total; i++) {
        alarm->alarm[i] = alarm->alarm[i + 1u];
    }
    alarm->total--;
    if (alarm->current_item >= alarm->total) {
        alarm->current_item = (alarm->total > 0u) ? (uint8_t)(alarm->total - 1u) : 0u;
    }
    alarm->editing = 0u;
    alarm->editing_field = ALARM_EDIT_HOUR;
    mc_alarm_save(game);
}

static void mc_alarm_select(mini_clock_game_t *game) {
    mini_clock_alarm_t *alarm = &game->alarm;

    if (alarm->editing != 0u) {
        if (alarm->editing_field == ALARM_EDIT_DELETE) {
            mc_alarm_delete_editing(game);
        } else if (alarm->editing_field == ALARM_EDIT_SAVE) {
            alarm->editing = 0u;
            mc_alarm_save(game);
        } else {
            alarm->editing_field++;
        }
        return;
    }
    if (alarm->current_item == alarm->total) {
        if (alarm->total < MINI_CLOCK_ALARM_NUMBER) {
            (void)mc_alarm_add(alarm);
            mc_alarm_save(game);
        }
        return;
    }
    if (alarm->current_item < alarm->total) {
        mc_alarm_begin_edit(alarm, alarm->current_item, 0u);
    }
}

static void mc_alarm_step(mini_clock_alarm_t *alarm, int8_t direction) {
    if (alarm->editing != 0u) {
        mini_clock_alarm_item_t *item = &alarm->alarm[alarm->editing_alarm];

        switch (alarm->editing_field) {
            case ALARM_EDIT_HOUR:
                item->hour = (direction > 0) ? (uint8_t)((item->hour + 1u) % 24u)
                                             : ((item->hour == 0u) ? 23u : (uint8_t)(item->hour - 1u));
                break;
            case ALARM_EDIT_MINUTE:
                item->minute = (direction > 0)
                                   ? (uint8_t)((item->minute + 1u) % 60u)
                                   : ((item->minute == 0u) ? 59u : (uint8_t)(item->minute - 1u));
                break;
            case ALARM_EDIT_ENABLE:
                item->enabled = (direction > 0) ? 1u : 0u;
                break;
            default:
                break;
        }
        return;
    }
    /* The list holds the alarms, then "Add New" and "Back". */
    if (direction > 0) {
        alarm->current_item = (alarm->current_item == 0u) ? (uint8_t)(alarm->total + 1u)
                                                          : (uint8_t)(alarm->current_item - 1u);
    } else {
        alarm->current_item++;
        if (alarm->current_item > alarm->total + 1u) {
            alarm->current_item = 0u;
        }
    }
    mc_alarm_scroll_to_current(alarm);
}

static void mc_alarm_next_field(mini_clock_game_t *game) {
    mini_clock_alarm_t *alarm = &game->alarm;

    if (alarm->editing == 0u) {
        return;
    }
    if (alarm->editing_field == ALARM_EDIT_SAVE) {
        alarm->editing = 0u;
        alarm->editing_field = ALARM_EDIT_HOUR;
        mc_alarm_save(game);
    } else {
        alarm->editing_field++;
    }
}

static void mc_alarm_toggle(mini_clock_game_t *game) {
    mini_clock_alarm_t *alarm = &game->alarm;

    if ((alarm->editing == 0u) && (alarm->current_item < alarm->total)) {
        alarm->alarm[alarm->current_item].enabled =
            (alarm->alarm[alarm->current_item].enabled != 0u) ? 0u : 1u;
        mc_alarm_save(game);
    }
}

static void mc_alarm_delete_current(mini_clock_game_t *game) {
    mini_clock_alarm_t *alarm = &game->alarm;
    uint8_t max_offset;

    if ((alarm->editing != 0u) || (alarm->current_item >= alarm->total)) {
        return;
    }
    for (uint8_t i = alarm->current_item; (uint8_t)(i + 1u) < alarm->total; i++) {
        alarm->alarm[i] = alarm->alarm[i + 1u];
    }
    alarm->total--;
    max_offset = (alarm->total > ALARM_LIST_VISIBLE) ? (uint8_t)(alarm->total - ALARM_LIST_VISIBLE)
                                                     : 0u;
    if (alarm->scroll_offset > max_offset) {
        alarm->scroll_offset = max_offset;
    }
    mc_alarm_scroll_to_current(alarm);
    mc_alarm_save(game);
}

/* The original programs the next alarm into the RTC; here the local time is checked each second. */
static uint16_t mc_minute_stamp(const mini_clock_game_t *game) {
    return (uint16_t)(game->local_time.hour * 60u + game->local_time.min + 1u);
}

static void mc_alarm_check(mini_clock_game_t *game) {
    mini_clock_alarm_t *alarm = &game->alarm;
    uint16_t minute = mc_minute_stamp(game);

    if ((alarm->ringing != 0u) || (mc_wall.alarm_fired_minute == minute)) {
        return;
    }
    for (uint8_t i = 0u; i < alarm->total; i++) {
        if ((alarm->alarm[i].enabled != 0u) && (alarm->alarm[i].hour == game->local_time.hour) &&
            (alarm->alarm[i].minute == game->local_time.min)) {
            mc_wall.alarm_fired_minute = minute;
            alarm->ringing = 1u;
            mc_ring_request(game, RING_SOURCE_ALARM);
            return;
        }
    }
}

/*----------------------------------------------------------------------------------------------
 * Timer object
 *--------------------------------------------------------------------------------------------*/
static void mc_timer_start_pause(mini_clock_game_t *game) {
    mini_clock_timer_t *timer = &game->timer;

    if (timer->finished) {
        timer->finished = false;
        mc_timer_reload(timer);
        audio_stop(&game->audio);
        return;
    }
    if (!timer->running && (timer->remaining_hour == 0u) && (timer->remaining_min == 0u) &&
        (timer->remaining_sec == 0u)) {
        mc_timer_reload(timer);
    }
    timer->running = !timer->running;
}

static void mc_timer_change(mini_clock_timer_t *timer, int8_t direction) {
    uint8_t *field;
    uint8_t max;

    if (timer->running) {
        return;
    }
    timer->finished = false;
    switch (timer->edit_field) {
        case TIMER_EDIT_HOUR:
            field = &timer->set_hour;
            max = TIMER_HOUR_MAX;
            break;
        case TIMER_EDIT_SEC:
            field = &timer->set_sec;
            max = 59u;
            break;
        case TIMER_EDIT_MIN:
        default:
            field = &timer->set_min;
            max = 59u;
            break;
    }
    if ((direction > 0) && (*field < max)) {
        (*field)++;
    } else if ((direction < 0) && (*field > 0u)) {
        (*field)--;
    }
    mc_timer_reload(timer);
}

static void mc_timer_second(mini_clock_game_t *game) {
    mini_clock_timer_t *timer = &game->timer;

    if (!timer->running) {
        return;
    }
    if (timer->remaining_sec > 0u) {
        timer->remaining_sec--;
    } else if (timer->remaining_min > 0u) {
        timer->remaining_min--;
        timer->remaining_sec = 59u;
    } else if (timer->remaining_hour > 0u) {
        timer->remaining_hour--;
        timer->remaining_min = 59u;
        timer->remaining_sec = 59u;
    } else {
        timer->running = false;
        timer->finished = true;
        mc_ring_request(game, RING_SOURCE_TIMER);
    }
}

/*----------------------------------------------------------------------------------------------
 * Calendar object
 *--------------------------------------------------------------------------------------------*/
static uint8_t mc_calendar_has_event(const mini_clock_calendar_t *calendar, uint16_t year,
                                     uint8_t month, uint8_t day) {
    for (uint8_t i = 0u; i < calendar->total; i++) {
        if ((calendar->events[i].year == year) && (calendar->events[i].month == month) &&
            (calendar->events[i].day == day)) {
            return 1u;
        }
    }
    return 0u;
}

static void mc_calendar_sync_today(mini_clock_game_t *game) {
    game->calendar.today_year = game->local_date.year;
    game->calendar.today_month = game->local_date.month;
    game->calendar.today_day = game->local_date.date;
}

static bool mc_calendar_on_selected_day(const mini_clock_calendar_t *calendar, uint8_t index) {
    const mini_clock_event_t *event = &calendar->events[index];

    return (event->year == calendar->view_year) && (event->month == calendar->view_month) &&
           (event->day == calendar->selected_day);
}

/* Next (direction > 0) or previous selected-day event from index, or CALENDAR_EVENT_NONE */
static uint8_t mc_calendar_find_on_day(const mini_clock_calendar_t *calendar, int16_t index,
                                       int8_t direction) {
    for (index = (int16_t)(index + direction); (index >= 0) && (index < (int16_t)calendar->total);
         index = (int16_t)(index + direction)) {
        if (mc_calendar_on_selected_day(calendar, (uint8_t)index)) {
            return (uint8_t)index;
        }
    }
    return CALENDAR_EVENT_NONE;
}

static void mc_calendar_scroll_to_event(mini_clock_calendar_t *calendar) {
    uint8_t position = 0u;

    if (calendar->current_event >= calendar->total) {
        calendar->scroll_offset = 0u;
        return;
    }
    for (uint8_t i = 0u; i < calendar->current_event; i++) {
        if (mc_calendar_on_selected_day(calendar, i)) {
            position++;
        }
    }
    if (position < calendar->scroll_offset) {
        calendar->scroll_offset = position;
    } else if (position >= calendar->scroll_offset + CALENDAR_LIST_VISIBLE) {
        calendar->scroll_offset = (uint8_t)(position - (CALENDAR_LIST_VISIBLE - 1u));
    }
}

static void mc_calendar_shift_month(mini_clock_calendar_t *calendar, int8_t direction) {
    if (direction > 0) {
        if (calendar->view_month == 12u) {
            calendar->view_month = 1u;
            calendar->view_year++;
        } else {
            calendar->view_month++;
        }
    } else {
        if (calendar->view_month == 1u) {
            calendar->view_month = 12u;
            calendar->view_year--;
        } else {
            calendar->view_month--;
        }
    }
}

static void mc_calendar_clamp_day(mini_clock_calendar_t *calendar) {
    uint8_t max_day = mc_days_in_month(calendar->view_year, calendar->view_month);

    if (calendar->selected_day < 1u) {
        calendar->selected_day = 1u;
    }
    if (calendar->selected_day > max_day) {
        calendar->selected_day = max_day;
    }
}

static uint8_t mc_wrap_step(uint8_t value, uint8_t min, uint8_t max, int8_t direction) {
    if (direction > 0) {
        return (value >= max) ? min : (uint8_t)(value + 1u);
    }
    return (value <= min) ? max : (uint8_t)(value - 1u);
}

static void mc_calendar_field_change(mini_clock_calendar_t *calendar, int8_t direction) {
    mini_clock_event_t *event;
    uint8_t days;

    if (calendar->editing_event >= calendar->total) {
        return;
    }
    event = &calendar->events[calendar->editing_event];
    switch (calendar->editing_field) {
        case CALENDAR_FIELD_YEAR:
            if ((direction > 0) && (event->year < 2099u)) {
                event->year++;
            } else if ((direction < 0) && (event->year > 2000u)) {
                event->year--;
            }
            days = mc_days_in_month(event->year, event->month);
            if (event->day > days) {
                event->day = days;
            }
            break;
        case CALENDAR_FIELD_MONTH:
            event->month = mc_wrap_step(event->month, 1u, 12u, direction);
            days = mc_days_in_month(event->year, event->month);
            if (event->day > days) {
                event->day = days;
            }
            break;
        case CALENDAR_FIELD_DAY:
            event->day = mc_wrap_step(event->day, 1u, mc_days_in_month(event->year, event->month),
                                      direction);
            break;
        case CALENDAR_FIELD_CATEGORY:
            event->category = mc_wrap_step(event->category, 0u, CALENDAR_CATEGORY_MAX - 1u,
                                           direction);
            break;
        case CALENDAR_FIELD_START_HOUR:
            event->start_hour = mc_wrap_step(event->start_hour, 0u, 23u, direction);
            break;
        case CALENDAR_FIELD_START_MIN:
            event->start_min = mc_wrap_step(event->start_min, 0u, 59u, direction);
            break;
        case CALENDAR_FIELD_END_HOUR:
            event->end_hour = mc_wrap_step(event->end_hour, 0u, 23u, direction);
            break;
        case CALENDAR_FIELD_END_MIN:
            event->end_min = mc_wrap_step(event->end_min, 0u, 59u, direction);
            break;
        case CALENDAR_FIELD_ALARM:
            event->alarm_enabled = (event->alarm_enabled != 0u) ? 0u : 1u;
            break;
        default:
            break;
    }
}

static void mc_calendar_setup(mini_clock_game_t *game) {
    mini_clock_calendar_t *calendar = &game->calendar;

    mc_calendar_sync_today(game);
    if (calendar->view_year == 0u) {
        calendar->view_year = calendar->today_year;
        calendar->view_month = calendar->today_month;
        calendar->selected_day = calendar->today_day;
    }
    calendar->mode = CALENDAR_MODE_MONTH;
    calendar->current_event = CALENDAR_EVENT_NONE;
    calendar->editing_event = CALENDAR_EVENT_NONE;
    calendar->editing_field = CALENDAR_FIELD_YEAR;
    calendar->scroll_offset = 0u;
    calendar->is_new_event = 0u;
    calendar->ringing = 0u;
}

static void mc_calendar_add_event(mini_clock_calendar_t *calendar) {
    uint8_t index = calendar->total;
    mini_clock_event_t *event;

    if (calendar->total >= MINI_CLOCK_EVENT_NUMBER) {
        return;
    }
    event = &calendar->events[index];
    memset(event, 0, sizeof(*event));
    event->year = calendar->view_year;
    event->month = calendar->view_month;
    event->day = calendar->selected_day;
    event->start_hour = CALENDAR_NEW_START_HOUR;
    event->end_hour = CALENDAR_NEW_END_HOUR;
    event->category = CALENDAR_CATEGORY_WORK;
    event->alarm_enabled = 1u;
    calendar->total++;
    calendar->editing_event = index;
    calendar->editing_field = CALENDAR_FIELD_YEAR;
    calendar->is_new_event = 1u;
    calendar->mode = CALENDAR_MODE_EDIT;
}

/* From the month view: open the day list. From the list: edit the selected event. */
static void mc_calendar_edit_event(mini_clock_calendar_t *calendar) {
    if (calendar->mode == CALENDAR_MODE_MONTH) {
        calendar->current_event = mc_calendar_find_on_day(calendar, -1, 1);
        calendar->scroll_offset = 0u;
        calendar->mode = CALENDAR_MODE_LIST;
    } else if (calendar->mode == CALENDAR_MODE_LIST) {
        if (calendar->current_event >= calendar->total) {
            return;
        }
        calendar->editing_event = calendar->current_event;
        calendar->editing_field = CALENDAR_FIELD_YEAR;
        calendar->is_new_event = 0u;
        calendar->edit_backup = calendar->events[calendar->editing_event];
        calendar->mode = CALENDAR_MODE_EDIT;
    }
}

static void mc_calendar_delete_event(mini_clock_game_t *game) {
    mini_clock_calendar_t *calendar = &game->calendar;
    uint8_t index = (calendar->mode == CALENDAR_MODE_EDIT) ? calendar->editing_event
                                                           : calendar->current_event;

    if (index >= calendar->total) {
        return;
    }
    for (uint8_t i = index; (uint8_t)(i + 1u) < calendar->total; i++) {
        calendar->events[i] = calendar->events[i + 1u];
    }
    calendar->total--;
    /* Select the next event of the same day (it slid into index), else the previous one. */
    calendar->current_event = mc_calendar_find_on_day(calendar, (int16_t)index - 1, 1);
    if (calendar->current_event == CALENDAR_EVENT_NONE) {
        calendar->current_event = mc_calendar_find_on_day(calendar, index, -1);
    }
    calendar->is_new_event = 0u;
    calendar->mode = (calendar->current_event == CALENDAR_EVENT_NONE) ? CALENDAR_MODE_MONTH
                                                                      : CALENDAR_MODE_LIST;
    mc_calendar_scroll_to_event(calendar);
    mc_calendar_save(game);
}

static void mc_calendar_next_field(mini_clock_game_t *game) {
    mini_clock_calendar_t *calendar = &game->calendar;
    mini_clock_event_t *event;

    if (calendar->mode != CALENDAR_MODE_EDIT) {
        return;
    }
    if (calendar->editing_field < (CALENDAR_FIELD_MAX - 1u)) {
        calendar->editing_field++;
        return;
    }
    /* Finished editing */
    event = &calendar->events[calendar->editing_event];
    event->alarm_fired = 0u;
    calendar->view_year = event->year;
    calendar->view_month = event->month;
    calendar->selected_day = event->day;
    calendar->current_event = calendar->editing_event;
    calendar->scroll_offset = 0u;
    mc_calendar_scroll_to_event(calendar);
    if (calendar->is_new_event != 0u) {
        calendar->is_new_event = 0u;
        calendar->mode = CALENDAR_MODE_MONTH;
    } else {
        calendar->mode = CALENDAR_MODE_LIST;
    }
    mc_calendar_save(game);
}

static void mc_calendar_field_inc(mini_clock_calendar_t *calendar) {
    if (calendar->mode == CALENDAR_MODE_EDIT) {
        mc_calendar_field_change(calendar, 1);
    } else if (calendar->mode == CALENDAR_MODE_MONTH) {
        if (calendar->selected_day < mc_days_in_month(calendar->view_year, calendar->view_month)) {
            calendar->selected_day++;
        } else {
            mc_calendar_shift_month(calendar, 1);
            calendar->selected_day = 1u;
        }
    } else {
        uint8_t next = mc_calendar_find_on_day(calendar, calendar->current_event, 1);

        if ((calendar->current_event < calendar->total) && (next != CALENDAR_EVENT_NONE)) {
            calendar->current_event = next;
            mc_calendar_scroll_to_event(calendar);
        }
    }
}

static void mc_calendar_field_dec(mini_clock_calendar_t *calendar) {
    if (calendar->mode == CALENDAR_MODE_EDIT) {
        mc_calendar_field_change(calendar, -1);
    } else if (calendar->mode == CALENDAR_MODE_MONTH) {
        if (calendar->selected_day > 1u) {
            calendar->selected_day--;
        } else {
            mc_calendar_shift_month(calendar, -1);
            calendar->selected_day = mc_days_in_month(calendar->view_year, calendar->view_month);
        }
    } else {
        uint8_t previous;

        if (calendar->current_event >= calendar->total) {
            /* No event on this day: create one */
            mc_calendar_add_event(calendar);
            return;
        }
        previous = mc_calendar_find_on_day(calendar, calendar->current_event, -1);
        if (previous != CALENDAR_EVENT_NONE) {
            calendar->current_event = previous;
            mc_calendar_scroll_to_event(calendar);
        }
    }
}

static void mc_calendar_back(mini_clock_calendar_t *calendar) {
    if (calendar->mode == CALENDAR_MODE_LIST) {
        calendar->mode = CALENDAR_MODE_MONTH;
    } else if (calendar->mode == CALENDAR_MODE_EDIT) {
        if (calendar->is_new_event != 0u) {
            /* Abandoned new event: drop it, it was never saved */
            calendar->total--;
            calendar->is_new_event = 0u;
            calendar->current_event = mc_calendar_find_on_day(calendar, -1, 1);
        } else if (calendar->editing_event < calendar->total) {
            calendar->events[calendar->editing_event] = calendar->edit_backup;
        }
        calendar->mode = CALENDAR_MODE_LIST;
        mc_calendar_scroll_to_event(calendar);
    }
}

/* On opening the app: reminders that already rang in this minute stay quiet. */
static void mc_calendar_restore_fired(mini_clock_game_t *game) {
    mini_clock_calendar_t *calendar = &game->calendar;

    if (mc_wall.event_fired_minute != mc_minute_stamp(game)) {
        return;
    }
    for (uint8_t i = 0u; i < calendar->total; i++) {
        mini_clock_event_t *event = &calendar->events[i];

        if ((event->year == game->local_date.year) && (event->month == game->local_date.month) &&
            (event->day == game->local_date.date) && (event->start_hour == game->local_time.hour) &&
            (event->start_min == game->local_time.min)) {
            event->alarm_fired = 1u;
        }
    }
}

/* Each second: fire a reminder at the start minute of an event, once per occurrence. */
static void mc_calendar_second(mini_clock_game_t *game) {
    mini_clock_calendar_t *calendar = &game->calendar;

    mc_calendar_sync_today(game);
    if (calendar->ringing != 0u) {
        return;
    }
    for (uint8_t i = 0u; i < calendar->total; i++) {
        mini_clock_event_t *event = &calendar->events[i];
        bool due = (event->alarm_enabled != 0u) && (event->year == calendar->today_year) &&
                   (event->month == calendar->today_month) &&
                   (event->day == calendar->today_day) &&
                   (event->start_hour == game->local_time.hour) &&
                   (event->start_min == game->local_time.min);

        if (!due) {
            event->alarm_fired = 0u;
            continue;
        }
        if (event->alarm_fired == 0u) {
            event->alarm_fired = 1u;
            mc_wall.event_fired_minute = mc_minute_stamp(game);
            calendar->ringing = 1u;
            calendar->ringing_event = i;
            mc_ring_request(game, RING_SOURCE_CALENDAR);
            return;
        }
    }
}

/*----------------------------------------------------------------------------------------------
 * Setting objects
 *--------------------------------------------------------------------------------------------*/
static void mc_setting_reset(mini_clock_game_t *game) {
    game->setting.format_12h = 0u;
    game->setting.color_invert = 0u;
    game->setting.bright_level = BRIGHT_LEVEL_NUMBER - 1u;
    game->setting.sound_off = 0u;
    game->setting.chime_enabled = 0u;
    game->setting.alarm_sound = 0u;
    game->setting.world_country = 0u;
    mc_display_apply(game);
    mc_setting_write(game);
}

static void mc_world_select(mini_clock_game_t *game, int8_t direction) {
    game->world_old_country = game->setting.world_country;
    game->setting.world_country = mc_wrap_step(game->setting.world_country, 0u,
                                               (uint8_t)(MC_COUNTRY_NUMBER - 1u), direction);
    mc_setting_write(game);
    mc_update_local(game);
    game->world_direction = direction;
    game->world_offset = 0;
    game->world_animating = true;
    game->anim_ms = 0u;
}

static void mc_time_setting_fix_date(mini_clock_game_t *game) {
    uint8_t max_date = mc_days_in_month(game->edit_date.year, game->edit_date.month);

    if (game->edit_date.date > max_date) {
        game->edit_date.date = max_date;
    }
}

static void mc_time_setting_change(mini_clock_game_t *game, int8_t step) {
    rtc_date_t *date = &game->edit_date;
    rtc_time_t *time = &game->edit_time;

    switch (game->edit_field) {
        case TIME_SETTING_YEAR:
            date->year = (step > 0) ? ((date->year >= TIME_SETTING_YEAR_MAX) ? TIME_SETTING_YEAR_MIN
                                                                             : (uint16_t)(date->year + 1u))
                                    : ((date->year <= TIME_SETTING_YEAR_MIN) ? TIME_SETTING_YEAR_MAX
                                                                             : (uint16_t)(date->year - 1u));
            mc_time_setting_fix_date(game);
            break;
        case TIME_SETTING_MONTH:
            date->month = mc_wrap_step(date->month, 1u, 12u, step);
            mc_time_setting_fix_date(game);
            break;
        case TIME_SETTING_DATE:
            date->date = mc_wrap_step(date->date, 1u, mc_days_in_month(date->year, date->month), step);
            break;
        case TIME_SETTING_WEEKDAY:
            date->weekday = mc_wrap_step(date->weekday, RTC_WEEKDAY_MON, RTC_WEEKDAY_SUN, step);
            break;
        case TIME_SETTING_HOUR:
            time->hour = mc_wrap_step(time->hour, 0u, 23u, step);
            break;
        case TIME_SETTING_MIN:
            time->min = mc_wrap_step(time->min, 0u, 59u, step);
            break;
        case TIME_SETTING_SEC:
            time->sec = mc_wrap_step(time->sec, 0u, 59u, step);
            break;
        default:
            break;
    }
}

static void mc_time_setting_save(mini_clock_game_t *game) {
    rtc_time_t raw_time;
    rtc_date_t raw_date;

    mc_adjust_timezone(&game->edit_time, &game->edit_date, (int16_t)-mc_offset_minutes(game),
                       &raw_time, &raw_date);
    mc_wall_set(&raw_time, &raw_date, mc_now());
    mc_update_local(game);
    game->last_second = game->local_time.sec;
}

/*----------------------------------------------------------------------------------------------
 * Screens: entry and button events
 *--------------------------------------------------------------------------------------------*/
static void mc_enter(mini_clock_game_t *game, mini_clock_screen_t screen) {
    game->screen = (uint8_t)screen;
    game->anim_ms = 0u;
    game->help_ms = 0u;
    switch (screen) {
        case MINI_CLOCK_SCREEN_MENU:
            game->menu_item = MENU_CLOCK;
            game->menu_animating = false;
            game->menu_step = 0u;
            break;
        case MINI_CLOCK_SCREEN_ALARM:
            mc_alarm_setup(&game->alarm);
            break;
        case MINI_CLOCK_SCREEN_STOPWATCH:
        case MINI_CLOCK_SCREEN_TIMER:
            game->help = true;
            break;
        case MINI_CLOCK_SCREEN_WORLD:
            game->world_animating = false;
            game->world_offset = 0;
            break;
        case MINI_CLOCK_SCREEN_CALENDAR:
            mc_calendar_sync_today(game);
            break;
        case MINI_CLOCK_SCREEN_SETTING:
        case MINI_CLOCK_SCREEN_SETTING_DISPLAY:
        case MINI_CLOCK_SCREEN_SETTING_SOUND:
            game->list_item = 0u;
            break;
        case MINI_CLOCK_SCREEN_TIME_SETTING:
            game->edit_time = game->local_time;
            game->edit_date = game->local_date;
            game->edit_field = TIME_SETTING_YEAR;
            mc_time_setting_fix_date(game);
            if ((game->edit_date.weekday < RTC_WEEKDAY_MON) ||
                (game->edit_date.weekday > RTC_WEEKDAY_SUN)) {
                game->edit_date.weekday =
                    mc_weekday(game->edit_date.year, game->edit_date.month, game->edit_date.date);
            }
            break;
        case MINI_CLOCK_SCREEN_RINGING:
            game->ring_blink = true;
            break;
        default:
            break;
    }
}

static void mc_menu_event(mini_clock_game_t *game, uint8_t event) {
    static const uint8_t targets[MENU_ITEM_NUMBER] = {
        MINI_CLOCK_SCREEN_MAIN,  MINI_CLOCK_SCREEN_ANALOG,   MINI_CLOCK_SCREEN_ALARM,
        MINI_CLOCK_SCREEN_STOPWATCH, MINI_CLOCK_SCREEN_TIMER, MINI_CLOCK_SCREEN_WORLD,
        MINI_CLOCK_SCREEN_CALENDAR,  MINI_CLOCK_SCREEN_SETTING, MINI_CLOCK_SCREEN_MAIN,
    };

    if (event == MC_EV_MODE) {
        mc_sound(game, tones_click);
        if (game->menu_item == MENU_EXIT) {
            /* The original shows a screensaver here; in the Game Hub, Exit goes back to the hub. */
            game->return_to_menu = true;
        } else {
            mc_enter(game, (mini_clock_screen_t)targets[game->menu_item]);
        }
    } else if (((event == MC_EV_UP) || (event == MC_EV_DOWN)) && !game->menu_animating) {
        if (event == MC_EV_UP) {
            game->menu_target = (uint8_t)((game->menu_item + 1u) % MENU_ITEM_NUMBER);
            game->menu_direction = -1;
        } else {
            game->menu_target = (game->menu_item == 0u) ? (uint8_t)(MENU_ITEM_NUMBER - 1u)
                                                        : (uint8_t)(game->menu_item - 1u);
            game->menu_direction = 1;
        }
        game->menu_step = 0u;
        game->menu_animating = true;
        game->anim_ms = 0u;
        mc_sound(game, tones_click);
    }
}

static void mc_alarm_event(mini_clock_game_t *game, uint8_t event) {
    mini_clock_alarm_t *alarm = &game->alarm;

    switch (event) {
        case MC_EV_MODE:
            if ((alarm->editing == 0u) && (alarm->current_item == alarm->total + 1u)) {
                mc_enter(game, MINI_CLOCK_SCREEN_MENU);
                mc_sound(game, tones_startup);
                return;
            }
            mc_alarm_select(game);
            mc_sound(game, tones_click);
            break;
        case MC_EV_UP:
            mc_alarm_step(alarm, 1);
            mc_sound(game, tones_click);
            break;
        case MC_EV_DOWN:
            mc_alarm_step(alarm, -1);
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_MODE:
            mc_alarm_next_field(game);
            mc_sound(game, tones_click);
            break;
        case MC_EV_MODE_UP:
            if (alarm->total < MINI_CLOCK_ALARM_NUMBER) {
                mc_alarm_begin_edit(alarm, mc_alarm_add(alarm), 1u);
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_MODE_DOWN:
            mc_enter(game, MINI_CLOCK_SCREEN_MENU);
            mc_sound(game, tones_startup);
            break;
        case MC_EV_LONG_UP:
            mc_alarm_toggle(game);
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_DOWN:
            mc_alarm_delete_current(game);
            mc_sound(game, tones_click);
            break;
        default:
            break;
    }
}

static void mc_stopwatch_event(mini_clock_game_t *game, uint8_t event) {
    mini_clock_stopwatch_t *stopwatch = &game->stopwatch;

    switch (event) {
        case MC_EV_MODE:
            game->help = false;
            stopwatch->running = !stopwatch->running;
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_MODE:
            stopwatch->running = false;
            stopwatch->elapsed_ms = 0u;
            stopwatch->lap_count = 0u;
            mc_sound(game, tones_usb_disconnected);
            break;
        case MC_EV_UP:
            game->help = false;
            if (stopwatch->running && (stopwatch->lap_count < MINI_CLOCK_LAP_NUMBER)) {
                stopwatch->lap_ms[stopwatch->lap_count] = stopwatch->elapsed_ms;
                stopwatch->lap_count++;
            }
            stopwatch->lap_scroll = 0u;
            mc_sound(game, tones_click);
            break;
        case MC_EV_DOWN:
            game->help = false;
            if ((uint8_t)(stopwatch->lap_scroll + 2u) < stopwatch->lap_count) {
                stopwatch->lap_scroll++;
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_UP:
        case MC_EV_LONG_DOWN:
            mc_enter(game, MINI_CLOCK_SCREEN_MENU);
            mc_sound(game, tones_startup);
            break;
        default:
            break;
    }
}

static void mc_timer_event(mini_clock_game_t *game, uint8_t event) {
    mini_clock_timer_t *timer = &game->timer;

    game->help = false;
    switch (event) {
        case MC_EV_MODE:
            if (timer->finished) {
                mc_timer_dismiss(game);
            } else {
                mc_timer_start_pause(game);
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_MODE:
            mc_timer_start_pause(game);
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_UP:
            timer->running = false;
            timer->finished = false;
            mc_timer_reload(timer);
            mc_sound(game, tones_usb_disconnected);
            break;
        case MC_EV_LONG_DOWN:
            mc_enter(game, MINI_CLOCK_SCREEN_MENU);
            mc_sound(game, tones_startup);
            break;
        case MC_EV_UP:
        case MC_EV_DOWN:
            if (timer->finished) {
                mc_timer_dismiss(game);
            }
            mc_timer_change(timer, (event == MC_EV_UP) ? 1 : -1);
            mc_sound(game, tones_click);
            break;
        case MC_EV_MODE_UP:
            if (!timer->running) {
                timer->edit_field = (timer->edit_field == TIMER_EDIT_SEC)
                                        ? (uint8_t)TIMER_EDIT_HOUR
                                        : (uint8_t)(timer->edit_field + 1u);
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_MODE_DOWN:
            if (!timer->running) {
                timer->edit_field = (timer->edit_field == TIMER_EDIT_HOUR)
                                        ? (uint8_t)TIMER_EDIT_SEC
                                        : (uint8_t)(timer->edit_field - 1u);
            }
            mc_sound(game, tones_click);
            break;
        default:
            break;
    }
}

static void mc_calendar_event(mini_clock_game_t *game, uint8_t event) {
    mini_clock_calendar_t *calendar = &game->calendar;

    if (calendar->ringing != 0u) {
        if (event == MC_EV_MODE) {
            calendar->ringing = 0u;
            audio_stop(&game->audio);
        }
        return;
    }
    switch (event) {
        case MC_EV_MODE:
            if (calendar->mode == CALENDAR_MODE_EDIT) {
                mc_calendar_next_field(game);
            } else {
                mc_calendar_edit_event(calendar);
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_MODE:
            if (calendar->mode == CALENDAR_MODE_MONTH) {
                mc_calendar_add_event(calendar);
            } else if (calendar->mode == CALENDAR_MODE_LIST) {
                mc_calendar_delete_event(game);
            } else if (calendar->is_new_event != 0u) {
                mc_calendar_delete_event(game);
            } else {
                /* Finish editing: walk the remaining fields, the last one saves. */
                while (calendar->mode == CALENDAR_MODE_EDIT) {
                    mc_calendar_next_field(game);
                }
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_UP:
            /* In the month view Up is the previous day */
            if (calendar->mode == CALENDAR_MODE_MONTH) {
                mc_calendar_field_dec(calendar);
            } else {
                mc_calendar_field_inc(calendar);
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_DOWN:
            if (calendar->mode == CALENDAR_MODE_MONTH) {
                mc_calendar_field_inc(calendar);
            } else {
                mc_calendar_field_dec(calendar);
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_UP:
            if (calendar->mode == CALENDAR_MODE_MONTH) {
                mc_calendar_shift_month(calendar, -1);
                mc_calendar_clamp_day(calendar);
            } else if (calendar->mode == CALENDAR_MODE_LIST) {
                mc_calendar_setup(game);
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_LONG_DOWN:
            if (calendar->mode == CALENDAR_MODE_MONTH) {
                mc_calendar_shift_month(calendar, 1);
                mc_calendar_clamp_day(calendar);
            } else {
                mc_calendar_back(calendar);
            }
            mc_sound(game, tones_click);
            break;
        case MC_EV_MODE_UP:
            mc_enter(game, MINI_CLOCK_SCREEN_MENU);
            mc_sound(game, tones_startup);
            break;
        default:
            break;
    }
}

static void mc_list_step(mini_clock_game_t *game, uint8_t event, uint8_t count, bool wrap) {
    if (event == MC_EV_UP) {
        if (game->list_item > 0u) {
            game->list_item--;
        } else if (wrap) {
            game->list_item = (uint8_t)(count - 1u);
        }
    } else {
        if ((uint8_t)(game->list_item + 1u) < count) {
            game->list_item++;
        } else if (wrap) {
            game->list_item = 0u;
        }
    }
    mc_sound(game, tones_click);
}

static void mc_setting_event(mini_clock_game_t *game, uint8_t event) {
    if ((event == MC_EV_UP) || (event == MC_EV_DOWN)) {
        mc_list_step(game, event, SETTING_ITEM_NUMBER, false);
        return;
    }
    if (event != MC_EV_MODE) {
        return;
    }
    switch (game->list_item) {
        case SETTING_TIME:
            game->back_screen = MINI_CLOCK_SCREEN_SETTING;
            mc_enter(game, MINI_CLOCK_SCREEN_TIME_SETTING);
            break;
        case SETTING_DISPLAY:
            mc_enter(game, MINI_CLOCK_SCREEN_SETTING_DISPLAY);
            mc_sound(game, tones_click);
            break;
        case SETTING_SOUND:
            mc_enter(game, MINI_CLOCK_SCREEN_SETTING_SOUND);
            mc_sound(game, tones_click);
            break;
        case SETTING_RESET:
            mc_setting_reset(game);
            mc_update_local(game);
            mc_sound(game, tones_startup);
            break;
        case SETTING_EXIT:
        default:
            mc_enter(game, MINI_CLOCK_SCREEN_MENU);
            mc_sound(game, tones_startup);
            break;
    }
}

static void mc_setting_display_event(mini_clock_game_t *game, uint8_t event) {
    if ((event == MC_EV_UP) || (event == MC_EV_DOWN)) {
        mc_list_step(game, event, SETTING_DISPLAY_ITEM_NUMBER, true);
        return;
    }
    if (event != MC_EV_MODE) {
        return;
    }
    switch (game->list_item) {
        case SETTING_DISPLAY_FORMAT:
            game->setting.format_12h = (game->setting.format_12h != 0u) ? 0u : 1u;
            break;
        case SETTING_DISPLAY_COLOR:
            game->setting.color_invert = (game->setting.color_invert != 0u) ? 0u : 1u;
            break;
        case SETTING_DISPLAY_BRIGHT:
            game->setting.bright_level =
                (uint8_t)((game->setting.bright_level + 1u) % BRIGHT_LEVEL_NUMBER);
            break;
        case SETTING_DISPLAY_BACK:
        default:
            mc_enter(game, MINI_CLOCK_SCREEN_SETTING);
            game->list_item = SETTING_DISPLAY;
            mc_sound(game, tones_startup);
            return;
    }
    mc_display_apply(game);
    mc_setting_write(game);
    mc_sound(game, tones_click);
}

static void mc_setting_sound_event(mini_clock_game_t *game, uint8_t event) {
    if ((event == MC_EV_UP) || (event == MC_EV_DOWN)) {
        mc_list_step(game, event, SETTING_SOUND_ITEM_NUMBER, true);
        return;
    }
    if (event != MC_EV_MODE) {
        return;
    }
    switch (game->list_item) {
        case SETTING_SOUND_MUTE:
            game->setting.sound_off = (game->setting.sound_off != 0u) ? 0u : 1u;
            if (game->setting.sound_off != 0u) {
                audio_stop(&game->audio);
            }
            mc_setting_write(game);
            mc_sound(game, tones_click);
            break;
        case SETTING_SOUND_CHIME:
            game->setting.chime_enabled = (game->setting.chime_enabled != 0u) ? 0u : 1u;
            mc_setting_write(game);
            mc_sound(game, tones_click);
            break;
        case SETTING_SOUND_ALARM:
            game->setting.alarm_sound = (uint8_t)((game->setting.alarm_sound + 1u) % ALARM_SOUND_NUMBER);
            mc_setting_write(game);
            mc_sound(game, mc_alarm_tone(game));
            break;
        case SETTING_SOUND_BACK:
        default:
            mc_enter(game, MINI_CLOCK_SCREEN_SETTING);
            game->list_item = SETTING_SOUND;
            mc_sound(game, tones_startup);
            break;
    }
}

static void mc_time_setting_event(mini_clock_game_t *game, uint8_t event) {
    if (event == MC_EV_MODE) {
        if (game->edit_field == TIME_SETTING_SAVE) {
            mc_time_setting_save(game);
            mc_enter(game, (mini_clock_screen_t)game->back_screen);
            if (game->back_screen == MINI_CLOCK_SCREEN_SETTING) {
                game->list_item = SETTING_TIME;
            }
            mc_sound(game, tones_startup);
        } else {
            game->edit_field++;
            mc_sound(game, tones_click);
        }
    } else if ((event == MC_EV_UP) || (event == MC_EV_DOWN)) {
        mc_time_setting_change(game, (event == MC_EV_UP) ? 1 : -1);
        mc_sound(game, tones_click);
    }
}

static void mc_handle_event(mini_clock_game_t *game, uint8_t event) {
    switch (game->screen) {
        case MINI_CLOCK_SCREEN_MAIN:
        case MINI_CLOCK_SCREEN_ANALOG:
            if (event == MC_EV_MODE) {
                mc_enter(game, MINI_CLOCK_SCREEN_MENU);
                mc_sound(game, tones_click);
            }
            break;
        case MINI_CLOCK_SCREEN_MENU:
            mc_menu_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_ALARM:
            mc_alarm_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_STOPWATCH:
            mc_stopwatch_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_TIMER:
            mc_timer_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_WORLD:
            if (event == MC_EV_MODE) {
                mc_enter(game, MINI_CLOCK_SCREEN_MENU);
                mc_sound(game, tones_click);
            } else if ((event == MC_EV_UP) || (event == MC_EV_DOWN)) {
                mc_world_select(game, (event == MC_EV_UP) ? 1 : -1);
                mc_sound(game, tones_click);
            }
            break;
        case MINI_CLOCK_SCREEN_CALENDAR:
            mc_calendar_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_SETTING:
            mc_setting_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_TIME_SETTING:
            mc_time_setting_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_SETTING_DISPLAY:
            mc_setting_display_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_SETTING_SOUND:
            mc_setting_sound_event(game, event);
            break;
        case MINI_CLOCK_SCREEN_RINGING:
            mc_ring_leave(game);
            break;
        default:
            break;
    }
}

/* Same events as the AK button driver: a press, a 2 s long press, and Up/Down pressed while
 * Mode is held. One change from the original: Mode fires when it is released, and only when it
 * was not used for a combo or a long press. The original fired Mode on press, so a combo or a
 * long press always ran the Mode action first (the timer started before Mode + Up could pick a
 * field, and holding Mode in the calendar month opened the day list and then deleted an event). */
static uint8_t mc_button_events(mini_clock_game_t *game, uint8_t input_state, uint32_t elapsed_ms) {
    static const uint8_t inputs[3] = {GAME_INPUT_UP, GAME_INPUT_DOWN, GAME_INPUT_MODE};
    static const uint8_t long_events[3] = {MC_EV_LONG_UP, MC_EV_LONG_DOWN, MC_EV_LONG_MODE};
    uint8_t pressed = (uint8_t)(input_state & ~game->input_previous);
    uint8_t released = (uint8_t)(game->input_previous & ~input_state);
    uint8_t events = 0u;

    game->input_previous = input_state;
    for (uint8_t button = 0u; button < 3u; button++) {
        uint8_t bit = (uint8_t)(1u << button);

        if ((input_state & inputs[button]) == 0u) {
            game->hold_ms[button] = 0u;
            game->long_fired = (uint8_t)(game->long_fired & ~bit);
            continue;
        }
        if (game->hold_ms[button] < MC_LONG_PRESS_MS) {
            game->hold_ms[button] = (uint16_t)(game->hold_ms[button] + elapsed_ms);
        }
        if ((game->hold_ms[button] >= MC_LONG_PRESS_MS) && ((game->long_fired & bit) == 0u)) {
            game->long_fired |= bit;
            events |= long_events[button];
            if (button == MC_BUTTON_MODE) {
                game->mode_used = true;
            }
        }
    }
    if ((pressed & GAME_INPUT_MODE) != 0u) {
        game->mode_combined = true;
        game->mode_used = false;
    }
    if ((pressed & GAME_INPUT_UP) != 0u) {
        events |= game->mode_combined ? MC_EV_MODE_UP : MC_EV_UP;
    }
    if ((pressed & GAME_INPUT_DOWN) != 0u) {
        events |= game->mode_combined ? MC_EV_MODE_DOWN : MC_EV_DOWN;
    }
    if ((events & (MC_EV_MODE_UP | MC_EV_MODE_DOWN)) != 0u) {
        game->mode_used = true;
    }
    if ((released & GAME_INPUT_MODE) != 0u) {
        if (game->mode_combined && !game->mode_used) {
            events |= MC_EV_MODE;
        }
        game->mode_combined = false;
    }
    return events;
}

/*----------------------------------------------------------------------------------------------
 * Periodic work
 *--------------------------------------------------------------------------------------------*/
static void mc_on_second(mini_clock_game_t *game) {
    /* Hourly chime */
    if ((game->setting.chime_enabled != 0u) && (game->local_time.min == 0u) &&
        (game->local_time.sec == 0u)) {
        mc_sound(game, tones_click);
    }
    mc_timer_second(game);
    mc_calendar_second(game);
    mc_alarm_check(game);

    if (game->screen == MINI_CLOCK_SCREEN_TIMER) {
        if (game->help && (++game->help_ms >= (MC_HELP_MS / 1000u))) {
            game->help = false;
        }
    } else if (game->screen == MINI_CLOCK_SCREEN_RINGING) {
        game->ring_elapsed_s++;
        if (game->ring_elapsed_s >= MC_RING_TIMEOUT_S) {
            mc_ring_leave(game);
            return;
        }
        if ((game->ring_elapsed_s % MC_RING_REPEAT_S) == 0u) {
            mc_sound(game, mc_alarm_tone(game));
        }
        game->ring_blink = !game->ring_blink;
    }
}

static void mc_animate(mini_clock_game_t *game, uint32_t elapsed_ms) {
    if (game->screen == MINI_CLOCK_SCREEN_STOPWATCH) {
        if (game->help) {
            game->help_ms = (uint16_t)(game->help_ms + elapsed_ms);
            if (game->help_ms >= MC_HELP_MS) {
                game->help = false;
            }
        }
        return;
    }
    if (!(game->menu_animating && (game->screen == MINI_CLOCK_SCREEN_MENU)) &&
        !(game->world_animating && (game->screen == MINI_CLOCK_SCREEN_WORLD))) {
        return;
    }
    game->anim_ms = (uint16_t)(game->anim_ms + elapsed_ms);
    while (game->anim_ms >= MC_ANIM_TICK_MS) {
        game->anim_ms = (uint16_t)(game->anim_ms - MC_ANIM_TICK_MS);
        if (game->screen == MINI_CLOCK_SCREEN_MENU) {
            if (++game->menu_step > MENU_ANIM_FRAMES) {
                game->menu_item = game->menu_target;
                game->menu_animating = false;
                game->menu_step = 0u;
                break;
            }
        } else {
            game->world_offset = (int16_t)(game->world_offset - game->world_direction * 32);
            if ((game->world_offset >= MC_LCD_WIDTH) || (game->world_offset <= -MC_LCD_WIDTH)) {
                game->world_animating = false;
                game->world_offset = 0;
                break;
            }
        }
    }
}

/*----------------------------------------------------------------------------------------------
 * Drawing
 *--------------------------------------------------------------------------------------------*/
static void mc_draw_weekdays(uint8_t weekday, bool highlight) {
    for (uint8_t day = RTC_WEEKDAY_MON; day <= RTC_WEEKDAY_SUN; day++) {
        int16_t box_x = (int16_t)(MAIN_CONTENT_X + (day - RTC_WEEKDAY_MON) * MAIN_WEEKDAY_SEG_W);
        bool selected = (day == weekday) && highlight;

        if (selected) {
            gfx_fill_rect((uint8_t)box_x, 4u, MAIN_WEEKDAY_SEG_W, 12u, true);
        }
        mc_text((int16_t)(box_x + 3), 6, mc_weekday_short[day], 1u, !selected);
    }
}

static void mc_draw_main(const mini_clock_game_t *game) {
    char time_text[12];
    char date_text[12];

    mc_format_time(time_text, &game->local_time, game->setting.format_12h);
    mc_format_date(date_text, &game->local_date);
    gfx_draw_rect(0u, 0u, MC_LCD_WIDTH, MC_LCD_HEIGHT, true);
    mc_draw_weekdays(game->local_date.weekday, true);
    gfx_draw_round_rect(6, 18, 116, 32, 4, true);
    mc_text(MAIN_TIME_X, MAIN_TIME_Y, time_text, 2u, true);
    mc_text(MAIN_DATE_X, MAIN_DATE_Y, date_text, 1u, true);
}

static void mc_draw_menu_item(int16_t icon_x, uint8_t index) {
    int16_t name_center = (int16_t)(icon_x + 16);

    gfx_draw_bitmap_rows(icon_x, MENU_ICON_Y, mc_menu_bitmap[index], MENU_ICON_SIZE,
                         MENU_ICON_SIZE, true);
    mc_text((int16_t)(name_center - (int16_t)strlen(mc_menu_name[index]) * 3), 42,
            mc_menu_name[index], 1u, true);
}

static void mc_draw_menu(const mini_clock_game_t *game) {
    char time_text[16];
    const int16_t start_x = (MC_LCD_WIDTH - (int16_t)((MENU_ITEM_NUMBER - 1u) * 10u)) / 2;

    gfx_draw_rect(0u, 0u, MC_LCD_WIDTH, MC_LCD_HEIGHT, true);
    mc_format_time(time_text, &game->local_time, game->setting.format_12h);
    if (game->setting.format_12h != 0u) {
        strcat(time_text, (game->local_time.hour >= 12u) ? " PM" : " AM");
    }
    mc_text((game->setting.format_12h != 0u) ? 31 : 40, 3, time_text, 1u, true);
    gfx_draw_round_rect(6, 13, 116, 48, 4, true);

    if (game->menu_animating) {
        int16_t offset = (int16_t)(game->menu_direction * mc_ease_offsets[game->menu_step]);

        mc_draw_menu_item((int16_t)(MENU_ICON_X + offset), game->menu_item);
        mc_draw_menu_item((int16_t)(MENU_ICON_X + offset - game->menu_direction * MENU_ANIMATION_END),
                          game->menu_target);
    } else {
        gfx_draw_bitmap_rows(MENU_ICON_X, MENU_ICON_Y, mc_menu_bitmap[game->menu_item],
                             MENU_ICON_SIZE, MENU_ICON_SIZE, true);
        mc_text_center(42, mc_menu_name[game->menu_item], 1u, true);
    }
    gfx_fill_triangle(8, 32, 15, 25, 15, 39, true);
    gfx_fill_triangle(119, 32, 112, 25, 112, 39, true);
    for (uint8_t i = 0u; i < MENU_ITEM_NUMBER; i++) {
        int16_t x = (int16_t)(start_x + i * 10);

        if (i == game->menu_item) {
            gfx_fill_round_rect((int16_t)(x - 2), 53, 5, 5, 1, true);
        } else {
            gfx_draw_circle(x, 55, 2, true);
        }
    }
}

/* Sine of k * 6 degrees, times 10000 */
static int32_t mc_sin60(uint8_t k) {
    k = (uint8_t)(k % 60u);
    if (k <= 15u) {
        return mc_sine_quarter[k];
    }
    if (k <= 30u) {
        return mc_sine_quarter[30u - k];
    }
    if (k <= 45u) {
        return -mc_sine_quarter[k - 30u];
    }
    return -mc_sine_quarter[60u - k];
}

static int32_t mc_cos60(uint8_t k) {
    return mc_sin60((uint8_t)((k + 15u) % 60u));
}

static void mc_draw_hand(uint8_t position, int16_t length, uint8_t thickness) {
    int32_t s = mc_sin60(position);
    int32_t c = mc_cos60(position);
    int16_t x_end = (int16_t)(ANALOG_CX + (s * length) / 10000);
    int16_t y_end = (int16_t)(ANALOG_CY - (c * length) / 10000);
    int16_t px;
    int16_t py;

    gfx_draw_line(ANALOG_CX, ANALOG_CY, x_end, y_end, true);
    if (thickness < 2u) {
        return;
    }
    if (((c < 0) ? -c : c) > ((s < 0) ? -s : s)) {
        px = (c > 0) ? 1 : -1;
        py = 0;
    } else {
        px = 0;
        py = (s > 0) ? 1 : -1;
    }
    gfx_draw_line((int16_t)(ANALOG_CX + px), (int16_t)(ANALOG_CY + py), (int16_t)(x_end + px),
                  (int16_t)(y_end + py), true);
    if (thickness >= 3u) {
        gfx_draw_line((int16_t)(ANALOG_CX - px), (int16_t)(ANALOG_CY - py), (int16_t)(x_end - px),
                      (int16_t)(y_end - py), true);
    }
}

static void mc_draw_analog(const mini_clock_game_t *game) {
    const char *offset_text =
        mc_country[game->setting.world_country].utc_label + 3; /* after "UTC" */
    uint8_t length = (uint8_t)strlen(offset_text);
    char buffer[8];

    gfx_draw_rect(0u, 0u, MC_LCD_WIDTH, MC_LCD_HEIGHT, true);

    /* Date column */
    mc_text(11, 8, mc_weekday_short[(game->local_date.weekday <= RTC_WEEKDAY_SUN)
                                        ? game->local_date.weekday
                                        : 0u],
            1u, true);
    xsprintf(buffer, "%02u", game->local_date.date);
    mc_text(11, 20, buffer, 1u, true);
    xsprintf(buffer, "%02u", game->local_date.month);
    mc_text(11, 32, buffer, 1u, true);
    xsprintf(buffer, "%04u", game->local_date.year);
    mc_text(5, 47, buffer, 1u, true);

    /* Time zone panel */
    gfx_draw_round_rect(100, 8, 26, 48, 3, true);
    mc_text(104, 13, "UTC", 1u, true);
    gfx_draw_line(102, 23, 123, 23, true);
    if (length <= 2u) {
        mc_text((int16_t)(100 + (26 - length * 12) / 2), 32, offset_text, 2u, true);
    } else {
        mc_text((int16_t)(100 + (26 - length * 6) / 2), 36, offset_text, 1u, true);
    }

    /* Face */
    gfx_draw_circle(ANALOG_CX, ANALOG_CY, ANALOG_R, true);
    for (uint8_t hour = 1u; hour <= 12u; hour++) {
        uint8_t k = (uint8_t)(hour * 5u);
        int32_t s = mc_sin60(k);
        int32_t c = mc_cos60(k);
        int16_t tick = ((hour % 3u) == 0u) ? ANALOG_TICK_MAJOR : ANALOG_TICK_MINOR;
        int16_t nx;
        int16_t ny;

        gfx_draw_line((int16_t)(ANALOG_CX + (s * ANALOG_R) / 10000),
                      (int16_t)(ANALOG_CY - (c * ANALOG_R) / 10000),
                      (int16_t)(ANALOG_CX + (s * (ANALOG_R - tick)) / 10000),
                      (int16_t)(ANALOG_CY - (c * (ANALOG_R - tick)) / 10000), true);
        if ((hour % 3u) != 0u) {
            continue;
        }
        nx = (int16_t)(ANALOG_CX + (s * ANALOG_NUM_R) / 10000);
        ny = (int16_t)(ANALOG_CY - (c * ANALOG_NUM_R) / 10000);
        xsprintf(buffer, "%u", hour);
        mc_text((int16_t)(nx - ((hour < 10u) ? 2 : 5)), (int16_t)(ny - 3), buffer, 1u, true);
    }

    /* Hands: the hour hand moves in 6-degree steps (every 12 minutes). */
    mc_draw_hand((uint8_t)((game->local_time.hour % 12u) * 5u + game->local_time.min / 12u),
                 ANALOG_HOUR_LEN, 3u);
    mc_draw_hand(game->local_time.min, ANALOG_MIN_LEN, 2u);
    mc_draw_hand(game->local_time.sec, ANALOG_SEC_LEN, 1u);
    gfx_fill_circle(ANALOG_CX, ANALOG_CY, ANALOG_HUB_R, true);
}

static void mc_draw_alarm(const mini_clock_game_t *game) {
    const mini_clock_alarm_t *alarm = &game->alarm;
    char buffer[24];

    if (alarm->editing != 0u) {
        const mini_clock_alarm_item_t *item = &alarm->alarm[alarm->editing_alarm];
        const char *state = (item->enabled != 0u) ? "ON" : "OFF";
        const char *hint = "MODE = YES";

        gfx_draw_round_rect(0, 0, MC_LCD_WIDTH, MC_LCD_HEIGHT, 5, true);
        mc_text(5, 5, "Edit Alarm", 2u, true);
        switch (alarm->editing_field) {
            case ALARM_EDIT_HOUR:
                xsprintf(buffer, "[%02u]:%02u %s", item->hour, item->minute, state);
                hint = "Edit Hour";
                break;
            case ALARM_EDIT_MINUTE:
                xsprintf(buffer, "%02u:[%02u] %s", item->hour, item->minute, state);
                hint = "Edit Minute";
                break;
            case ALARM_EDIT_ENABLE:
                xsprintf(buffer, "%02u:%02u [%s]", item->hour, item->minute, state);
                hint = "Edit Enable";
                break;
            case ALARM_EDIT_DELETE:
                strcpy(buffer, "Delete?");
                break;
            default:
                strcpy(buffer, "Save?");
                break;
        }
        mc_text(5, 28, buffer, 2u, true);
        mc_text(5, 55, hint, 1u, true);
        return;
    }

    for (uint8_t i = 0u; i < ALARM_LIST_VISIBLE; i++) {
        uint8_t index = (uint8_t)(alarm->scroll_offset + i);
        uint8_t y = (uint8_t)(i * 13u);
        bool selected = (index == alarm->current_item);

        if (index >= alarm->total) {
            break;
        }
        if (selected) {
            gfx_fill_rect(0u, y, MC_LCD_WIDTH, 13u, true);
        }
        xsprintf(buffer, "%u. %02u:%02u %s", index + 1u, alarm->alarm[index].hour,
                 alarm->alarm[index].minute, (alarm->alarm[index].enabled != 0u) ? "[ON]" : "[OFF]");
        mc_text(4, (int16_t)(y + 3u), buffer, 1u, !selected);
    }

    {
        bool add_focus = (alarm->current_item == alarm->total);
        bool back_focus = (alarm->current_item == alarm->total + 1u);

        gfx_fill_rect(0u, 40u, MC_LCD_WIDTH, 24u, false);
        gfx_fill_round_rect(4, 43, 70, 14, 3, add_focus);
        gfx_draw_round_rect(4, 43, 70, 14, 3, true);
        mc_text(10, 47, "Add New", 1u, !add_focus);
        gfx_fill_round_rect(80, 43, 45, 14, 3, back_focus);
        gfx_draw_round_rect(80, 43, 45, 14, 3, true);
        mc_text(88, 47, "Back", 1u, !back_focus);
    }
}

static void mc_format_lap(char *buffer, uint32_t elapsed_ms) {
    uint32_t total_sec = elapsed_ms / 1000u;

    xsprintf(buffer, "%02lu:%02lu.%02lu", (unsigned long)(total_sec / 60u),
             (unsigned long)(total_sec % 60u), (unsigned long)((elapsed_ms % 1000u) / 10u));
}

static void mc_draw_stopwatch(const mini_clock_game_t *game) {
    const mini_clock_stopwatch_t *stopwatch = &game->stopwatch;
    char buffer[24];
    char time_text[16];

    gfx_draw_round_rect(0, 0, MC_LCD_WIDTH, MC_LCD_HEIGHT, 5, true);
    if (game->help) {
        mc_text(10, 3, "STOPWATCH", 2u, true);
        mc_text(15, 23, "MODE Start/Pause", 1u, true);
        mc_text(15, 33, "UP Lap", 1u, true);
        mc_text(15, 43, "DOWN Scroll", 1u, true);
        mc_text(15, 53, "LONG Reset", 1u, true);
        return;
    }
    mc_format_lap(time_text, stopwatch->elapsed_ms);
    mc_text_center(3, "STOPWATCH", 2u, true);
    mc_text_center(24, time_text, 2u, true);

    gfx_fill_round_rect(5, stopwatch->running ? 40 : 51, 28, 10, 2, true);
    mc_text(7, 42, "RUN", 1u, !stopwatch->running);
    mc_text(7, 53, "STOP", 1u, stopwatch->running);

    for (uint8_t i = 0u; i < 2u; i++) {
        uint8_t lap = (uint8_t)(stopwatch->lap_scroll + i);

        if (lap >= stopwatch->lap_count) {
            break;
        }
        mc_format_lap(time_text, stopwatch->lap_ms[lap]);
        xsprintf(buffer, "LAP%u %s", lap + 1u, time_text);
        mc_text(38, (int16_t)(42 + i * 10), buffer, 1u, true);
    }
}

static void mc_draw_timer(const mini_clock_game_t *game) {
    const mini_clock_timer_t *timer = &game->timer;
    static const char *const field_name[3] = {"HOUR", "MIN", "SEC"};
    static const uint8_t field_x[3] = {20u, 56u, 92u};
    char buffer[16];
    uint32_t total;
    uint32_t remain;
    uint8_t progress = 0u;

    if (game->help) {
        mc_text(34, 3, "TIMER", 2u, true);
        mc_text(15, 22, "MODE Select field", 1u, true);
        mc_text(15, 32, "UP Increase", 1u, true);
        mc_text(15, 42, "DOWN Decrease", 1u, true);
        mc_text(15, 52, "LONG START/BACK", 1u, true);
        return;
    }
    if (timer->finished) {
        gfx_fill_rect(0u, 0u, MC_LCD_WIDTH, MC_LCD_HEIGHT, true);
        mc_text(18, 8, "TIME UP", 2u, false);
        mc_text(20, 34, "MODE to stop", 1u, false);
        return;
    }
    total = timer->set_hour * 3600u + timer->set_min * 60u + timer->set_sec;
    remain = timer->remaining_hour * 3600u + timer->remaining_min * 60u + timer->remaining_sec;
    if ((total > 0u) && (remain <= total)) {
        progress = (uint8_t)(((total - remain) * 100u) / total);
    }
    gfx_draw_round_rect(0, 0, MC_LCD_WIDTH, MC_LCD_HEIGHT, 6, true);
    mc_text(34, 3, "TIMER", 2u, true);
    xsprintf(buffer, "%02u:%02u:%02u", timer->remaining_hour, timer->remaining_min,
             timer->remaining_sec);
    mc_text(20, 26, buffer, 2u, true);
    mc_text(5, 52, timer->running ? "RUNNING" : "STOPPED", 1u, true);
    mc_text(75, 52, field_name[timer->edit_field % 3u], 1u, true);
    if (progress > 0u) {
        gfx_fill_rect(5u, 60u, (uint8_t)((progress * 118u) / 100u), 3u, true);
    }
    if (!timer->running) {
        uint8_t x = field_x[timer->edit_field % 3u];

        gfx_draw_line(x, 45, (int16_t)(x + 22), 45, true);
    }
}

static void mc_draw_world_content(const mini_clock_game_t *game, uint8_t country, int16_t offset) {
    char buffer[12];

    gfx_draw_line(offset, 0, (int16_t)(offset + MC_LCD_WIDTH - 1), 0, true);
    gfx_draw_line(offset, MC_LCD_HEIGHT - 1, (int16_t)(offset + MC_LCD_WIDTH - 1),
                  MC_LCD_HEIGHT - 1, true);
    gfx_draw_line(offset, 0, offset, MC_LCD_HEIGHT - 1, true);
    gfx_draw_line((int16_t)(offset + MC_LCD_WIDTH - 1), 0, (int16_t)(offset + MC_LCD_WIDTH - 1),
                  MC_LCD_HEIGHT - 1, true);
    mc_text((int16_t)(offset + 30), 3, "World Clock", 1u, true);
    gfx_draw_line(offset, 12, (int16_t)(offset + MC_LCD_WIDTH), 12, true);
    mc_text((int16_t)(offset + 4), 16, mc_country[country].name, 1u, true);
    mc_text((int16_t)(offset + 61), 16, mc_country[country].utc_label, 1u, true);
    xsprintf(buffer, "%u", country + 1u);
    mc_text((int16_t)(offset + 116), 16, buffer, 1u, true);

    {
        /* Time of this city */
        rtc_time_t time;
        rtc_date_t date;

        mc_adjust_timezone(&mc_wall.time, &mc_wall.date, mc_country[country].offset_minutes, &time,
                           &date);
        xsprintf(buffer, "%02u:%02u:%02u", time.hour, time.min, game->local_time.sec);
    }
    mc_text((int16_t)(offset + 20), 28, buffer, 2u, true);
    mc_text((int16_t)(offset + 15), 52, "UP", 1u, true);
    mc_text((int16_t)(offset + 50), 52, "DOWN", 1u, true);
    mc_text((int16_t)(offset + 100), 52, "MODE", 1u, true);
}

static void mc_draw_world(const mini_clock_game_t *game) {
    if (game->world_animating) {
        mc_draw_world_content(game, game->world_old_country, game->world_offset);
        mc_draw_world_content(game, game->setting.world_country,
                              (int16_t)(game->world_offset + game->world_direction * MC_LCD_WIDTH));
    } else {
        mc_draw_world_content(game, game->setting.world_country, 0);
    }
}

static void mc_draw_calendar_month(const mini_clock_game_t *game) {
    const mini_clock_calendar_t *calendar = &game->calendar;
    char buffer[16];
    uint8_t first_dow =
        (uint8_t)(mc_weekday(calendar->view_year, calendar->view_month, 1u) - RTC_WEEKDAY_MON);
    uint8_t days = mc_days_in_month(calendar->view_year, calendar->view_month);
    uint8_t selected_row = (uint8_t)((first_dow + calendar->selected_day - 1u) / 7u);
    int16_t scroll_y = (selected_row >= 4u) ? (int16_t)((selected_row - 3u) * CALENDAR_ROW_H) : 0;

    xsprintf(buffer, "%s %u", mc_month_name[calendar->view_month], calendar->view_year);
    mc_text(40, 1, buffer, 1u, true);
    for (uint8_t d = 0u; d < 7u; d++) {
        mc_text((int16_t)(10 + d * CALENDAR_COL_W - 5), 9, mc_dow_name[d], 1u, true);
    }
    gfx_draw_line(0, 17, MC_LCD_WIDTH - 1, 17, true);

    for (uint8_t day = 1u; day <= days; day++) {
        uint8_t cell = (uint8_t)(first_dow + day - 1u);
        int16_t center_x = (int16_t)(10 + (cell % 7u) * CALENDAR_COL_W);
        int16_t y = (int16_t)(CALENDAR_GRID_Y + (cell / 7u) * CALENDAR_ROW_H - scroll_y);
        bool is_today = (day == calendar->today_day) && (calendar->view_month == calendar->today_month) &&
                        (calendar->view_year == calendar->today_year);
        bool selected = (day == calendar->selected_day);

        if ((y < 18) || (y > 61)) {
            continue;
        }
        if (selected) {
            gfx_fill_rect((uint8_t)(center_x - 6), (uint8_t)(y - 1), 13u, 8u, true);
        }
        if (is_today) {
            gfx_draw_rect((uint8_t)(center_x - 6), (uint8_t)(y - 1), 13u, 8u, true);
        }
        xsprintf(buffer, "%2u", day);
        mc_text((int16_t)(center_x - 5), y, buffer, 1u, !selected);
        if (mc_calendar_has_event(calendar, calendar->view_year, calendar->view_month, day) != 0u) {
            gfx_fill_rect((uint8_t)(center_x - 1), (uint8_t)(y + 8), 2u, 1u, true);
        }
    }
}

static void mc_draw_calendar_list(const mini_clock_game_t *game) {
    const mini_clock_calendar_t *calendar = &game->calendar;
    char buffer[24];
    uint8_t shown = 0u;
    uint8_t position = 0u;

    xsprintf(buffer, "%u %s %u", calendar->selected_day, mc_month_name[calendar->view_month],
             calendar->view_year);
    mc_text(2, 1, buffer, 1u, true);
    gfx_draw_line(0, 9, MC_LCD_WIDTH - 1, 9, true);

    for (uint8_t i = 0u; (i < calendar->total) && (shown < 2u); i++) {
        const mini_clock_event_t *event = &calendar->events[i];
        int16_t y;
        bool selected;

        if (!mc_calendar_on_selected_day(calendar, i)) {
            continue;
        }
        if (position < calendar->scroll_offset) {
            position++;
            continue;
        }
        y = (int16_t)(11 + shown * 18);
        selected = (calendar->current_event < calendar->total) && (i == calendar->current_event);
        if (selected) {
            gfx_fill_rect(0u, (uint8_t)y, MC_LCD_WIDTH, 17u, true);
        }
        mc_text(4, (int16_t)(y + 2), mc_category_name[event->category % CALENDAR_CATEGORY_MAX], 1u,
                !selected);
        if (event->alarm_enabled != 0u) {
            gfx_draw_round_rect(114, (int16_t)(y + 2), 10, 8, 2, !selected);
        }
        xsprintf(buffer, "%02u:%02u - %02u:%02u", event->start_hour, event->start_min,
                 event->end_hour, event->end_min);
        mc_text(4, (int16_t)(y + 10), buffer, 1u, !selected);
        shown++;
        position++;
    }
    if (shown == 0u) {
        mc_text(16, 26, "No events today", 1u, true);
    }
    gfx_draw_line(0, 50, MC_LCD_WIDTH - 1, 50, true);
    mc_text(2, 54, "Mode: Edit", 1u, true);
}

static void mc_draw_calendar_edit(const mini_clock_game_t *game) {
    const mini_clock_calendar_t *calendar = &game->calendar;
    const mini_clock_event_t *event;
    char buffer[20];

    if (calendar->editing_event >= calendar->total) {
        mc_text(25, 30, "NO EVENT", 1u, true);
        return;
    }
    event = &calendar->events[calendar->editing_event];
    gfx_draw_round_rect(0, 0, MC_LCD_WIDTH, MC_LCD_HEIGHT, 4, true);
    mc_text(4, 4, (calendar->is_new_event != 0u) ? "Add Event" : "Edit Event", 1u, true);
    if (calendar->editing_field < CALENDAR_FIELD_MAX) {
        mc_text(4, 16, mc_field_label[calendar->editing_field], 1u, true);
    }
    switch (calendar->editing_field) {
        case CALENDAR_FIELD_YEAR:
            xsprintf(buffer, "%u", event->year);
            break;
        case CALENDAR_FIELD_MONTH:
            xsprintf(buffer, "%s", mc_month_name[event->month % 13u]);
            break;
        case CALENDAR_FIELD_DAY:
            xsprintf(buffer, "%u", event->day);
            break;
        case CALENDAR_FIELD_CATEGORY:
            xsprintf(buffer, "%s", mc_category_name[event->category % CALENDAR_CATEGORY_MAX]);
            break;
        case CALENDAR_FIELD_START_HOUR:
            xsprintf(buffer, "%02u", event->start_hour);
            break;
        case CALENDAR_FIELD_END_HOUR:
            xsprintf(buffer, "%02u", event->end_hour);
            break;
        case CALENDAR_FIELD_START_MIN:
            xsprintf(buffer, "%02u", event->start_min);
            break;
        case CALENDAR_FIELD_END_MIN:
            xsprintf(buffer, "%02u", event->end_min);
            break;
        case CALENDAR_FIELD_ALARM:
            xsprintf(buffer, "%s", (event->alarm_enabled != 0u) ? "ON" : "OFF");
            break;
        default:
            buffer[0] = '\0';
            break;
    }
    mc_text(4, 28, buffer, 2u, true);
    gfx_fill_rect(8u, 48u,
                  (uint8_t)(((uint16_t)(calendar->editing_field + 1u) * 110u) / CALENDAR_FIELD_MAX),
                  4u, true);
    mc_text(4, 54, "UP/DN:val MD:next", 1u, true);
}

static void mc_draw_calendar(const mini_clock_game_t *game) {
    const mini_clock_calendar_t *calendar = &game->calendar;

    if (calendar->ringing != 0u) {
        char buffer[8];

        gfx_draw_round_rect(8, 8, 112, 48, 5, true);
        gfx_draw_round_rect(10, 10, 108, 44, 4, true);
        mc_text(32, 14, "* REMINDER *", 1u, true);
        if (calendar->ringing_event < calendar->total) {
            const mini_clock_event_t *event = &calendar->events[calendar->ringing_event];

            mc_text(14, 28, mc_category_name[event->category % CALENDAR_CATEGORY_MAX], 1u, true);
            xsprintf(buffer, "%02u:%02u", event->start_hour, event->start_min);
            mc_text(80, 28, buffer, 1u, true);
        }
        mc_text(22, 44, "MODE: dismiss", 1u, true);
        return;
    }
    switch (calendar->mode) {
        case CALENDAR_MODE_LIST:
            mc_draw_calendar_list(game);
            break;
        case CALENDAR_MODE_EDIT:
            mc_draw_calendar_edit(game);
            break;
        case CALENDAR_MODE_MONTH:
        default:
            mc_draw_calendar_month(game);
            break;
    }
}

static void mc_draw_list_frame(uint8_t index, bool selected, const char *name) {
    int16_t y = (int16_t)(SETTING_FRAME_Y_1 + SETTING_FRAME_STEP * index);

    if (selected) {
        gfx_fill_round_rect(SETTING_FRAME_X, y, SETTING_FRAME_W, SETTING_FRAME_H, SETTING_FRAME_R,
                            true);
    } else {
        gfx_draw_round_rect(SETTING_FRAME_X, y, SETTING_FRAME_W, SETTING_FRAME_H, SETTING_FRAME_R,
                            true);
    }
    mc_text(8, (int16_t)(y + 2), name, 1u, !selected);
}

static void mc_draw_setting(const mini_clock_game_t *game) {
    for (uint8_t i = 0u; i < SETTING_ITEM_NUMBER; i++) {
        bool selected = (i == game->list_item);
        int16_t y = (int16_t)(SETTING_FRAME_Y_1 + SETTING_FRAME_STEP * i);

        mc_draw_list_frame(i, selected, mc_setting_name[i]);
        gfx_draw_bitmap_rows(105, (int16_t)(y + 1), mc_setting_bitmap[i], 11, 11, !selected);
    }
}

static void mc_draw_setting_display(const mini_clock_game_t *game) {
    for (uint8_t i = 0u; i < SETTING_DISPLAY_ITEM_NUMBER; i++) {
        bool selected = (i == game->list_item);
        int16_t y = (int16_t)(SETTING_FRAME_Y_1 + SETTING_FRAME_STEP * i + 2);
        const char *value = NULL;

        mc_draw_list_frame(i, selected, mc_setting_display_name[i]);
        if (i == SETTING_DISPLAY_FORMAT) {
            value = (game->setting.format_12h != 0u) ? "[12]" : "[24]";
        } else if (i == SETTING_DISPLAY_COLOR) {
            value = (game->setting.color_invert != 0u) ? "[INV]" : "[NOR]";
        } else if (i == SETTING_DISPLAY_BRIGHT) {
            value = mc_bright_label[game->setting.bright_level];
        }
        if (value != NULL) {
            mc_text(92, y, value, 1u, !selected);
        }
    }
}

static void mc_draw_setting_sound(const mini_clock_game_t *game) {
    for (uint8_t i = 0u; i < SETTING_SOUND_ITEM_NUMBER; i++) {
        bool selected = (i == game->list_item);
        int16_t y = (int16_t)(SETTING_FRAME_Y_1 + SETTING_FRAME_STEP * i);

        mc_draw_list_frame(i, selected, mc_setting_sound_name[i]);
        if (i == SETTING_SOUND_MUTE) {
            gfx_draw_bitmap_rows(110, (int16_t)(y + 2),
                                 (game->setting.sound_off != 0u) ? mini_clock_clock_setting_speaker_off
                                                                 : mini_clock_clock_setting_speaker_on,
                                 8, 7, !selected);
        } else if (i == SETTING_SOUND_CHIME) {
            gfx_draw_bitmap_rows(110, (int16_t)(y + 1),
                                 (game->setting.chime_enabled != 0u) ? mini_clock_bell_ring
                                                                     : mini_clock_bell_off,
                                 11, 11, !selected);
        } else if (i == SETTING_SOUND_ALARM) {
            mc_text(65, (int16_t)(y + 2), mc_alarm_sound_name[game->setting.alarm_sound], 1u,
                    !selected);
        }
    }
}

/* Text with a filled box behind it when selected */
static void mc_draw_field(int16_t x, int16_t y, const char *text, uint8_t size, bool selected) {
    if (selected) {
        uint8_t char_w = (uint8_t)(MC_CHAR_W * size);
        uint8_t char_h = (uint8_t)(8u * size);

        gfx_fill_rect((uint8_t)(x - MAIN_SELECT_PAD_X), (uint8_t)(y - MAIN_SELECT_PAD_Y),
                      (uint8_t)(strlen(text) * char_w + MAIN_SELECT_PAD_X * 2),
                      (uint8_t)(char_h + MAIN_SELECT_PAD_Y * 2), true);
    }
    mc_text(x, y, text, size, !selected);
}

static void mc_draw_time_setting(const mini_clock_game_t *game) {
    char buffer[8];
    const uint8_t field = game->edit_field;

    gfx_draw_rect(0u, 0u, MC_LCD_WIDTH, MC_LCD_HEIGHT, true);
    mc_draw_weekdays(game->edit_date.weekday, field == TIME_SETTING_WEEKDAY);
    gfx_draw_round_rect(6, 18, 116, 32, 4, true);

    xsprintf(buffer, "%02u", game->edit_time.hour);
    mc_draw_field(MAIN_TIME_X, MAIN_TIME_Y, buffer, 2u, field == TIME_SETTING_HOUR);
    mc_draw_field(MAIN_TIME_X + 24, MAIN_TIME_Y, ":", 2u, false);
    xsprintf(buffer, "%02u", game->edit_time.min);
    mc_draw_field(MAIN_TIME_X + 36, MAIN_TIME_Y, buffer, 2u, field == TIME_SETTING_MIN);
    mc_draw_field(MAIN_TIME_X + 60, MAIN_TIME_Y, ":", 2u, false);
    xsprintf(buffer, "%02u", game->edit_time.sec);
    mc_draw_field(MAIN_TIME_X + 72, MAIN_TIME_Y, buffer, 2u, field == TIME_SETTING_SEC);

    xsprintf(buffer, "%04u", game->edit_date.year);
    mc_draw_field(MAIN_DATE_X, MAIN_DATE_Y, buffer, 1u, field == TIME_SETTING_YEAR);
    mc_draw_field(MAIN_DATE_X + 24, MAIN_DATE_Y, "-", 1u, false);
    xsprintf(buffer, "%02u", game->edit_date.month);
    mc_draw_field(MAIN_DATE_X + 30, MAIN_DATE_Y, buffer, 1u, field == TIME_SETTING_MONTH);
    mc_draw_field(MAIN_DATE_X + 42, MAIN_DATE_Y, "-", 1u, false);
    xsprintf(buffer, "%02u", game->edit_date.date);
    mc_draw_field(MAIN_DATE_X + 48, MAIN_DATE_Y, buffer, 1u, field == TIME_SETTING_DATE);
    mc_draw_field(TIME_SETTING_SAVE_X, MAIN_DATE_Y, "OK", 1u, field == TIME_SETTING_SAVE);
}

static void mc_draw_ringing(const mini_clock_game_t *game) {
    char time_text[12];

    mc_format_time(time_text, &game->local_time, game->setting.format_12h);
    if (game->ring_blink) {
        gfx_fill_rect(0u, 0u, MC_LCD_WIDTH, 24u, true);
    } else {
        gfx_draw_rect(0u, 0u, MC_LCD_WIDTH, 24u, true);
    }
    if (game->ring_source < RING_SOURCE_NONE) {
        mc_text_center(RINGING_TITLE_Y, mc_ring_title[game->ring_source], 2u, !game->ring_blink);
    }
    mc_text_center(RINGING_TIME_Y, time_text, 2u, true);
    mc_text_center(RINGING_HINT_Y, "Press any key", 1u, true);
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void mini_clock_game_init(void *context, uint32_t seed) {
    mini_clock_game_t *game = (mini_clock_game_t *)context;
    uint32_t now = mc_now();

    (void)seed;
    if (game == NULL) {
        return;
    }
    memset(game, 0, sizeof(*game));
    audio_player_init(&game->audio);
    game->ring_source = RING_SOURCE_NONE;
    game->timer.set_min = 1u;
    game->timer.edit_field = TIMER_EDIT_MIN;
    mc_timer_reload(&game->timer);
    game->calendar.current_event = CALENDAR_EVENT_NONE;
    game->calendar.editing_event = CALENDAR_EVENT_NONE;

    if (!mc_wall.started) {
        /* Until the time is set or read from the RTC: 2026-01-01 00:00:00, a Thursday. */
        mc_wall.date.date = 1u;
        mc_wall.date.month = 1u;
        mc_wall.date.year = 2026u;
        mc_wall.date.weekday = 4u;
        mc_wall.tick = now;
        mc_wall.started = true;
    }
    rtc_pcf85063a_init();
    mc_wall_rtc_sync(now);
    mc_wall_advance(now);

    mc_setting_read(game);
    mc_alarm_load(game);
    mc_calendar_load(game);
    mc_display_apply(game);
    mc_update_local(game);
    game->last_second = game->local_time.sec;
    mc_calendar_setup(game);
    mc_calendar_restore_fired(game);
    mc_sound(game, tones_startup);

    if (mc_wall.valid) {
        mc_enter(game, MINI_CLOCK_SCREEN_MAIN);
    } else {
        /* No RTC module and the time was not set since power-on: ask for it first. */
        game->back_screen = MINI_CLOCK_SCREEN_MAIN;
        mc_enter(game, MINI_CLOCK_SCREEN_TIME_SETTING);
    }
    game->last_tick = now;
}

void mini_clock_game_deinit(void *context) {
    mini_clock_game_t *game = (mini_clock_game_t *)context;

    if (game != NULL) {
        audio_stop(&game->audio);
    }
    /* Leave the display as the other games expect it. */
    (void)display_set_invert(false);
    (void)display_set_contrast(DEFAULT_CONTRAST);
}

void mini_clock_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms) {
    mini_clock_game_t *game = (mini_clock_game_t *)context;
    uint32_t now;
    uint32_t delta;
    uint8_t events;

    if (game == NULL) {
        return;
    }
    now = mc_now();
    delta = now - game->last_tick;
    game->last_tick = now;
    audio_update(&game->audio, elapsed_ms);

    mc_wall_service(now);
    mc_update_local(game);
    if (game->stopwatch.running) {
        game->stopwatch.elapsed_ms += delta;
    }
    if (game->local_time.sec != game->last_second) {
        game->last_second = game->local_time.sec;
        mc_on_second(game);
    }

    events = mc_button_events(game, input_state, elapsed_ms);
    for (uint8_t bit = 0u; bit < 8u; bit++) {
        uint8_t event = (uint8_t)(1u << bit);

        if (((events & event) != 0u) && !game->return_to_menu) {
            mc_handle_event(game, event);
        }
    }
    mc_animate(game, elapsed_ms);
}

void mini_clock_game_draw(const void *context) {
    const mini_clock_game_t *game = (const mini_clock_game_t *)context;

    gfx_clear();
    if (game == NULL) {
        return;
    }
    switch (game->screen) {
        case MINI_CLOCK_SCREEN_MENU:
            mc_draw_menu(game);
            break;
        case MINI_CLOCK_SCREEN_ANALOG:
            mc_draw_analog(game);
            break;
        case MINI_CLOCK_SCREEN_ALARM:
            mc_draw_alarm(game);
            break;
        case MINI_CLOCK_SCREEN_STOPWATCH:
            mc_draw_stopwatch(game);
            break;
        case MINI_CLOCK_SCREEN_TIMER:
            mc_draw_timer(game);
            break;
        case MINI_CLOCK_SCREEN_WORLD:
            mc_draw_world(game);
            break;
        case MINI_CLOCK_SCREEN_CALENDAR:
            mc_draw_calendar(game);
            break;
        case MINI_CLOCK_SCREEN_SETTING:
            mc_draw_setting(game);
            break;
        case MINI_CLOCK_SCREEN_TIME_SETTING:
            mc_draw_time_setting(game);
            break;
        case MINI_CLOCK_SCREEN_SETTING_DISPLAY:
            mc_draw_setting_display(game);
            break;
        case MINI_CLOCK_SCREEN_SETTING_SOUND:
            mc_draw_setting_sound(game);
            break;
        case MINI_CLOCK_SCREEN_RINGING:
            mc_draw_ringing(game);
            break;
        case MINI_CLOCK_SCREEN_MAIN:
        default:
            mc_draw_main(game);
            break;
    }
}

bool mini_clock_game_wants_menu(const void *context) {
    const mini_clock_game_t *game = (const mini_clock_game_t *)context;

    return (game != NULL) && game->return_to_menu;
}
