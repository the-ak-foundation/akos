/**
 ******************************************************************************
 * @file    rtc_pcf85063a.c
 * @brief   External PCF85063A real-time clock driver
 *
 * @module  Game Hub - RTC
 ******************************************************************************
 */

/*
 * The PCF85063A module sits on the Qwiic/Grove connector (I2C1 pins PB6/PB7). The bus is driven
 * in software at about 100 kHz, so the driver needs no I2C peripheral setup and a missing module
 * only costs one unacknowledged address byte per call.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "rtc_pcf85063a.h"

#include <stddef.h>

#include "io_cfg.h"
#include "stm32l1xx.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define PCF85063A_I2C_ADDR    (0x51u)
#define PCF85063A_REG_CTRL_1  (0x00u)
#define PCF85063A_REG_SECONDS (0x04u)
#define PCF85063A_SECONDS_OS  (0x80u)

/* About 5 us at 32 MHz: half of a 100 kHz clock period. */
#define RTC_I2C_DELAY_LOOPS  (40u)
#define RTC_I2C_STRETCH_LOOPS (2000u)

/*==================================================================================================
*                                        PRIVATE FUNCTIONS
==================================================================================================*/

/*----------------------------------------------------------------------------------------------
 * Software I2C
 *--------------------------------------------------------------------------------------------*/
static void rtc_i2c_delay(void) {
    for (volatile uint32_t loop = 0u; loop < RTC_I2C_DELAY_LOOPS; loop++) {
        __NOP();
    }
}

static void rtc_i2c_pin_init(uint8_t pin) {
    const uint32_t shift = (uint32_t)pin * 2u;
    const uint32_t mask = 1u << pin;

    /* Open drain with the internal pull-up, released (high) by default. */
    RTC_I2C_IO_PORT->BSRR = mask;
    RTC_I2C_IO_PORT->OTYPER |= mask;
    RTC_I2C_IO_PORT->OSPEEDR = (RTC_I2C_IO_PORT->OSPEEDR & ~(3u << shift)) | (1u << shift);
    RTC_I2C_IO_PORT->PUPDR = (RTC_I2C_IO_PORT->PUPDR & ~(3u << shift)) | (1u << shift);
    RTC_I2C_IO_PORT->MODER = (RTC_I2C_IO_PORT->MODER & ~(3u << shift)) | (1u << shift);
}

static void rtc_i2c_scl(bool high) {
    RTC_I2C_IO_PORT->BSRR = high ? (1u << RTC_SCL_IO_PIN) : (1u << (RTC_SCL_IO_PIN + 16u));
    if (high) {
        /* Let a slave stretch the clock. */
        for (uint32_t loop = 0u; loop < RTC_I2C_STRETCH_LOOPS; loop++) {
            if ((RTC_I2C_IO_PORT->IDR & (1u << RTC_SCL_IO_PIN)) != 0u) {
                break;
            }
        }
    }
    rtc_i2c_delay();
}

static void rtc_i2c_sda(bool high) {
    RTC_I2C_IO_PORT->BSRR = high ? (1u << RTC_SDA_IO_PIN) : (1u << (RTC_SDA_IO_PIN + 16u));
    rtc_i2c_delay();
}

static bool rtc_i2c_sda_read(void) {
    return (RTC_I2C_IO_PORT->IDR & (1u << RTC_SDA_IO_PIN)) != 0u;
}

static void rtc_i2c_start(void) {
    rtc_i2c_sda(true);
    rtc_i2c_scl(true);
    rtc_i2c_sda(false);
    rtc_i2c_scl(false);
}

static void rtc_i2c_stop(void) {
    rtc_i2c_sda(false);
    rtc_i2c_scl(true);
    rtc_i2c_sda(true);
}

static bool rtc_i2c_write_byte(uint8_t value) {
    bool acknowledged;

    for (uint8_t bit = 0u; bit < 8u; bit++) {
        rtc_i2c_sda((value & 0x80u) != 0u);
        rtc_i2c_scl(true);
        rtc_i2c_scl(false);
        value = (uint8_t)(value << 1);
    }
    rtc_i2c_sda(true);
    rtc_i2c_scl(true);
    acknowledged = !rtc_i2c_sda_read();
    rtc_i2c_scl(false);
    return acknowledged;
}

static uint8_t rtc_i2c_read_byte(bool acknowledge) {
    uint8_t value = 0u;

    rtc_i2c_sda(true);
    for (uint8_t bit = 0u; bit < 8u; bit++) {
        rtc_i2c_scl(true);
        value = (uint8_t)((value << 1) | (rtc_i2c_sda_read() ? 1u : 0u));
        rtc_i2c_scl(false);
    }
    rtc_i2c_sda(!acknowledge);
    rtc_i2c_scl(true);
    rtc_i2c_scl(false);
    rtc_i2c_sda(true);
    return value;
}

/* Clock out a slave that still holds SDA low after an interrupted transfer. */
static void rtc_i2c_bus_clear(void) {
    rtc_i2c_sda(true);
    for (uint8_t pulse = 0u; (pulse < 9u) && !rtc_i2c_sda_read(); pulse++) {
        rtc_i2c_scl(false);
        rtc_i2c_scl(true);
    }
    rtc_i2c_stop();
}

static bool rtc_read_regs(uint8_t reg, uint8_t *data, uint8_t length) {
    bool ok;

    rtc_i2c_start();
    ok = rtc_i2c_write_byte((uint8_t)(PCF85063A_I2C_ADDR << 1)) && rtc_i2c_write_byte(reg);
    if (ok) {
        rtc_i2c_start();
        ok = rtc_i2c_write_byte((uint8_t)((PCF85063A_I2C_ADDR << 1) | 1u));
    }
    if (ok) {
        for (uint8_t index = 0u; index < length; index++) {
            data[index] = rtc_i2c_read_byte(index + 1u < length);
        }
    }
    rtc_i2c_stop();
    return ok;
}

static bool rtc_write_regs(uint8_t reg, const uint8_t *data, uint8_t length) {
    bool ok;

    rtc_i2c_start();
    ok = rtc_i2c_write_byte((uint8_t)(PCF85063A_I2C_ADDR << 1)) && rtc_i2c_write_byte(reg);
    for (uint8_t index = 0u; ok && (index < length); index++) {
        ok = rtc_i2c_write_byte(data[index]);
    }
    rtc_i2c_stop();
    return ok;
}

/*----------------------------------------------------------------------------------------------
 * Conversions
 *--------------------------------------------------------------------------------------------*/
static uint8_t rtc_bcd_to_bin(uint8_t value) {
    return (uint8_t)(((value >> 4) * 10u) + (value & 0x0Fu));
}

static uint8_t rtc_bin_to_bcd(uint8_t value) {
    return (uint8_t)(((value / 10u) << 4) | (value % 10u));
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void rtc_pcf85063a_init(void) {
    RCC->AHBENR |= RTC_I2C_IO_CLOCK;
    rtc_i2c_pin_init(RTC_SCL_IO_PIN);
    rtc_i2c_pin_init(RTC_SDA_IO_PIN);
    rtc_i2c_bus_clear();
}

bool rtc_pcf85063a_read(rtc_time_t *time, rtc_date_t *date, bool *time_lost) {
    /* Seconds, minutes, hours, days, weekdays, months, years in one burst so they agree. */
    uint8_t data[7];

    if ((time == NULL) || (date == NULL) || !rtc_read_regs(PCF85063A_REG_SECONDS, data, 7u)) {
        return false;
    }
    if (time_lost != NULL) {
        *time_lost = (data[0] & PCF85063A_SECONDS_OS) != 0u;
    }
    time->sec = rtc_bcd_to_bin(data[0] & 0x7Fu);
    time->min = rtc_bcd_to_bin(data[1] & 0x7Fu);
    time->hour = rtc_bcd_to_bin(data[2] & 0x3Fu);
    date->date = rtc_bcd_to_bin(data[3] & 0x3Fu);
    date->weekday = ((data[4] & 0x07u) == 0u) ? RTC_WEEKDAY_SUN : (uint8_t)(data[4] & 0x07u);
    date->month = rtc_bcd_to_bin(data[5] & 0x1Fu);
    date->year = (uint16_t)(2000u + rtc_bcd_to_bin(data[6]));

    /* Reject what a floating bus or a half-written chip would give. */
    return (time->sec < 60u) && (time->min < 60u) && (time->hour < 24u) && (date->date >= 1u) &&
           (date->date <= 31u) && (date->month >= 1u) && (date->month <= 12u);
}

bool rtc_pcf85063a_write(const rtc_time_t *time, const rtc_date_t *date) {
    uint8_t control = 0u;
    uint8_t data[7];

    if ((time == NULL) || (date == NULL)) {
        return false;
    }
    /* 24-hour mode, oscillator running. Writing the seconds clears the time-lost flag. */
    if (!rtc_write_regs(PCF85063A_REG_CTRL_1, &control, 1u)) {
        return false;
    }
    data[0] = rtc_bin_to_bcd(time->sec);
    data[1] = rtc_bin_to_bcd(time->min);
    data[2] = rtc_bin_to_bcd(time->hour);
    data[3] = rtc_bin_to_bcd(date->date);
    data[4] = (date->weekday == RTC_WEEKDAY_SUN) ? 0u : date->weekday;
    data[5] = rtc_bin_to_bcd(date->month);
    data[6] = rtc_bin_to_bcd((date->year >= 2000u) ? (uint8_t)(date->year - 2000u) : 0u);
    return rtc_write_regs(PCF85063A_REG_SECONDS, data, 7u);
}
