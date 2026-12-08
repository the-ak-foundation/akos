/**
 ******************************************************************************
 * @file    in_the_depth_game.c
 * @brief   In The Depth game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

/*
 * Port of In The Depth (https://github.com/KimThanhNguyen1409/In_The_Depth_Game, MIT, Copyright (c)
 * 2022 AK Foundation). The original runs the sub, bombs, spikes, coins, gifts, explosions and the
 * score border as separate AK tasks; here they run in the same order on one 100 ms tick. Changes
 * from the original:
 * - the top three scores only take a new score that beats one of them;
 * - a nuke only blows up bombs and spikes that are on screen;
 * - the sinking tune plays once instead of on every frame;
 * - sound is on by default, the welcome screen is left out, and Exit returns to the Game Hub.
 * Settings and the top three scores are kept in EEPROM.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "in_the_depth_game.h"

#include <stddef.h>
#include <string.h>

#include "eeprom.h"
#include "game_input.h"
#include "graphics.h"
#include "in_the_depth_bitmap.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define ITD_LCD_W (128)
#define ITD_LCD_H (64)

#define ITD_TICK_MS (100u)
#define ITD_ANIM_MS (50u)
#define ITD_SINK_MS (3000u)

/* Sub */
#define ITD_SUB_X          (16)
#define ITD_SUB_Y          (32)
#define ITD_SUB_W          (28)
#define ITD_SUB_H          (16)
#define ITD_SUB_STEP       (4)
#define ITD_SUB_Y_MIN      (15)
#define ITD_SUB_Y_MAX      (42)
#define ITD_SUB_HIT_LEFT   (11)
#define ITD_SUB_HIT_RIGHT  (17)
#define ITD_SUB_HIT_TOP    (3)
#define ITD_SUB_HIT_BOTTOM (11)
#define ITD_HEART_MAX      (3u)
#define ITD_SHIELD_MAX     (3u)
#define ITD_INVINCIBLE     (60u)

/* Bombs */
#define ITD_BOMB_W        (20)
#define ITD_BOMB_H        (8)
#define ITD_BOMB_MIN      (3u)
#define ITD_BOMB_STEP     (3)
#define ITD_BOMB_SPAWN_X  (128)
#define ITD_BOMB_SPAWN_DX (8u)
#define ITD_BOMB_SPAWN_Y  (15)
#define ITD_BOMB_SPAWN_DY (28u)
#define ITD_SPAWN_OFFSET  (2)
#define ITD_DESPAWN_X     (10)

/* Spikes */
#define ITD_SPIKE_W       (16)
#define ITD_SPIKE_SHORT_H (16)
#define ITD_SPIKE_TALL_H  (32)
#define ITD_SPIKE_TALL    (2u)
#define ITD_SPIKE_SHORT   (3u)
#define ITD_SPIKE_SHORT_X (190)
#define ITD_SPIKE_SHORT_Y (42)
#define ITD_SPIKE_TALL_X  (210)
#define ITD_SPIKE_TALL_Y  (30)
#define ITD_SPIKE_STEP    (2)

/* Coins and gifts */
#define ITD_COIN_W       (16)
#define ITD_COIN_H       (12)
#define ITD_COIN_MIN     (4u)
#define ITD_COIN_SPAWN_X (210)
#define ITD_GIFT_W       (8)
#define ITD_GIFT_H       (8)
#define ITD_GIFT_MIN     (1u)
#define ITD_GIFT_SPAWN_X (230)
#define ITD_PICKUP_DX    (20u)
#define ITD_PICKUP_Y     (20)
#define ITD_PICKUP_DY    (22u)
#define ITD_PICKUP_STEP  (2)
#define ITD_COIN_POINTS  (10u)
#define ITD_BUFF_TICKS   (20u)

/* Explosions */
#define ITD_BOOM_SIZE   (16)
#define ITD_BOOM_FRAMES (5u)

enum {
    ITD_BUFF_HEART = 0,
    ITD_BUFF_SHIELD,
    ITD_BUFF_COIN,
    ITD_BUFF_NUKE,
    ITD_BUFF_COUNT,
};

enum {
    ITD_MOVE_NONE = 0,
    ITD_MOVE_UP,
    ITD_MOVE_DOWN,
};

enum {
    ITD_MENU_DIVE = 0,
    ITD_MENU_SETTING,
    ITD_MENU_RANK,
    ITD_MENU_EXIT,
    ITD_MENU_COUNT,
};

enum {
    ITD_SETTING_MODE = 0,
    ITD_SETTING_SPEED,
    ITD_SETTING_SOUND,
    ITD_SETTING_EXIT,
    ITD_SETTING_COUNT,
};

/* EEPROM: after Pig Fury (0x0540). */
#define ITD_EEPROM_ADDR  (0x0580u)
#define ITD_EEPROM_MAGIC (0x69746467u)

/*==================================================================================================
*                                         LOCAL CONSTANTS
==================================================================================================*/
static const uint8_t itd_bonus_speed[3] = {0u, 4u, 7u};

static const uint8_t *const itd_bomb_frames[4] = {in_the_depth_bomb_1, in_the_depth_bomb_2,
                                                  in_the_depth_bomb_3, in_the_depth_bomb_4};
static const uint8_t *const itd_boom_frames[ITD_BOOM_FRAMES] = {
    in_the_depth_boom_1, in_the_depth_boom_2, in_the_depth_boom_3, in_the_depth_boom_4,
    in_the_depth_boom_5};
static const uint8_t *const itd_buff_icons[ITD_BUFF_COUNT] = {
    in_the_depth_buff_heart, in_the_depth_buff_shield, in_the_depth_buff_coin,
    in_the_depth_buff_nuke};
static const uint8_t *const itd_seagrass[6] = {in_the_depth_seagrass_1, in_the_depth_seagrass_2,
                                               in_the_depth_seagrass_3, in_the_depth_seagrass_4,
                                               in_the_depth_seagrass_5, in_the_depth_seagrass_6};

static const char *const itd_menu_titles[ITD_MENU_COUNT] = {"DIVE", "SETTING", "RANK", "EXIT"};
static const uint8_t itd_menu_title_x[ITD_MENU_COUNT] = {52u, 42u, 52u, 52u};
static const uint8_t itd_menu_cx[ITD_MENU_COUNT] = {15u, 47u, 79u, 111u};
static const uint8_t *const itd_menu_icons[ITD_MENU_COUNT] = {
    in_the_depth_sub, in_the_depth_menu_setting, in_the_depth_menu_rank, in_the_depth_menu_exit};
static const uint8_t itd_menu_icon_w[ITD_MENU_COUNT] = {28u, 24u, 20u, 20u};
static const uint8_t itd_menu_icon_h[ITD_MENU_COUNT] = {16u, 24u, 22u, 22u};
static const int8_t itd_menu_icon_dx[ITD_MENU_COUNT] = {0, 0, 0, 2};
static const int8_t itd_menu_icon_dy[ITD_MENU_COUNT] = {-1, -2, 0, 1};

static const char *const itd_setting_titles[ITD_SETTING_COUNT] = {"MODE", "SPEED", "SOUND", "EXIT"};
static const uint8_t itd_setting_y[ITD_SETTING_COUNT] = {15u, 29u, 43u, 55u};

static const Tone_TypeDef itd_tones_click[] = {{2000u, 2u}, {0u, 0u}};
static const Tone_TypeDef itd_tones_bang[] = {{3000u, 3u}, {4500u, 6u}, {0u, 0u}};
static const Tone_TypeDef itd_tones_lets_go[] = {{262u, 10u}, {330u, 10u}, {392u, 10u},
                                                 {349u, 10u}, {330u, 10u}, {392u, 10u},
                                                 {44u, 10u},  {0u, 40u},   {0u, 0u}};
static const Tone_TypeDef itd_tones_goodbye[] = {
    {1047u, 15u}, {784u, 15u}, {659u, 18u}, {523u, 35u}, {0u, 0u}};
static const Tone_TypeDef itd_tones_coin[] = {{2200u, 3u}, {3200u, 5u}, {0u, 0u}};
static const Tone_TypeDef itd_tones_shield[] = {{1200u, 2u}, {1800u, 2u}, {2600u, 4u}, {0u, 0u}};
static const Tone_TypeDef itd_tones_heart[] = {{1800u, 3u}, {2400u, 3u}, {3000u, 5u}, {0u, 0u}};
static const Tone_TypeDef itd_tones_nuke[] = {
    {800u, 2u}, {1600u, 2u}, {3000u, 2u}, {4500u, 6u}, {0u, 0u}};
static const Tone_TypeDef itd_tones_bonus[] = {{2600u, 2u}, {3400u, 2u}, {4300u, 4u}, {0u, 0u}};
static const Tone_TypeDef itd_tones_game_over[] = {{2200u, 6u},  {1800u, 6u}, {1400u, 8u},
                                                   {1000u, 10u}, {700u, 12u}, {0u, 0u}};
static const Tone_TypeDef *const itd_buff_tones[ITD_BUFF_COUNT] = {
    itd_tones_heart, itd_tones_shield, itd_tones_bonus, itd_tones_nuke};

/*==================================================================================================
*                                         LOCAL FUNCTIONS
==================================================================================================*/
static uint32_t itd_random(in_the_depth_game_t *game) {
    uint32_t x = game->random_state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->random_state = x;
    return x;
}

static uint8_t itd_random_below(in_the_depth_game_t *game, uint8_t limit) {
    return (uint8_t)(itd_random(game) % limit);
}

static void itd_play(in_the_depth_game_t *game, const Tone_TypeDef *tones) {
    if (game->record.sound != 0u) {
        audio_play_sequence(&game->audio, tones);
    }
}

static void itd_record_read(in_the_depth_game_t *game) {
    eeprom_read(ITD_EEPROM_ADDR, (uint8_t *)&game->record, sizeof(game->record));
    if ((game->record.magic != ITD_EEPROM_MAGIC) || (game->record.mode > 2u) ||
        (game->record.speed > 2u) || (game->record.sound > 1u)) {
        memset(&game->record, 0, sizeof(game->record));
        game->record.magic = ITD_EEPROM_MAGIC;
        game->record.sound = 1u;
    }
}

static void itd_record_write(in_the_depth_game_t *game) {
    eeprom_write(ITD_EEPROM_ADDR, (uint8_t *)&game->record, sizeof(game->record));
}

static bool itd_overlap(int16_t ax, int16_t ay, int16_t aw, int16_t ah, int16_t bx, int16_t by,
                        int16_t bw, int16_t bh) {
    return (ax + aw > bx) && (ax < bx + bw) && (ay + ah > by) && (ay < by + bh);
}

static bool itd_hits_sub(const in_the_depth_game_t *game, const in_the_depth_item_t *item,
                         int16_t w, int16_t h) {
    return (item->x + w > ITD_SUB_X + ITD_SUB_HIT_LEFT) &&
           (item->x < ITD_SUB_X + ITD_SUB_HIT_RIGHT) &&
           (item->y + h > game->sub_y + ITD_SUB_HIT_TOP) &&
           (item->y < game->sub_y + ITD_SUB_HIT_BOTTOM);
}

static int16_t itd_spike_h(const in_the_depth_item_t *spike) {
    return (spike->kind == ITD_SPIKE_TALL) ? ITD_SPIKE_TALL_H : ITD_SPIKE_SHORT_H;
}

/* Move a row of objects left and hide the ones that reach the left edge. */
static void itd_scroll(in_the_depth_item_t *items, uint8_t count, int16_t step) {
    uint8_t i;

    for (i = 0u; i < count; ++i) {
        if (!items[i].visible) {
            continue;
        }
        if (items[i].x <= ITD_DESPAWN_X + step) {
            items[i].visible = false;
            items[i].x = 0;
        } else {
            items[i].x = (int16_t)(items[i].x - step);
        }
    }
}

/*-------------------- Play --------------------*/
static void itd_boom_spawn(in_the_depth_game_t *game, int16_t x, int16_t y) {
    uint8_t i;

    for (i = 0u; i < IN_THE_DEPTH_BOOM_COUNT; ++i) {
        in_the_depth_item_t *boom = &game->booms[i];

        if (boom->visible) {
            continue;
        }
        boom->visible = true;
        boom->x = (int16_t)(x + 5);
        boom->y = (uint8_t)((y >= 2) ? (y - 2) : 0);
        boom->kind = 1u;
        return;
    }
}

static void itd_start_play(in_the_depth_game_t *game) {
    memset(game->bombs, 0, sizeof(game->bombs));
    memset(game->spikes, 0, sizeof(game->spikes));
    memset(game->coins, 0, sizeof(game->coins));
    memset(game->gifts, 0, sizeof(game->gifts));
    memset(game->booms, 0, sizeof(game->booms));
    game->bomb_limit = (uint8_t)(ITD_BOMB_MIN + itd_random_below(game, IN_THE_DEPTH_BOMB_COUNT -
                                                                           ITD_BOMB_MIN + 1u));
    game->coin_limit = (uint8_t)(ITD_COIN_MIN + itd_random_below(game, IN_THE_DEPTH_COIN_COUNT -
                                                                           ITD_COIN_MIN + 1u));
    game->gift_limit = (uint8_t)(ITD_GIFT_MIN + itd_random_below(game, IN_THE_DEPTH_GIFT_COUNT -
                                                                           ITD_GIFT_MIN + 1u));
    game->bomb_cooldown = 0u;
    game->coin_cooldown = 0u;
    game->gift_cooldown = 0u;
    game->bonus_speed = itd_bonus_speed[game->record.speed];
    game->damage = (uint8_t)(game->record.mode + 1u);
    game->sub_y = ITD_SUB_Y;
    game->sub_visible = true;
    game->hearts = ITD_HEART_MAX;
    game->shield = 0u;
    game->invincible = 0u;
    game->coins_taken = 0u;
    game->play_ticks = 0u;
    game->buff_ticks = 0u;
    game->move_dir = ITD_MOVE_NONE;
    game->tick_ms = 0u;
    game->screen = IN_THE_DEPTH_SCREEN_PLAY;
}

static bool itd_spawn_blocked(const in_the_depth_game_t *game, int16_t x, int16_t y, int16_t w,
                              int16_t h) {
    uint8_t i;

    for (i = 0u; i < IN_THE_DEPTH_GIFT_COUNT; ++i) {
        if (game->gifts[i].visible &&
            itd_overlap(x, y, w, h, game->gifts[i].x, game->gifts[i].y, ITD_GIFT_W, ITD_GIFT_H)) {
            return true;
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_COIN_COUNT; ++i) {
        if (game->coins[i].visible &&
            itd_overlap(x, y, w, h, game->coins[i].x, game->coins[i].y, ITD_COIN_W, ITD_COIN_H)) {
            return true;
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_SPIKE_COUNT; ++i) {
        if (game->spikes[i].visible && itd_overlap(x, y, w, h, game->spikes[i].x, game->spikes[i].y,
                                                   ITD_SPIKE_W, itd_spike_h(&game->spikes[i]))) {
            return true;
        }
    }
    return false;
}

/* Coins and gifts: place the first free one at a spot that is clear of other pickups and spikes. */
static void itd_spawn_pickup(in_the_depth_game_t *game, in_the_depth_item_t *items, uint8_t limit,
                             uint8_t *cooldown, int16_t spawn_x, int16_t w, int16_t h,
                             bool is_gift) {
    uint8_t i;

    if (*cooldown > 0u) {
        (*cooldown)--;
        return;
    }
    for (i = 0u; i < limit; ++i) {
        int16_t x;
        int16_t y;
        bool blocked;
        uint8_t attempts = 0u;

        if (items[i].visible) {
            continue;
        }
        do {
            x = (int16_t)(spawn_x + itd_random_below(game, ITD_PICKUP_DX) + ITD_SPAWN_OFFSET);
            y = (int16_t)(ITD_PICKUP_Y + itd_random_below(game, ITD_PICKUP_DY) + ITD_SPAWN_OFFSET);
            blocked = itd_spawn_blocked(game, x, y, w, h);
            attempts++;
        } while (blocked && (attempts < 5u));
        if (blocked) {
            *cooldown = 2u;
        } else {
            items[i].x = x;
            items[i].y = (uint8_t)y;
            items[i].visible = true;
            if (is_gift) {
                items[i].kind = itd_random_below(game, ITD_BUFF_COUNT);
            }
            *cooldown = (uint8_t)(8u + itd_random_below(game, 8u));
        }
        return;
    }
}

static void itd_spawn_bombs(in_the_depth_game_t *game) {
    uint8_t i;

    if (game->bomb_cooldown > 0u) {
        game->bomb_cooldown--;
    } else {
        for (i = 0u; i < game->bomb_limit; ++i) {
            in_the_depth_item_t *bomb = &game->bombs[i];

            if (bomb->visible) {
                continue;
            }
            bomb->x = (int16_t)(ITD_BOMB_SPAWN_X + itd_random_below(game, ITD_BOMB_SPAWN_DX) +
                                ITD_SPAWN_OFFSET);
            bomb->y = (uint8_t)(ITD_BOMB_SPAWN_Y + itd_random_below(game, ITD_BOMB_SPAWN_DY) +
                                ITD_SPAWN_OFFSET);
            bomb->visible = true;
            game->bomb_cooldown = (uint8_t)(8u + itd_random_below(game, 8u));
            break;
        }
    }
    itd_scroll(game->bombs, IN_THE_DEPTH_BOMB_COUNT, (int16_t)(ITD_BOMB_STEP + game->bonus_speed));
    for (i = 0u; i < IN_THE_DEPTH_BOMB_COUNT; ++i) {
        if (game->bombs[i].visible) {
            game->bombs[i].kind = (uint8_t)((game->bombs[i].kind + 1u) % 4u);
        }
    }
}

static void itd_spawn_spikes(in_the_depth_game_t *game) {
    uint8_t i;

    for (i = 0u; i < IN_THE_DEPTH_SPIKE_COUNT; ++i) {
        in_the_depth_item_t *spike = &game->spikes[i];

        if (spike->visible) {
            continue;
        }
        if (itd_random_below(game, 2u) != 0u) {
            spike->kind = ITD_SPIKE_SHORT;
            spike->x = ITD_SPIKE_SHORT_X;
            spike->y = ITD_SPIKE_SHORT_Y;
        } else {
            spike->kind = ITD_SPIKE_TALL;
            spike->x = ITD_SPIKE_TALL_X;
            spike->y = ITD_SPIKE_TALL_Y;
        }
        spike->visible = true;
    }
    itd_scroll(game->spikes, IN_THE_DEPTH_SPIKE_COUNT, ITD_SPIKE_STEP);
}

static void itd_take_gifts(in_the_depth_game_t *game) {
    uint8_t i;
    uint8_t j;

    for (i = 0u; i < IN_THE_DEPTH_GIFT_COUNT; ++i) {
        in_the_depth_item_t *gift = &game->gifts[i];

        if (!gift->visible || !itd_hits_sub(game, gift, ITD_GIFT_W, ITD_GIFT_H)) {
            continue;
        }
        game->buff_last = gift->kind;
        game->buff_ticks = ITD_BUFF_TICKS;
        itd_play(game, itd_buff_tones[gift->kind]);
        switch (gift->kind) {
            case ITD_BUFF_HEART:
                if (game->hearts < ITD_HEART_MAX) {
                    game->hearts++;
                }
                break;
            case ITD_BUFF_SHIELD:
                if (game->shield < ITD_SHIELD_MAX) {
                    game->shield++;
                }
                break;
            case ITD_BUFF_COIN:
                game->coins_taken = (uint16_t)(game->coins_taken + 10u);
                break;
            case ITD_BUFF_NUKE:
            default:
                for (j = 0u; j < IN_THE_DEPTH_BOMB_COUNT; ++j) {
                    if (game->bombs[j].visible) {
                        itd_boom_spawn(game, game->bombs[j].x, game->bombs[j].y);
                    }
                }
                for (j = 0u; j < IN_THE_DEPTH_SPIKE_COUNT; ++j) {
                    if (game->spikes[j].visible && (game->spikes[j].x < ITD_LCD_W)) {
                        itd_boom_spawn(game, game->spikes[j].x, game->spikes[j].y);
                    }
                }
                memset(game->bombs, 0, sizeof(game->bombs));
                memset(game->spikes, 0, sizeof(game->spikes));
                break;
        }
        gift->visible = false;
        gift->x = 0;
    }
}

static void itd_hurt(in_the_depth_game_t *game) {
    uint8_t damage = game->damage;

    game->invincible = ITD_INVINCIBLE;
    itd_boom_spawn(game, ITD_SUB_X, game->sub_y);
    itd_play(game, itd_tones_bang);
    game->sub_visible = false;
    if (game->shield >= damage) {
        game->shield = (uint8_t)(game->shield - damage);
        return;
    }
    damage = (uint8_t)(damage - game->shield);
    game->shield = 0u;
    game->hearts = (game->hearts >= damage) ? (uint8_t)(game->hearts - damage) : 0u;
}

static void itd_update_sub(in_the_depth_game_t *game) {
    uint8_t i;

    if (game->invincible > 0u) {
        game->invincible--;
        if ((game->invincible % 2u) == 0u) {
            game->sub_visible = !game->sub_visible;
        }
    } else {
        game->sub_visible = true;
    }

    if (game->invincible == 0u) {
        for (i = 0u; i < IN_THE_DEPTH_BOMB_COUNT; ++i) {
            if (game->bombs[i].visible &&
                itd_hits_sub(game, &game->bombs[i], ITD_BOMB_W, ITD_BOMB_H)) {
                game->bombs[i].visible = false;
                itd_hurt(game);
                break;
            }
        }
    }
    if (game->invincible == 0u) {
        for (i = 0u; i < IN_THE_DEPTH_SPIKE_COUNT; ++i) {
            if (game->spikes[i].visible &&
                itd_hits_sub(game, &game->spikes[i], ITD_SPIKE_W, itd_spike_h(&game->spikes[i]))) {
                itd_hurt(game);
                break;
            }
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_COIN_COUNT; ++i) {
        if (game->coins[i].visible && itd_hits_sub(game, &game->coins[i], ITD_COIN_W, ITD_COIN_H)) {
            itd_play(game, itd_tones_coin);
            game->coins[i].visible = false;
            game->coins[i].x = 0;
            game->coins_taken++;
        }
    }
}

static void itd_play_tick(in_the_depth_game_t *game) {
    uint8_t i;

    game->grid_offset = (uint8_t)((game->grid_offset + 1u) % 8u);
    if (game->buff_ticks > 0u) {
        game->buff_ticks--;
    }
    if (game->move_dir == ITD_MOVE_DOWN) {
        game->sub_y =
            (game->sub_y < ITD_SUB_Y_MAX) ? (uint8_t)(game->sub_y + ITD_SUB_STEP) : ITD_SUB_Y_MAX;
    } else if (game->move_dir == ITD_MOVE_UP) {
        game->sub_y =
            (game->sub_y > ITD_SUB_Y_MIN) ? (uint8_t)(game->sub_y - ITD_SUB_STEP) : ITD_SUB_Y_MIN;
    }

    itd_spawn_bombs(game);
    itd_spawn_spikes(game);
    itd_spawn_pickup(game, game->coins, game->coin_limit, &game->coin_cooldown, ITD_COIN_SPAWN_X,
                     ITD_COIN_W, ITD_COIN_H, false);
    itd_scroll(game->coins, IN_THE_DEPTH_COIN_COUNT, ITD_PICKUP_STEP);
    itd_spawn_pickup(game, game->gifts, game->gift_limit, &game->gift_cooldown, ITD_GIFT_SPAWN_X,
                     ITD_GIFT_W, ITD_GIFT_H, true);
    itd_scroll(game->gifts, IN_THE_DEPTH_GIFT_COUNT, ITD_PICKUP_STEP);
    itd_take_gifts(game);

    for (i = 0u; i < IN_THE_DEPTH_BOOM_COUNT; ++i) {
        if (!game->booms[i].visible) {
            continue;
        }
        if (game->booms[i].kind >= ITD_BOOM_FRAMES) {
            game->booms[i].visible = false;
        } else {
            game->booms[i].kind++;
        }
    }

    itd_update_sub(game);
    game->play_ticks++;

    if (game->hearts == 0u) {
        game->score_last = (uint16_t)(game->coins_taken * ITD_COIN_POINTS);
        game->time_last = game->play_ticks;
        game->sink_ms = 0u;
        game->screen = IN_THE_DEPTH_SCREEN_SINK;
        itd_play(game, itd_tones_goodbye);
    }
}

static void itd_save_score(in_the_depth_game_t *game) {
    uint16_t *best = game->record.best;
    const uint16_t score = game->score_last;

    if (score > best[0]) {
        best[2] = best[1];
        best[1] = best[0];
        best[0] = score;
    } else if (score > best[1]) {
        best[2] = best[1];
        best[1] = score;
    } else if (score > best[2]) {
        best[2] = score;
    } else {
        return;
    }
    itd_record_write(game);
}

/*-------------------- Menus --------------------*/
static void itd_open_menu(in_the_depth_game_t *game) {
    game->screen = IN_THE_DEPTH_SCREEN_MENU;
}

static void itd_anim_tick(in_the_depth_game_t *game) {
    uint8_t i;

    if (game->screen == IN_THE_DEPTH_SCREEN_MENU) {
        game->seagrass = (uint8_t)((game->seagrass + 1u) % 6u);
        for (i = 0u; i < IN_THE_DEPTH_FISH_COUNT; ++i) {
            game->fish_x[i] = (int16_t)(game->fish_x[i] + game->fish_speed[i]);
            if (game->fish_x[i] > 140) {
                game->fish_x[i] = (int16_t)(-10 - (int16_t)itd_random_below(game, 30u));
                game->fish_y[i] = (uint8_t)(22u + itd_random_below(game, 24u));
                game->fish_speed[i] = (uint8_t)(1u + itd_random_below(game, 3u));
            }
        }
    } else if (game->screen == IN_THE_DEPTH_SCREEN_RANK) {
        game->rank_grid = (uint8_t)((game->rank_grid + 1u) % 16u);
        for (i = 0u; i < IN_THE_DEPTH_RANK_COUNT; ++i) {
            const uint8_t low = (i == 1u) ? 20u : 28u;

            game->rank_y[i] = (uint8_t)(game->rank_y[i] + game->rank_dir[i]);
            if ((game->rank_y[i] >= low + 8u) || (game->rank_y[i] <= low)) {
                game->rank_dir[i] = (int8_t)(-game->rank_dir[i]);
            }
        }
    }
}

static void itd_menu_input(in_the_depth_game_t *game, uint8_t pressed) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        if (game->menu_index < ITD_MENU_COUNT - 1u) {
            game->menu_index++;
        }
        itd_play(game, itd_tones_click);
    } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
        if (game->menu_index > 0u) {
            game->menu_index--;
        }
        itd_play(game, itd_tones_click);
    } else if ((pressed & GAME_INPUT_MODE) != 0u) {
        switch (game->menu_index) {
            case ITD_MENU_DIVE:
                itd_play(game, itd_tones_lets_go);
                itd_start_play(game);
                break;
            case ITD_MENU_SETTING:
                itd_play(game, itd_tones_click);
                game->setting_index = ITD_SETTING_MODE;
                game->screen = IN_THE_DEPTH_SCREEN_SETTING;
                break;
            case ITD_MENU_RANK:
                itd_play(game, itd_tones_click);
                game->screen = IN_THE_DEPTH_SCREEN_RANK;
                break;
            default:
                game->return_to_menu = true;
                break;
        }
    }
}

static void itd_setting_input(in_the_depth_game_t *game, uint8_t pressed) {
    if ((pressed & GAME_INPUT_DOWN) != 0u) {
        if (game->setting_index < ITD_SETTING_COUNT - 1u) {
            game->setting_index++;
        }
        itd_play(game, itd_tones_click);
        return;
    }
    if ((pressed & GAME_INPUT_UP) != 0u) {
        if (game->setting_index > 0u) {
            game->setting_index--;
        }
        itd_play(game, itd_tones_click);
        return;
    }
    if ((pressed & GAME_INPUT_MODE) == 0u) {
        return;
    }
    switch (game->setting_index) {
        case ITD_SETTING_MODE:
            game->record.mode = (uint8_t)((game->record.mode + 1u) % 3u);
            break;
        case ITD_SETTING_SPEED:
            game->record.speed = (uint8_t)((game->record.speed + 1u) % 3u);
            break;
        case ITD_SETTING_SOUND:
            game->record.sound ^= 1u;
            break;
        default:
            itd_open_menu(game);
            break;
    }
    itd_record_write(game);
    itd_play(game, itd_tones_click);
}

/*-------------------- Draw --------------------*/
static void itd_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h) {
    gfx_draw_bitmap_rows(x, y, bitmap, w, h, true);
}

static void itd_pixel(int16_t x, int16_t y) {
    if ((x >= 0) && (x < ITD_LCD_W) && (y >= 0) && (y < ITD_LCD_H)) {
        gfx_draw_pixel((uint8_t)x, (uint8_t)y, true);
    }
}

static int16_t itd_digits(uint32_t value) {
    int16_t digits = 1;

    while (value >= 10u) {
        value /= 10u;
        digits++;
    }
    return digits;
}

static void itd_draw_bubbles(const in_the_depth_game_t *game, uint8_t count, int16_t first_x) {
    uint8_t i;

    for (i = 0u; i < count; ++i) {
        const int16_t y = (int16_t)(64 - (int16_t)(((uint32_t)game->bubble * i + 30u) % 64u));

        gfx_draw_circle((int16_t)(first_x + i * 30), y, (int16_t)(1 + (i % 2u)), true);
    }
}

static void itd_draw_hud(const in_the_depth_game_t *game) {
    itd_bitmap(2, 3, in_the_depth_heart, 10, 10);
    gfx_draw_text_at(14, 4, "X", 1u, true);
    gfx_draw_number_at(20, 4, game->hearts, 1u, true);
    itd_bitmap(26, 2, in_the_depth_shield, 12, 12);
    gfx_draw_text_at(38, 4, "X", 1u, true);
    gfx_draw_number_at(44, 4, game->shield, 1u, true);
    gfx_draw_text_at(54, 4, "S:", 1u, true);
    gfx_draw_number_at(66, 4, (int32_t)game->coins_taken * ITD_COIN_POINTS, 1u, true);
    gfx_draw_text_at(92, 4, "T:", 1u, true);
    gfx_draw_number_at(104, 4, game->play_ticks / 10u, 1u, true);
    gfx_draw_line(0, 15, 128, 15, true);
    itd_bitmap(0, 54, in_the_depth_seabottom, 128, 10);
}

static void itd_draw_play(const in_the_depth_game_t *game) {
    int16_t x;
    uint8_t i;

    itd_draw_hud(game);
    if (game->buff_ticks > 0u) {
        gfx_fill_round_rect(108, 18, 20, 12, 3, true);
        gfx_draw_text_at(111, 20, "+", 1u, false);
        gfx_draw_bitmap_rows(117, 19, itd_buff_icons[game->buff_last], 10, 10, false);
    }
    for (x = 0; x <= 128; x = (int16_t)(x + 8)) {
        itd_pixel((int16_t)(x - game->grid_offset), 25);
        itd_pixel((int16_t)(x - game->grid_offset), 40);
        itd_pixel((int16_t)(x - game->grid_offset), 55);
    }
    if (game->sub_visible) {
        itd_bitmap(ITD_SUB_X, game->sub_y, in_the_depth_sub, ITD_SUB_W, ITD_SUB_H);
    }
    for (i = 0u; i < IN_THE_DEPTH_BOMB_COUNT; ++i) {
        if (game->bombs[i].visible) {
            itd_bitmap(game->bombs[i].x, game->bombs[i].y, itd_bomb_frames[game->bombs[i].kind],
                       ITD_BOMB_W, ITD_BOMB_H);
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_BOOM_COUNT; ++i) {
        if (game->booms[i].visible && (game->booms[i].kind > 0u)) {
            itd_bitmap(game->booms[i].x, game->booms[i].y,
                       itd_boom_frames[game->booms[i].kind - 1u], ITD_BOOM_SIZE, ITD_BOOM_SIZE);
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_COIN_COUNT; ++i) {
        if (game->coins[i].visible) {
            itd_bitmap(game->coins[i].x, game->coins[i].y, in_the_depth_coin, ITD_COIN_W,
                       ITD_COIN_H);
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_SPIKE_COUNT; ++i) {
        const in_the_depth_item_t *spike = &game->spikes[i];

        if (spike->visible) {
            itd_bitmap(spike->x, spike->y,
                       (spike->kind == ITD_SPIKE_TALL) ? in_the_depth_spike_tall
                                                       : in_the_depth_spike_short,
                       ITD_SPIKE_W, itd_spike_h(spike));
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_GIFT_COUNT; ++i) {
        if (game->gifts[i].visible) {
            itd_bitmap(game->gifts[i].x, game->gifts[i].y, in_the_depth_gift, ITD_GIFT_W,
                       ITD_GIFT_H);
        }
    }
}

static void itd_draw_menu(const in_the_depth_game_t *game) {
    const uint8_t *grass = itd_seagrass[game->seagrass];
    uint8_t i;

    itd_draw_bubbles(game, 5u, 5);
    itd_bitmap(0, 58, in_the_depth_seabottom, 128, 10);
    for (i = 0u; i < ITD_MENU_COUNT; ++i) {
        const int16_t cx = itd_menu_cx[i];
        const int16_t x = (int16_t)(cx - itd_menu_icon_w[i] / 2 + itd_menu_icon_dx[i]);
        const int16_t y = (int16_t)(30 - itd_menu_icon_h[i] / 2 + itd_menu_icon_dy[i]);

        if (game->menu_index == i) {
            gfx_fill_circle(cx, 30, 15, true);
            gfx_draw_bitmap_rows(x, y, itd_menu_icons[i], itd_menu_icon_w[i], itd_menu_icon_h[i],
                                 false);
            gfx_draw_text_at(itd_menu_title_x[i], 1, itd_menu_titles[i], 1u, true);
        } else {
            gfx_fill_circle(cx, 30, 14, false);
            gfx_draw_circle(cx, 30, 15, true);
            itd_bitmap(x, y, itd_menu_icons[i], itd_menu_icon_w[i], itd_menu_icon_h[i]);
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_FISH_COUNT; ++i) {
        itd_bitmap(game->fish_x[i], game->fish_y[i], in_the_depth_fish, 12, 8);
    }
    itd_bitmap(10, 50, grass, 16, 16);
    itd_bitmap(54, 54, grass, 16, 16);
    itd_bitmap(104, 46, grass, 16, 16);
}

static void itd_draw_setting(const in_the_depth_game_t *game) {
    const in_the_depth_record_t *record = &game->record;
    uint8_t i;

    itd_draw_bubbles(game, 5u, 5);
    gfx_draw_text_at(40, 2, "SETTING", 1u, true);
    gfx_draw_line(0, 11, 127, 11, true);
    for (i = 0u; i < ITD_SETTING_COUNT; ++i) {
        const int16_t y = itd_setting_y[i];

        if (game->setting_index == i) {
            itd_bitmap(2, (int16_t)(y - 2), in_the_depth_setting_cursor, 16, 12);
        }
        gfx_draw_text_at((i < ITD_SETTING_EXIT) ? 22 : 50, y, itd_setting_titles[i], 1u, true);
        if (i == ITD_SETTING_MODE) {
            uint8_t s;

            for (s = 0u; s <= record->mode; ++s) {
                itd_bitmap((int16_t)(67 + s * 14), (int16_t)(y - 1), in_the_depth_skull, 12, 12);
            }
        } else if (i == ITD_SETTING_SPEED) {
            uint8_t s;

            gfx_draw_rect(67u, (uint8_t)y, 32u, 7u, true);
            for (s = 0u; s <= record->speed; ++s) {
                gfx_fill_rect((uint8_t)(69u + s * 10u), (uint8_t)(y + 2), 8u, 3u, true);
            }
        } else if (i == ITD_SETTING_SOUND) {
            gfx_draw_round_rect(67, (int16_t)(y - 1), 20, 9, 4, true);
            gfx_fill_circle((record->sound != 0u) ? 82 : 71, (int16_t)(y + 3), 3, true);
            gfx_draw_text_at(92, y, (record->sound != 0u) ? "ON" : "OFF", 1u, true);
        }
    }
}

static void itd_draw_rank(const in_the_depth_game_t *game) {
    static const uint8_t cx[IN_THE_DEPTH_RANK_COUNT] = {20u, 64u, 108u};
    static const uint8_t radius[IN_THE_DEPTH_RANK_COUNT] = {16u, 22u, 16u};
    static const uint8_t chain_dy[IN_THE_DEPTH_RANK_COUNT] = {16u, 10u, 16u};
    static const uint8_t place[IN_THE_DEPTH_RANK_COUNT] = {1u, 0u, 2u};
    static const char *const labels[IN_THE_DEPTH_RANK_COUNT] = {"2nd", "1st", "3rd"};
    int16_t x;
    int16_t y;
    uint8_t i;

    for (x = 0; x <= 128; x = (int16_t)(x + 16)) {
        for (y = 0; y <= 64; y = (int16_t)(y + 16)) {
            itd_pixel((int16_t)(x - game->rank_grid), y);
        }
    }
    for (i = 0u; i < IN_THE_DEPTH_RANK_COUNT; ++i) {
        const int16_t cy = game->rank_y[i];
        const uint16_t score = game->record.best[place[i]];
        const bool first = (i == 1u);

        gfx_fill_circle(cx[i], cy, radius[i], first);
        if (!first) {
            gfx_draw_circle(cx[i], cy, radius[i], true);
        }
        itd_bitmap((int16_t)(cx[i] - 6), (int16_t)(cy + chain_dy[i]), in_the_depth_chain, 10, 40);
        gfx_draw_text_at((int16_t)(cx[i] - 9), (int16_t)(cy - 8), labels[i], 1u, !first);
        gfx_draw_number_at((int16_t)(cx[i] - itd_digits(score) * 3), (int16_t)(cy + 2), score, 1u,
                           !first);
    }
}

static void itd_draw_sink(void) {
    itd_bitmap(32, 0, in_the_depth_sub_sinking, 64, 64);
    itd_bitmap(0, 58, in_the_depth_seabottom, 128, 10);
    gfx_draw_text_at(38, 0, "YOU SINK", 1u, true);
}

static void itd_draw_game_over(const in_the_depth_game_t *game) {
    static const uint8_t button_x[3] = {26u, 64u, 102u};
    static const uint8_t button_w[3] = {20u, 20u, 22u};
    const uint8_t *const icons[3] = {in_the_depth_retry, in_the_depth_menu_rank, in_the_depth_home};
    uint8_t i;

    itd_draw_bubbles(game, 4u, 15);
    itd_bitmap(4, 1, in_the_depth_game_over, 120, 40);
    gfx_draw_text_at(29, 18, "SCORE", 1u, true);
    gfx_draw_number_at(75, 18, game->score_last, 1u, true);
    gfx_draw_text_at(29, 26, "TIME", 1u, true);
    gfx_draw_number_at(75, 26, game->time_last / 10u, 1u, true);
    for (i = 0u; i < 3u; ++i) {
        gfx_fill_circle(button_x[i], 51, 12, false);
        gfx_draw_circle(button_x[i], 51, 12, true);
        itd_bitmap((int16_t)(button_x[i] - button_w[i] / 2), 40, icons[i], button_w[i], 22);
    }
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void in_the_depth_game_init(void *context, uint32_t seed) {
    static const int16_t fish_x[IN_THE_DEPTH_FISH_COUNT] = {-10, -30, -20};
    static const uint8_t fish_speed[IN_THE_DEPTH_FISH_COUNT] = {2u, 1u, 3u};
    in_the_depth_game_t *game = (in_the_depth_game_t *)context;
    uint8_t i;

    if (game == NULL) {
        return;
    }
    memset(game, 0, sizeof(*game));
    audio_player_init(&game->audio);
    game->random_state = (seed == 0u) ? 0x69746467u : seed;
    itd_record_read(game);
    for (i = 0u; i < IN_THE_DEPTH_FISH_COUNT; ++i) {
        game->fish_x[i] = fish_x[i];
        game->fish_y[i] = (uint8_t)(48u + i * 2u);
        game->fish_speed[i] = fish_speed[i];
    }
    game->rank_y[0] = 32u;
    game->rank_y[1] = 24u;
    game->rank_y[2] = 32u;
    game->rank_dir[0] = 1;
    game->rank_dir[1] = -1;
    game->rank_dir[2] = 1;
    itd_open_menu(game);
}

void in_the_depth_game_deinit(void *context) {
    in_the_depth_game_t *game = (in_the_depth_game_t *)context;

    if (game != NULL) {
        audio_stop(&game->audio);
    }
}

void in_the_depth_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms) {
    in_the_depth_game_t *game = (in_the_depth_game_t *)context;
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
        case IN_THE_DEPTH_SCREEN_MENU:
            itd_menu_input(game, pressed);
            break;
        case IN_THE_DEPTH_SCREEN_SETTING:
            itd_setting_input(game, pressed);
            break;
        case IN_THE_DEPTH_SCREEN_RANK:
            if (pressed != 0u) {
                itd_play(game, itd_tones_click);
                itd_open_menu(game);
            }
            break;
        case IN_THE_DEPTH_SCREEN_PLAY:
            if ((pressed & GAME_INPUT_UP) != 0u) {
                game->move_dir = ITD_MOVE_UP;
            } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
                game->move_dir = ITD_MOVE_DOWN;
            }
            if ((((released & GAME_INPUT_UP) != 0u) && (game->move_dir == ITD_MOVE_UP)) ||
                (((released & GAME_INPUT_DOWN) != 0u) && (game->move_dir == ITD_MOVE_DOWN))) {
                game->move_dir = ITD_MOVE_NONE;
            }
            game->tick_ms = (uint16_t)(game->tick_ms + elapsed_ms);
            while ((game->screen == IN_THE_DEPTH_SCREEN_PLAY) && (game->tick_ms >= ITD_TICK_MS)) {
                game->tick_ms = (uint16_t)(game->tick_ms - ITD_TICK_MS);
                itd_play_tick(game);
            }
            break;
        case IN_THE_DEPTH_SCREEN_SINK:
            game->sink_ms = (uint16_t)(game->sink_ms + elapsed_ms);
            if (game->sink_ms >= ITD_SINK_MS) {
                itd_save_score(game);
                itd_play(game, itd_tones_game_over);
                game->screen = IN_THE_DEPTH_SCREEN_GAME_OVER;
            }
            break;
        case IN_THE_DEPTH_SCREEN_GAME_OVER:
        default:
            if ((pressed & GAME_INPUT_DOWN) != 0u) {
                itd_play(game, itd_tones_click);
                itd_start_play(game);
            } else if ((pressed & GAME_INPUT_UP) != 0u) {
                itd_play(game, itd_tones_click);
                game->screen = IN_THE_DEPTH_SCREEN_RANK;
            } else if ((pressed & GAME_INPUT_MODE) != 0u) {
                itd_play(game, itd_tones_click);
                itd_open_menu(game);
            }
            break;
    }

    game->anim_ms = (uint16_t)(game->anim_ms + elapsed_ms);
    while (game->anim_ms >= ITD_ANIM_MS) {
        game->anim_ms = (uint16_t)(game->anim_ms - ITD_ANIM_MS);
        game->bubble++;
        if ((game->bubble % 2u) == 0u) {
            itd_anim_tick(game);
        }
    }
}

void in_the_depth_game_draw(const void *context) {
    const in_the_depth_game_t *game = (const in_the_depth_game_t *)context;

    gfx_clear();
    if (game == NULL) {
        return;
    }
    switch (game->screen) {
        case IN_THE_DEPTH_SCREEN_MENU:
            itd_draw_menu(game);
            break;
        case IN_THE_DEPTH_SCREEN_SETTING:
            itd_draw_setting(game);
            break;
        case IN_THE_DEPTH_SCREEN_RANK:
            itd_draw_rank(game);
            break;
        case IN_THE_DEPTH_SCREEN_SINK:
            itd_draw_sink();
            break;
        case IN_THE_DEPTH_SCREEN_GAME_OVER:
            itd_draw_game_over(game);
            break;
        case IN_THE_DEPTH_SCREEN_PLAY:
        default:
            itd_draw_play(game);
            break;
    }
}

bool in_the_depth_game_wants_menu(const void *context) {
    const in_the_depth_game_t *game = (const in_the_depth_game_t *)context;

    return (game != NULL) && game->return_to_menu;
}
