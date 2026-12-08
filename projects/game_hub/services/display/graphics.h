/**
 ******************************************************************************
 * @file    graphics.h
 * @brief   Graphics
 *
 * @module  Game Hub - Display
 ******************************************************************************
 */

#ifndef GRAPHICS_H
#define GRAPHICS_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define GFX_WIDTH       (128u)
#define GFX_HEIGHT      (64u)
#define GFX_BUFFER_SIZE (GFX_WIDTH * GFX_HEIGHT / 8u)

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
void gfx_clear(void);
void gfx_draw_pixel(uint8_t x, uint8_t y, bool on);
void gfx_draw_bitmap(uint8_t x, uint8_t y, const uint8_t *bitmap, uint8_t width, uint8_t height,
                     bool on);
void gfx_fill_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on);
/* Read-only page-major framebuffer: buffer[(y / 8) * GFX_WIDTH + x], bit y % 8. */
const uint8_t *gfx_get_buffer(size_t *size);
void gfx_draw_text(uint8_t x, uint8_t y, const char *text, uint8_t size, bool foreground,
                   bool background);
void gfx_draw_number(uint8_t x, uint8_t y, uint32_t value, uint8_t size, bool foreground,
                     bool background);
void gfx_draw_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on);
void gfx_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, bool on);
void gfx_draw_round_rect(int16_t x, int16_t y, int16_t width, int16_t height, int16_t radius,
                         bool on);
void gfx_fill_round_rect(int16_t x, int16_t y, int16_t width, int16_t height, int16_t radius,
                         bool on);
void gfx_draw_circle(int16_t x, int16_t y, int16_t radius, bool on);
void gfx_fill_circle(int16_t x, int16_t y, int16_t radius, bool on);
void gfx_draw_triangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2,
                       bool on);
void gfx_fill_triangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2,
                       bool on);
/* Row-major, MSB-first bitmap (Adafruit GFX drawBitmap format), clipped to the screen. */
void gfx_draw_bitmap_rows(int16_t x, int16_t y, const uint8_t *bitmap, int16_t width,
                          int16_t height, bool on);
void gfx_draw_text_at(int16_t x, int16_t y, const char *text, uint8_t size, bool foreground);
void gfx_draw_number_at(int16_t x, int16_t y, int32_t value, uint8_t size, bool foreground);

#ifdef __cplusplus
}
#endif

#endif
