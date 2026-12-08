/**
 ******************************************************************************
 * @file    graphics_text.cpp
 * @brief   Graphics text bridge
 *
 * @module  Game Hub - Display
 ******************************************************************************
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "graphics.h"

#include "Adafruit_GFX.h"

class Graphics : public Adafruit_GFX {
  public:
    Graphics() : Adafruit_GFX(GFX_WIDTH, GFX_HEIGHT) {
        setTextWrap(false);
    }

    void drawPixel(int16_t x, int16_t y, uint16_t color) override {
        if ((x < 0) || (y < 0) || (x >= (int16_t)GFX_WIDTH) || (y >= (int16_t)GFX_HEIGHT)) {
            return;
        }
        gfx_draw_pixel((uint8_t)x, (uint8_t)y, color != 0u);
    }
};

/*==================================================================================================
*                                         LOCAL VARIABLES
==================================================================================================*/

static Graphics graphics_text;

extern "C" void gfx_draw_text(uint8_t x, uint8_t y, const char *text, uint8_t size, bool foreground,
                              bool background) {
    graphics_text.setCursor(x, y);
    graphics_text.setTextSize(size);
    graphics_text.setTextColor(foreground ? 1u : 0u, background ? 1u : 0u);
    graphics_text.print(text);
}

extern "C" void gfx_draw_number(uint8_t x, uint8_t y, uint32_t value, uint8_t size, bool foreground,
                                bool background) {
    graphics_text.setCursor(x, y);
    graphics_text.setTextSize(size);
    graphics_text.setTextColor(foreground ? 1u : 0u, background ? 1u : 0u);
    graphics_text.print(value);
}

extern "C" void gfx_draw_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on) {
    graphics_text.drawRect(x, y, width, height, on ? 1u : 0u);
}

extern "C" void gfx_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, bool on) {
    graphics_text.drawLine(x0, y0, x1, y1, on ? 1u : 0u);
}

extern "C" void gfx_draw_round_rect(int16_t x, int16_t y, int16_t width, int16_t height,
                                    int16_t radius, bool on) {
    graphics_text.drawRoundRect(x, y, width, height, radius, on ? 1u : 0u);
}

extern "C" void gfx_fill_round_rect(int16_t x, int16_t y, int16_t width, int16_t height,
                                    int16_t radius, bool on) {
    graphics_text.fillRoundRect(x, y, width, height, radius, on ? 1u : 0u);
}

extern "C" void gfx_draw_circle(int16_t x, int16_t y, int16_t radius, bool on) {
    graphics_text.drawCircle(x, y, radius, on ? 1u : 0u);
}

extern "C" void gfx_fill_circle(int16_t x, int16_t y, int16_t radius, bool on) {
    graphics_text.fillCircle(x, y, radius, on ? 1u : 0u);
}

extern "C" void gfx_draw_triangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2,
                                  int16_t y2, bool on) {
    graphics_text.drawTriangle(x0, y0, x1, y1, x2, y2, on ? 1u : 0u);
}

extern "C" void gfx_fill_triangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2,
                                  int16_t y2, bool on) {
    graphics_text.fillTriangle(x0, y0, x1, y1, x2, y2, on ? 1u : 0u);
}

extern "C" void gfx_draw_bitmap_rows(int16_t x, int16_t y, const uint8_t *bitmap, int16_t width,
                                     int16_t height, bool on) {
    if (bitmap == NULL) {
        return;
    }
    graphics_text.drawBitmap(x, y, bitmap, width, height, on ? 1u : 0u);
}

extern "C" void gfx_draw_text_at(int16_t x, int16_t y, const char *text, uint8_t size,
                                 bool foreground) {
    graphics_text.setCursor(x, y);
    graphics_text.setTextSize(size);
    graphics_text.setTextColor(foreground ? 1u : 0u);
    graphics_text.print(text);
}

extern "C" void gfx_draw_number_at(int16_t x, int16_t y, int32_t value, uint8_t size,
                                   bool foreground) {
    graphics_text.setCursor(x, y);
    graphics_text.setTextSize(size);
    graphics_text.setTextColor(foreground ? 1u : 0u);
    if (value < 0) {
        graphics_text.print("-");
        graphics_text.print((uint32_t)(-(int64_t)value));
    } else {
        graphics_text.print((uint32_t)value);
    }
}
