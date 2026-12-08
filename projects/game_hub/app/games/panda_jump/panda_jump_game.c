/**
 ******************************************************************************
 * @file    panda_jump_game.c
 * @brief   Panda Jump game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

/*
 * Port of Panda Jump (https://github.com/MinhQuocNguyenHoang/Panda-Jump-Game, MIT, Copyright (c)
 * 2022 AK Foundation). The panda, bugs and arrows were separate AK tasks driven by a 100 ms
 * display timer; here they run in the same order on one 100 ms tick. Mode climbs when it is
 * tapped and slides down when it is held for 200 ms, as with the original long press. Changes
 * from the original: sound is on by default, the welcome and idle screens are left out, and Exit
 * returns to the Game Hub. Settings and the top three scores are kept in EEPROM.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "panda_jump_game.h"

#include <stddef.h>
#include <string.h>

#include "eeprom.h"
#include "game_input.h"
#include "graphics.h"
#include "panda_jump_bitmap.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define PJ_LCD_W (128)
#define PJ_LCD_H (64)

#define PJ_TICK_MS       (100u)
#define PJ_LONG_PRESS_MS (200u)
#define PJ_TIME_TICKS    (5u) /* survival time counts in half seconds */

#define PJ_PANDA_SIZE  (16)
#define PJ_PANDA_Y     (32)
#define PJ_PANDA_Y_MAX (48)
#define PJ_PANDA_STEP  (4)
#define PJ_THREAT_SIZE (8)
#define PJ_ARROW_END_X (102)

#define PJ_MENU_ITEMS    (4u)
#define PJ_SETTING_ITEMS (4u)

/* EEPROM: after In The Depth (0x0580). */
#define PJ_EEPROM_ADDR  (0x05C0u)
#define PJ_EEPROM_MAGIC (0x706A6D70u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/
typedef struct {
    uint8_t max_count;
    uint8_t spawn_percent;
    uint8_t speed_min;
    uint8_t speed_max;
} pj_spawn_rule_t;

/*==================================================================================================
*                                         LOCAL CONSTANTS
==================================================================================================*/
static const uint8_t pj_bamboo_x[3] = {16u, 48u, 80u};

/* Easy, medium and hard. */
static const pj_spawn_rule_t pj_bug_rules[3] = {
    {1u, 6u, 1u, 1u}, {2u, 12u, 1u, 2u}, {3u, 20u, 1u, 3u}};
static const pj_spawn_rule_t pj_arrow_rules[3] = {
    {1u, 3u, 1u, 1u}, {1u, 6u, 1u, 2u}, {2u, 10u, 2u, 3u}};
static const uint8_t pj_stomp_points[3] = {10u, 20u, 30u};
static const uint16_t pj_time_limit_ticks[3] = {60u, 120u, 180u};
static const char *const pj_difficulty_names[3] = {"EASY", "MEDIUM", "HARD"};
static const char *const pj_time_names[3] = {"30s", "60s", "90s"};

static const char *const pj_menu_names[PJ_MENU_ITEMS] = {"PANDA GAME", "SETTING", "CHARTS", "EXIT"};
static const uint8_t *const pj_menu_icons[PJ_MENU_ITEMS] = {
    panda_jump_menu_play, panda_jump_menu_setting, panda_jump_menu_chart, panda_jump_menu_exit};
static const uint8_t pj_menu_icon_w[PJ_MENU_ITEMS] = {15u, 16u, 17u, 16u};
static const uint8_t pj_menu_icon_h[PJ_MENU_ITEMS] = {15u, 16u, 16u, 16u};
static const uint8_t pj_menu_box_x[PJ_MENU_ITEMS] = {3u, 34u, 65u, 96u};

static const Tone_TypeDef pj_tones_click[] = {{2000u, 2u}, {0u, 0u}};
static const Tone_TypeDef pj_tones_bang[] = {{3000u, 3u}, {4500u, 6u}, {0u, 0u}};
static const Tone_TypeDef pj_tones_lets_go[] = {{262u, 10u}, {330u, 10u}, {392u, 10u},
                                                {349u, 10u}, {330u, 10u}, {392u, 10u},
                                                {44u, 10u},  {0u, 40u},   {0u, 0u}};
/* Victory tune (Jingle Bells). */
static const Tone_TypeDef pj_tones_victory[] = {
    {2637u, 9u}, {0u, 9u}, {2637u, 9u}, {0u, 9u},  {2637u, 9u}, {0u, 18u}, {2637u, 9u}, {0u, 9u},
    {2637u, 9u}, {0u, 9u}, {2637u, 9u}, {0u, 18u}, {2637u, 9u}, {0u, 9u},  {3136u, 9u}, {0u, 9u},
    {2093u, 9u}, {0u, 9u}, {2349u, 9u}, {0u, 9u},  {2637u, 9u}, {0u, 24u}, {2794u, 9u}, {0u, 9u},
    {2794u, 9u}, {0u, 9u}, {2794u, 9u}, {0u, 9u},  {2794u, 9u}, {0u, 9u},  {2794u, 9u}, {0u, 9u},
    {2637u, 9u}, {0u, 9u}, {2637u, 9u}, {0u, 9u},  {2637u, 9u}, {0u, 9u},  {2637u, 9u}, {0u, 9u},
    {2637u, 9u}, {0u, 9u}, {2349u, 9u}, {0u, 9u},  {2349u, 9u}, {0u, 9u},  {2637u, 9u}, {0u, 9u},
    {2349u, 9u}, {0u, 9u}, {3136u, 9u}, {0u, 0u}};

/*==================================================================================================
*                                         LOCAL FUNCTIONS
==================================================================================================*/
static uint32_t pj_random(panda_jump_game_t *game) {
    uint32_t x = game->random_state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->random_state = x;
    return x;
}

static uint8_t pj_random_below(panda_jump_game_t *game, uint8_t limit) {
    return (uint8_t)(pj_random(game) % limit);
}

static void pj_play(panda_jump_game_t *game, const Tone_TypeDef *tones) {
    if (game->record.sound != 0u) {
        audio_play_sequence(&game->audio, tones);
    }
}

static void pj_record_read(panda_jump_game_t *game) {
    eeprom_read(PJ_EEPROM_ADDR, (uint8_t *)&game->record, sizeof(game->record));
    if ((game->record.magic != PJ_EEPROM_MAGIC) || (game->record.difficulty > 2u) ||
        (game->record.sound > 1u) || (game->record.time_limit > 2u)) {
        memset(&game->record, 0, sizeof(game->record));
        game->record.magic = PJ_EEPROM_MAGIC;
        game->record.difficulty = 1u;
        game->record.sound = 1u;
        game->record.time_limit = 1u;
    }
}

static void pj_record_write(panda_jump_game_t *game) {
    eeprom_write(PJ_EEPROM_ADDR, (uint8_t *)&game->record, sizeof(game->record));
}

static void pj_save_score(panda_jump_game_t *game) {
    uint32_t *best = game->record.best;
    const uint32_t score = game->score;

    if (score <= best[2]) {
        return;
    }
    if (score > best[0]) {
        best[2] = best[1];
        best[1] = best[0];
        best[0] = score;
    } else if (score > best[1]) {
        best[2] = best[1];
        best[1] = score;
    } else {
        best[2] = score;
    }
    pj_record_write(game);
}

static int16_t pj_panda_x(const panda_jump_game_t *game) {
    const int16_t bamboo = pj_bamboo_x[game->lane];

    return (game->side == 0u) ? (int16_t)(bamboo - 12) : (int16_t)(bamboo + 4);
}

static bool pj_touches_panda(const panda_jump_game_t *game, int16_t x, int16_t y) {
    const int16_t px = pj_panda_x(game);
    const int16_t py = game->panda_y;

    return (px < x + PJ_THREAT_SIZE) && (px + PJ_PANDA_SIZE > x) && (py < y + PJ_THREAT_SIZE) &&
           (py + PJ_PANDA_SIZE > y);
}

/*-------------------- Play --------------------*/
static void pj_spawn_bug(panda_jump_bug_t *bug, int16_t x, int16_t y, int8_t speed, bool down,
                         bool right) {
    bug->x = x;
    bug->y = y;
    bug->speed = speed;
    bug->down = down;
    bug->right = right;
    bug->active = true;
    bug->explosion_ticks = 0u;
}

static void pj_start_play(panda_jump_game_t *game) {
    memset(game->bugs, 0, sizeof(game->bugs));
    memset(game->arrows, 0, sizeof(game->arrows));
    /* The first bug always crawls down the left face of the middle bamboo. */
    pj_spawn_bug(&game->bugs[0], (int16_t)(pj_bamboo_x[1] - 8), 0, 1, true, false);
    game->lane = 1u;
    game->side = 0u;
    game->panda_y = PJ_PANDA_Y;
    game->score = 0u;
    game->survival_ticks = 0u;
    game->tick_count = 0u;
    game->tick_ms = 0u;
    game->mode_held_ms = 0u;
    game->screen = PANDA_JUMP_SCREEN_PLAY;
    pj_play(game, pj_tones_lets_go);
}

static void pj_update_bugs(panda_jump_game_t *game) {
    const pj_spawn_rule_t *rule = &pj_bug_rules[game->record.difficulty];
    uint8_t active = 0u;
    uint8_t i;

    for (i = 0u; i < PANDA_JUMP_MAX_BUGS; ++i) {
        panda_jump_bug_t *bug = &game->bugs[i];

        if (!bug->active) {
            continue;
        }
        if (bug->explosion_ticks > 0u) {
            bug->explosion_ticks--;
            if (bug->explosion_ticks == 0u) {
                bug->active = false;
            }
        } else if (bug->down) {
            bug->y = (int16_t)(bug->y + bug->speed);
            if (bug->y > PJ_LCD_H) {
                bug->active = false;
            }
        } else {
            bug->y = (int16_t)(bug->y - bug->speed);
            if (bug->y < -8) {
                bug->active = false;
            }
        }
    }
    for (i = 0u; i < PANDA_JUMP_MAX_BUGS; ++i) {
        active = (uint8_t)(active + (game->bugs[i].active ? 1u : 0u));
    }
    if ((active >= rule->max_count) || (pj_random_below(game, 100u) >= rule->spawn_percent)) {
        return;
    }
    for (i = 0u; i < PANDA_JUMP_MAX_BUGS; ++i) {
        if (!game->bugs[i].active) {
            const bool down = (pj_random_below(game, 2u) == 0u);
            const uint8_t lane = pj_random_below(game, 3u);
            const bool right = (pj_random_below(game, 2u) == 0u);
            const int8_t speed =
                (int8_t)(rule->speed_min +
                         pj_random_below(game, (uint8_t)(rule->speed_max - rule->speed_min + 1u)));

            pj_spawn_bug(&game->bugs[i],
                         (int16_t)(right ? (pj_bamboo_x[lane] + 8) : (pj_bamboo_x[lane] - 8)),
                         down ? -8 : PJ_LCD_H, speed, down, right);
            return;
        }
    }
}

static void pj_update_arrows(panda_jump_game_t *game) {
    const pj_spawn_rule_t *rule = &pj_arrow_rules[game->record.difficulty];
    uint8_t active = 0u;
    uint8_t i;

    for (i = 0u; i < PANDA_JUMP_MAX_ARROWS; ++i) {
        panda_jump_arrow_t *arrow = &game->arrows[i];

        if (arrow->active) {
            arrow->x = (int16_t)(arrow->x + arrow->speed);
            if (arrow->x > PJ_ARROW_END_X) {
                arrow->active = false;
            }
        }
    }
    for (i = 0u; i < PANDA_JUMP_MAX_ARROWS; ++i) {
        active = (uint8_t)(active + (game->arrows[i].active ? 1u : 0u));
    }
    if ((active >= rule->max_count) || (pj_random_below(game, 100u) >= rule->spawn_percent)) {
        return;
    }
    for (i = 0u; i < PANDA_JUMP_MAX_ARROWS; ++i) {
        panda_jump_arrow_t *arrow = &game->arrows[i];

        if (!arrow->active) {
            arrow->speed =
                (int8_t)(rule->speed_min +
                         pj_random_below(game, (uint8_t)(rule->speed_max - rule->speed_min + 1u)));
            arrow->x = 0;
            arrow->y = pj_random_below(game, PJ_LCD_H);
            arrow->active = true;
            return;
        }
    }
}

static void pj_end(panda_jump_game_t *game, bool victory) {
    pj_save_score(game);
    if (victory) {
        pj_play(game, pj_tones_victory);
        game->screen = PANDA_JUMP_SCREEN_VICTORY;
    } else {
        pj_play(game, pj_tones_bang);
        game->screen = PANDA_JUMP_SCREEN_GAME_OVER;
    }
}

static void pj_play_tick(panda_jump_game_t *game) {
    uint8_t i;

    game->tick_count++;
    pj_update_bugs(game);
    pj_update_arrows(game);

    if ((game->tick_count % PJ_TIME_TICKS) == 0u) {
        game->survival_ticks++;
        if (game->survival_ticks >= pj_time_limit_ticks[game->record.time_limit]) {
            pj_end(game, true);
            return;
        }
    }
    for (i = 0u; i < PANDA_JUMP_MAX_BUGS; ++i) {
        panda_jump_bug_t *bug = &game->bugs[i];

        if (!bug->active || (bug->explosion_ticks != 0u) ||
            !pj_touches_panda(game, bug->x, bug->y)) {
            continue;
        }
        if (game->panda_y < bug->y) {
            bug->explosion_ticks = 4u;
            pj_play(game, pj_tones_click);
            game->score += pj_stomp_points[game->record.difficulty];
        } else {
            pj_end(game, false);
            return;
        }
    }
    for (i = 0u; i < PANDA_JUMP_MAX_ARROWS; ++i) {
        if (game->arrows[i].active &&
            pj_touches_panda(game, game->arrows[i].x, game->arrows[i].y)) {
            pj_end(game, false);
            return;
        }
    }
}

static void pj_play_input(panda_jump_game_t *game, uint8_t input_state, uint8_t pressed,
                          uint8_t released, uint32_t elapsed_ms) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        if (game->side == 0u) {
            game->side = 1u;
        } else if (game->lane < 2u) {
            game->lane++;
            game->side = 0u;
        }
    }
    if ((pressed & GAME_INPUT_DOWN) != 0u) {
        if (game->side == 1u) {
            game->side = 0u;
        } else if (game->lane > 0u) {
            game->lane--;
            game->side = 1u;
        }
    }
    if ((input_state & GAME_INPUT_MODE) != 0u) {
        if (game->mode_held_ms < PJ_LONG_PRESS_MS) {
            game->mode_held_ms = (uint16_t)(game->mode_held_ms + elapsed_ms);
        }
    }
    if ((released & GAME_INPUT_MODE) != 0u) {
        if (game->mode_held_ms >= PJ_LONG_PRESS_MS) {
            game->panda_y = (game->panda_y >= PJ_PANDA_Y_MAX)
                                ? PJ_PANDA_Y_MAX
                                : (int16_t)(game->panda_y + PJ_PANDA_STEP);
        } else {
            game->panda_y = (game->panda_y <= 0) ? 0 : (int16_t)(game->panda_y - PJ_PANDA_STEP);
        }
        game->mode_held_ms = 0u;
    }
}

/*-------------------- Menus --------------------*/
static void pj_menu_input(panda_jump_game_t *game, uint8_t pressed) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        if (game->menu_index > 0u) {
            game->menu_index--;
        }
        pj_play(game, pj_tones_click);
    } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
        if (game->menu_index < PJ_MENU_ITEMS - 1u) {
            game->menu_index++;
        }
        pj_play(game, pj_tones_click);
    } else if ((pressed & GAME_INPUT_MODE) != 0u) {
        switch (game->menu_index) {
            case 0u:
                pj_start_play(game);
                break;
            case 1u:
                game->setting_index = 0u;
                game->screen = PANDA_JUMP_SCREEN_SETTING;
                break;
            case 2u:
                game->screen = PANDA_JUMP_SCREEN_CHART;
                break;
            default:
                game->return_to_menu = true;
                break;
        }
    }
}

static void pj_setting_input(panda_jump_game_t *game, uint8_t pressed) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        game->setting_index =
            (uint8_t)((game->setting_index + PJ_SETTING_ITEMS - 1u) % PJ_SETTING_ITEMS);
        pj_play(game, pj_tones_click);
    } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
        game->setting_index = (uint8_t)((game->setting_index + 1u) % PJ_SETTING_ITEMS);
        pj_play(game, pj_tones_click);
    } else if ((pressed & GAME_INPUT_MODE) != 0u) {
        switch (game->setting_index) {
            case 0u:
                game->record.difficulty = (uint8_t)((game->record.difficulty + 1u) % 3u);
                break;
            case 1u:
                game->record.sound ^= 1u;
                break;
            case 2u:
                game->record.time_limit = (uint8_t)((game->record.time_limit + 1u) % 3u);
                break;
            default:
                game->screen = PANDA_JUMP_SCREEN_MENU;
                break;
        }
        pj_play(game, pj_tones_click);
        if (game->setting_index < 3u) {
            pj_record_write(game);
        }
    }
}

/*-------------------- Draw --------------------*/
static void pj_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h) {
    gfx_draw_bitmap_rows(x, y, bitmap, w, h, true);
}

static void pj_pixel(int16_t x, int16_t y) {
    if ((x >= 0) && (x < PJ_LCD_W) && (y >= 0) && (y < PJ_LCD_H)) {
        gfx_draw_pixel((uint8_t)x, (uint8_t)y, true);
    }
}

static int16_t pj_number_offset(uint32_t value) {
    return (value >= 100u) ? 9 : ((value >= 10u) ? 6 : 3);
}

static void pj_sparkle(int16_t x, int16_t y) {
    pj_pixel(x, y);
    pj_pixel((int16_t)(x - 1), y);
    pj_pixel((int16_t)(x + 1), y);
    pj_pixel(x, (int16_t)(y - 1));
    pj_pixel(x, (int16_t)(y + 1));
}

static void pj_trophy(int16_t x, int16_t y) {
    gfx_draw_triangle((int16_t)(x + 2), y, (int16_t)(x + 18), y, (int16_t)(x + 10),
                      (int16_t)(y + 12), true);
    gfx_fill_triangle((int16_t)(x + 4), (int16_t)(y + 1), (int16_t)(x + 16), (int16_t)(y + 1),
                      (int16_t)(x + 10), (int16_t)(y + 10), true);
    gfx_draw_circle((int16_t)(x + 2), (int16_t)(y + 4), 3, true);
    gfx_draw_circle((int16_t)(x + 18), (int16_t)(y + 4), 3, true);
    gfx_fill_rect((uint8_t)(x + 9), (uint8_t)(y + 10), 3u, 6u, true);
    gfx_fill_rect((uint8_t)(x + 5), (uint8_t)(y + 16), 11u, 4u, true);
}

static void pj_score_star(int16_t x, int16_t y) {
    pj_pixel((int16_t)(x + 3), y);
    gfx_draw_line((int16_t)(x + 1), (int16_t)(y + 1), (int16_t)(x + 5), (int16_t)(y + 1), true);
    gfx_draw_line(x, (int16_t)(y + 2), (int16_t)(x + 6), (int16_t)(y + 2), true);
    gfx_draw_line((int16_t)(x + 2), (int16_t)(y + 3), (int16_t)(x + 4), (int16_t)(y + 3), true);
    pj_pixel((int16_t)(x + 1), (int16_t)(y + 4));
    pj_pixel((int16_t)(x + 5), (int16_t)(y + 4));
}

static void pj_clock(int16_t x, int16_t y) {
    gfx_draw_circle((int16_t)(x + 4), (int16_t)(y + 4), 4, true);
    gfx_draw_line((int16_t)(x + 4), (int16_t)(y + 4), (int16_t)(x + 4), (int16_t)(y + 2), true);
    gfx_draw_line((int16_t)(x + 4), (int16_t)(y + 4), (int16_t)(x + 6), (int16_t)(y + 4), true);
}

static void pj_draw_play(const panda_jump_game_t *game) {
    const uint32_t seconds =
        (game->survival_ticks >= pj_time_limit_ticks[game->record.time_limit])
            ? 0u
            : (uint32_t)(pj_time_limit_ticks[game->record.time_limit] - game->survival_ticks) / 2u;
    uint8_t i;

    pj_pixel((int16_t)(128 - (int16_t)((game->tick_count * 2u) % 138u)), 15);
    pj_pixel((int16_t)(128 - (int16_t)((game->tick_count * 3u) % 138u)), 35);
    pj_pixel((int16_t)(128 - (int16_t)(game->tick_count % 138u)), 48);

    for (i = 0u; i < 3u; ++i) {
        pj_bitmap(pj_bamboo_x[i], 0, panda_jump_bamboo, 8, 64);
    }
    gfx_draw_line(102, 0, 102, 63, true);
    gfx_draw_round_rect(104, 2, 22, 27, 3, true);
    pj_score_star(111, 5);
    gfx_draw_number_at((int16_t)(115 - pj_number_offset(game->score)), 16, (int32_t)game->score, 1u,
                       true);
    gfx_draw_round_rect(104, 33, 22, 28, 3, true);
    pj_clock(110, 36);
    gfx_draw_number_at((int16_t)(113 - pj_number_offset(seconds)), 48, (int32_t)seconds, 1u, true);
    gfx_draw_text_at((int16_t)(113 - pj_number_offset(seconds) +
                               6 * (seconds >= 100u ? 3 : (seconds >= 10u ? 2 : 1))),
                     48, "s", 1u, true);

    pj_bitmap(pj_panda_x(game), game->panda_y,
              (game->side == 0u) ? panda_jump_panda_left : panda_jump_panda_right, PJ_PANDA_SIZE,
              PJ_PANDA_SIZE);
    for (i = 0u; i < PANDA_JUMP_MAX_BUGS; ++i) {
        const panda_jump_bug_t *bug = &game->bugs[i];

        if (!bug->active) {
            continue;
        }
        if (bug->explosion_ticks > 0u) {
            pj_bitmap((int16_t)(bug->x - 4), (int16_t)(bug->y - 1), panda_jump_boom, 16, 10);
        } else if (bug->down) {
            pj_bitmap(bug->x, bug->y,
                      bug->right ? panda_jump_bug_right_down : panda_jump_bug_left_down, 8, 8);
        } else {
            pj_bitmap(bug->x, bug->y, bug->right ? panda_jump_bug_right_up : panda_jump_bug_left_up,
                      8, 10);
        }
    }
    for (i = 0u; i < PANDA_JUMP_MAX_ARROWS; ++i) {
        if (game->arrows[i].active) {
            pj_bitmap(game->arrows[i].x, game->arrows[i].y, panda_jump_arrow, 10, 5);
        }
    }
}

static void pj_draw_menu(const panda_jump_game_t *game) {
    const char *name = pj_menu_names[game->menu_index];
    uint8_t i;

    gfx_draw_text_at(34, 2, "PANDA JUMP", 1u, true);
    gfx_draw_line(0, 12, 127, 12, true);
    for (i = 0u; i < PJ_MENU_ITEMS; ++i) {
        const bool selected = (i == game->menu_index);
        const int16_t box_x = pj_menu_box_x[i];

        if (selected) {
            gfx_fill_round_rect(box_x, 15, 28, 28, 4, true);
        } else {
            gfx_draw_round_rect(box_x, 15, 28, 28, 4, true);
        }
        gfx_draw_bitmap_rows((int16_t)(box_x + 14 - pj_menu_icon_w[i] / 2),
                             (int16_t)(29 - pj_menu_icon_h[i] / 2), pj_menu_icons[i],
                             pj_menu_icon_w[i], pj_menu_icon_h[i], !selected);
    }
    gfx_draw_text_at((int16_t)(64 - (int16_t)strlen(name) * 3), 50, name, 1u, true);
}

static void pj_draw_setting_item(int16_t y, const char *label, const char *value, bool selected) {
    gfx_draw_text_at(15, y, label, 1u, true);
    if (value != NULL) {
        gfx_draw_text_at((int16_t)(15 + (int16_t)strlen(label) * 6), y, value, 1u, true);
    }
    if (selected) {
        gfx_draw_text_at(5, y, ">", 1u, true);
    }
}

static void pj_draw_setting(const panda_jump_game_t *game) {
    gfx_draw_text_at(15, 2, "--- SETTINGS ---", 1u, true);
    pj_draw_setting_item(16, "DIFFICULTY: ", pj_difficulty_names[game->record.difficulty],
                         game->setting_index == 0u);
    pj_draw_setting_item(27, "SOUND:      ", (game->record.sound != 0u) ? "ON" : "OFF",
                         game->setting_index == 1u);
    pj_draw_setting_item(38, "TIME LIMIT: ", pj_time_names[game->record.time_limit],
                         game->setting_index == 2u);
    pj_draw_setting_item(49, "BACK TO MENU", NULL, game->setting_index == 3u);
}

static void pj_draw_podium(int16_t x, int16_t y, int16_t h, const char *label, uint32_t score,
                           bool first) {
    const int16_t center = (int16_t)(x + 14);

    if (first) {
        gfx_fill_round_rect(x, y, 28, h, 2, true);
    } else {
        gfx_draw_round_rect(x, y, 28, h, 2, true);
    }
    gfx_draw_text_at((int16_t)(center - 8), (int16_t)(y + (h - 7) / 2), label, 1u, !first);
    gfx_draw_number_at((int16_t)(center - pj_number_offset(score)), (int16_t)(y - 10),
                       (int32_t)score, 1u, true);
}

static void pj_draw_chart(const panda_jump_game_t *game) {
    gfx_draw_round_rect(0, 0, 128, 64, 3, true);
    pj_bitmap(4, 3, panda_jump_menu_play, 15, 15);
    pj_bitmap(107, 2, panda_jump_menu_chart, 17, 16);
    gfx_draw_text_at(31, 7, "LEADERBOARD", 1u, true);
    gfx_draw_line(3, 19, 124, 19, true);
    pj_draw_podium(14, 48, 13, "2nd", game->record.best[1], false);
    pj_draw_podium(86, 52, 9, "3rd", game->record.best[2], false);
    pj_draw_podium(50, 42, 19, "1st", game->record.best[0], true);
    /* Crown above first place. */
    gfx_draw_line(59, 28, 69, 28, true);
    gfx_draw_line(59, 25, 59, 28, true);
    gfx_draw_line(69, 25, 69, 28, true);
    gfx_draw_line(59, 25, 61, 27, true);
    gfx_draw_line(61, 27, 64, 24, true);
    gfx_draw_line(64, 24, 67, 27, true);
    gfx_draw_line(67, 27, 69, 25, true);
    pj_pixel(59, 24);
    pj_pixel(64, 23);
    pj_pixel(69, 24);
    pj_sparkle(42, 25);
    pj_sparkle(85, 25);
}

static void pj_draw_end(const panda_jump_game_t *game, bool victory) {
    gfx_draw_round_rect(2, 4, 124, 56, 4, true);
    gfx_fill_rect(4u, 6u, 120u, 11u, true);
    gfx_draw_text_at(victory ? 40 : 37, 8, victory ? "VICTORY!" : "GAME OVER", 1u, false);
    gfx_draw_line(victory ? 52 : 64, 20, victory ? 52 : 64, 41, true);
    if (victory) {
        pj_trophy(16, 23);
        pj_sparkle(10, 28);
        pj_sparkle(40, 28);
        gfx_draw_text_at(58, 22, "YOU WIN!", 1u, true);
        gfx_draw_text_at(58, 33, "Score: ", 1u, true);
        gfx_draw_number_at(100, 33, (int32_t)game->score, 1u, true);
    } else {
        const uint32_t seconds = game->survival_ticks / 2u;
        const int16_t score_x = (game->score < 10u) ? 24 : ((game->score < 100u) ? 21 : 18);
        const int16_t time_x = (seconds < 10u) ? 83 : ((seconds < 100u) ? 80 : 77);
        int16_t digits = (seconds >= 100u) ? 3 : ((seconds >= 10u) ? 2 : 1);

        pj_score_star(score_x, 24);
        gfx_draw_number_at((int16_t)(score_x + 11), 23, (int32_t)game->score, 1u, true);
        pj_clock(time_x, 23);
        gfx_draw_number_at((int16_t)(time_x + 12), 23, (int32_t)seconds, 1u, true);
        gfx_draw_text_at((int16_t)(time_x + 12 + digits * 6), 23, "s", 1u, true);
    }
    gfx_draw_line(2, 45, 125, 45, true);
    gfx_draw_text_at(7, 49, victory ? "UP:Play  MODE:Exit" : "UP:Retry  MODE:Exit", 1u, true);
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void panda_jump_game_init(void *context, uint32_t seed) {
    panda_jump_game_t *game = (panda_jump_game_t *)context;

    if (game == NULL) {
        return;
    }
    memset(game, 0, sizeof(*game));
    audio_player_init(&game->audio);
    game->random_state = (seed == 0u) ? 0x70616E64u : seed;
    pj_record_read(game);
    game->screen = PANDA_JUMP_SCREEN_MENU;
}

void panda_jump_game_deinit(void *context) {
    panda_jump_game_t *game = (panda_jump_game_t *)context;

    if (game != NULL) {
        audio_stop(&game->audio);
    }
}

void panda_jump_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms) {
    panda_jump_game_t *game = (panda_jump_game_t *)context;
    uint8_t pressed;
    uint8_t released;

    if (game == NULL) {
        return;
    }
    pressed = (uint8_t)(input_state & ~game->input_previous);
    released = (uint8_t)(game->input_previous & ~input_state);
    game->input_previous = input_state;
    audio_update(&game->audio, elapsed_ms);
    game->random_state ^= elapsed_ms;

    switch (game->screen) {
        case PANDA_JUMP_SCREEN_MENU:
            pj_menu_input(game, pressed);
            break;
        case PANDA_JUMP_SCREEN_SETTING:
            pj_setting_input(game, pressed);
            break;
        case PANDA_JUMP_SCREEN_CHART:
            if (pressed != 0u) {
                game->screen = PANDA_JUMP_SCREEN_MENU;
            }
            break;
        case PANDA_JUMP_SCREEN_VICTORY:
        case PANDA_JUMP_SCREEN_GAME_OVER:
            if ((pressed & GAME_INPUT_UP) != 0u) {
                pj_start_play(game);
            } else if ((pressed & GAME_INPUT_MODE) != 0u) {
                game->screen = PANDA_JUMP_SCREEN_MENU;
            }
            break;
        case PANDA_JUMP_SCREEN_PLAY:
        default:
            pj_play_input(game, input_state, pressed, released, elapsed_ms);
            game->tick_ms = (uint16_t)(game->tick_ms + elapsed_ms);
            while ((game->screen == PANDA_JUMP_SCREEN_PLAY) && (game->tick_ms >= PJ_TICK_MS)) {
                game->tick_ms = (uint16_t)(game->tick_ms - PJ_TICK_MS);
                pj_play_tick(game);
            }
            break;
    }
}

void panda_jump_game_draw(const void *context) {
    const panda_jump_game_t *game = (const panda_jump_game_t *)context;

    gfx_clear();
    if (game == NULL) {
        return;
    }
    switch (game->screen) {
        case PANDA_JUMP_SCREEN_MENU:
            pj_draw_menu(game);
            break;
        case PANDA_JUMP_SCREEN_SETTING:
            pj_draw_setting(game);
            break;
        case PANDA_JUMP_SCREEN_CHART:
            pj_draw_chart(game);
            break;
        case PANDA_JUMP_SCREEN_VICTORY:
            pj_draw_end(game, true);
            break;
        case PANDA_JUMP_SCREEN_GAME_OVER:
            pj_draw_end(game, false);
            break;
        case PANDA_JUMP_SCREEN_PLAY:
        default:
            pj_draw_play(game);
            break;
    }
}

bool panda_jump_game_wants_menu(const void *context) {
    const panda_jump_game_t *game = (const panda_jump_game_t *)context;

    return (game != NULL) && game->return_to_menu;
}
