/**
 ******************************************************************************
 * @file    rtc_pcf85063a.h
 * @brief   External PCF85063A real-time clock driver
 *
 * @module  Game Hub - RTC
 ******************************************************************************
 */

#ifndef __RTC_PCF85063A_H__
#define __RTC_PCF85063A_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define RTC_WEEKDAY_MON (1u)
#define RTC_WEEKDAY_SUN (7u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/
typedef struct {
    uint8_t hour;
    uint8_t min;
    uint8_t sec;
} rtc_time_t;

typedef struct {
    uint8_t date;
    uint8_t month;
    uint16_t year;
    uint8_t weekday; /* RTC_WEEKDAY_MON (1) .. RTC_WEEKDAY_SUN (7) */
} rtc_date_t;

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
/* Set up the bus pins and release a stuck bus. Safe to call when no module is plugged in. */
void rtc_pcf85063a_init(void);
/* Read the time and date. Returns false when the chip does not answer. time_lost (optional) is
 * set when the chip lost power since the time was last written. */
bool rtc_pcf85063a_read(rtc_time_t *time, rtc_date_t *date, bool *time_lost);
/* Write the time and date and clear the time-lost flag. */
bool rtc_pcf85063a_write(const rtc_time_t *time, const rtc_date_t *date);

#ifdef __cplusplus
}
#endif

#endif /* __RTC_PCF85063A_H__ */
