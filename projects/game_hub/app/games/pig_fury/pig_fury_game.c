/**
 ******************************************************************************
 * @file    pig_fury_game.c
 * @brief   Pig Fury game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

/*
 * Port of Pig Fury (https://github.com/Tr6r/AK-Pig-Fury, MIT, Copyright (c) 2022 AK Foundation).
 * The original C++ classes (pig, wolves, axes and their managers) become plain structs, and the
 * pointer lists of live wolves and axes become index lists that keep the same order. Everything
 * still runs on the original 60 ms tick. Axes are drawn rotated with an integer sine table instead
 * of sinf/cosf. Changes from the original:
 * - an axe can only be thrown (the original's melee branch could never be reached);
 * - positions are 16 bit everywhere, so axes past x = 127 can still hit a wolf;
 * - a wolf that is already falling or gone ignores further hits;
 * - the menu has an Exit item to return to the Game Hub, and the welcome screen is left out.
 * Game mode and sound are kept in EEPROM.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "pig_fury_game.h"

#include <stddef.h>
#include <string.h>

#include "eeprom.h"
#include "game_input.h"
#include "graphics.h"
#include "pig_fury_bitmap.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define PF_LCD_W (128)
#define PF_LCD_H (64)

#define PF_TICK_MS      (60u)
#define PF_GAME_OVER_MS (1500u)

/* Pig */
#define PF_PIG_W              (18)
#define PF_PIG_H              (27)
#define PF_PIG_X              ((PF_LCD_W - PF_PIG_W) / 2)
#define PF_PIG_Y              (PF_LCD_H - PF_PIG_H)
#define PF_PIG_HP_NORMAL      (5)
#define PF_PIG_HP_HARD        (3)
#define PF_PIG_JUMP_STEP      (5)
#define PF_PIG_JUMP_HEIGHT    (24)
#define PF_PIG_ATTACK_TICKS   (6u)
#define PF_PIG_HIT_TICKS      (8u)
#define PF_PIG_ATTACK_RANGE   (2)
#define PF_PIG_PICKUP_RANGE   (14)
#define PF_PIG_PUNCH_DAMAGE   (1)
#define PF_PIG_HOLD_LEFT_X    (67)
#define PF_PIG_HOLD_RIGHT_X   (44)
#define PF_PIG_HOLD_LEFT_DEG  (215u)
#define PF_PIG_HOLD_OFFSET_Y  (20)
#define PF_PIG_THROW_LEFT_X   (42)
#define PF_PIG_THROW_RIGHT_X  (68)
#define PF_PIG_THROW_DEG      (180u)
#define PF_PIG_THROW_OFFSET_Y (9)

/* Wolf */
#define PF_WOLF_W              (18)
#define PF_WOLF_H              (27)
#define PF_WOLF_HP_NORMAL      (2)
#define PF_WOLF_HP_HARD        (3)
#define PF_WOLF_DAMAGE         (1)
#define PF_WOLF_STEP           (2)
#define PF_WOLF_SPAWN_LEFT_X   (-PF_WOLF_W)
#define PF_WOLF_SPAWN_RIGHT_X  (PF_LCD_W + PF_WOLF_W)
#define PF_WOLF_Y              (PF_LCD_H - PF_WOLF_H)
#define PF_WOLF_MOVE_TICKS     (2u)
#define PF_WOLF_ATTACK_TICKS   (1u)
#define PF_WOLF_COOLDOWN_TICKS (21u)
#define PF_WOLF_HIT_TICKS      (6u)
#define PF_WOLF_KNOCK_TICKS    (10u)
#define PF_WOLF_DEAD_TICKS     (9u)
#define PF_WOLF_STOP_LEFT      (PF_PIG_X - PF_WOLF_W + 1)
#define PF_WOLF_STOP_RIGHT     (PF_PIG_X + PF_PIG_W)

/* Axe */
#define PF_AXE_W         (13)
#define PF_AXE_H         (6)
#define PF_AXE_DAMAGE    (2)
#define PF_AXE_STEP      (2)
#define PF_AXE_FLY_TOP_Y (30)
#define PF_AXE_SPIN_DEG  (45u)

/* Menu */
#define PF_MENU_W            (60)
#define PF_MENU_H            (40)
#define PF_MENU_X            ((PF_LCD_W - PF_MENU_W) / 2)
#define PF_MENU_Y            ((PF_LCD_H - PF_MENU_H) / 2)
#define PF_MENU_SLIDE        (PF_LCD_W - PF_MENU_X)
#define PF_MENU_SLIDE_STEP   (8)
#define PF_ARROW_W           (7)
#define PF_ARROW_H           (11)
#define PF_ARROW_BLINK_TICKS (8u)
#define PF_HEART_W           (7)
#define PF_HEART_H           (6)
#define PF_HEART_ACT_TICKS   (4u)
#define PF_HEART_IDLE_TICKS  (10u)
#define PF_DOT_IDLE_TICKS    (10u)
#define PF_DOT_SEQ_COUNT     (32u)
#define PF_DOT_LINE_W        (24)

/* Config */
#define PF_CONFIG_BOX_X   (3)
#define PF_CONFIG_BOX_Y   (5)
#define PF_CONFIG_BOX_W   (22)
#define PF_CONFIG_BOX_H   (15)
#define PF_CONFIG_BOX_GAP (5)
#define PF_CONFIG_ICON_W  (20)
#define PF_CONFIG_ICON_H  (13)
#define PF_CONFIG_TEXT_H  (7)
#define PF_CONFIG_BLINK   (15u)

/* EEPROM: after No Brake (0x0500). */
#define PF_EEPROM_ADDR  (0x0540u)
#define PF_EEPROM_MAGIC (0x70667279u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/
enum {
    PF_DIR_LEFT = 0,
    PF_DIR_RIGHT,
};

enum {
    PF_PIG_GROUND = 0,
    PF_PIG_JUMP,
    PF_PIG_FALL,
};

enum {
    PF_ATTACK_NONE = 0,
    PF_ATTACK_PUNCH_1,
    PF_ATTACK_PUNCH_2,
    PF_ATTACK_PUNCH_3,
    PF_ATTACK_JUMP_KICK,
    PF_ATTACK_PICKUP,
    PF_ATTACK_THROW,
};

enum {
    PF_WOLF_IDLE = 0,
    PF_WOLF_MOVE,
    PF_WOLF_ATTACK,
    PF_WOLF_HIT,
    PF_WOLF_KNOCKBACK,
    PF_WOLF_DEAD,
    PF_WOLF_DELETE,
};

enum {
    PF_WOLF_ATK_1 = 0,
    PF_WOLF_ATK_2,
    PF_WOLF_ATK_3,
    PF_WOLF_ATK_4,
    PF_WOLF_ATK_COUNT,
};

enum {
    PF_AXE_IDLE = 0,
    PF_AXE_ATTACH,
    PF_AXE_PENDING_ATTACH,
    PF_AXE_DETACH,
    PF_AXE_FLY,
    PF_AXE_FALL,
    PF_AXE_THROW,
    PF_AXE_DELETE,
};

enum {
    PF_MENU_PLAY = 0,
    PF_MENU_CONFIG,
    PF_MENU_EXIT,
};

enum {
    PF_CONFIG_MODE = 0,
    PF_CONFIG_SOUND,
    PF_CONFIG_EXIT,
    PF_CONFIG_COUNT,
};

/*==================================================================================================
*                                         LOCAL CONSTANTS
==================================================================================================*/
/* sin(0..90 deg) in 5 degree steps, Q14. */
static const int16_t pf_sin_q14[19] = {0,     1428,  2845,  4240,  5604,  6924,  8192,
                                       9397,  10531, 11585, 12551, 13421, 14189, 14849,
                                       15396, 15826, 16135, 16322, 16384};

/* Wolf hand offsets and axe angles while attacking, for the left and right side. */
static const int8_t pf_wolf_hand_x[PF_WOLF_ATK_COUNT][2] = {{-9, 14}, {3, 2}, {10, -8}, {3, 2}};
static const int8_t pf_wolf_hand_y[PF_WOLF_ATK_COUNT] = {10, 0, 6, 0};
static const uint16_t pf_wolf_axe_deg[PF_WOLF_ATK_COUNT] = {315u, 90u, 145u, 90u};
#define PF_WOLF_MOVE_HAND_LEFT_X  (-6)
#define PF_WOLF_MOVE_HAND_RIGHT_X (12)
#define PF_WOLF_MOVE_HAND_Y       (4)

static const uint8_t pf_dot_steps[8] = {0u, 3u, 6u, 9u, 12u, 15u, 18u, 22u};
static const uint8_t pf_dot_seq[PF_DOT_SEQ_COUNT] = {
    3, 0, 6, 2, 7, 1, 5, 4, 1, 5, 2, 6, 0, 7, 3, 4, 6, 2, 4, 0, 5, 3, 7, 1, 4, 7, 1, 5, 2, 0, 6, 3};

static const uint8_t *const pf_wolf_run[2][4] = {
    {pig_fury_wolf_run_1_left, pig_fury_wolf_run_2_left, pig_fury_wolf_run_3_left,
     pig_fury_wolf_run_4_left},
    {pig_fury_wolf_run_1_right, pig_fury_wolf_run_2_right, pig_fury_wolf_run_3_right,
     pig_fury_wolf_run_4_right},
};
static const uint8_t *const pf_wolf_atk[2][PF_WOLF_ATK_COUNT] = {
    {pig_fury_wolf_atk_left_1, pig_fury_wolf_atk_left_2, pig_fury_wolf_atk_left_3,
     pig_fury_wolf_atk_left_2},
    {pig_fury_wolf_atk_right_1, pig_fury_wolf_atk_right_2, pig_fury_wolf_atk_right_3,
     pig_fury_wolf_atk_right_2},
};
static const uint8_t *const pf_pig_punch[3][2] = {
    {pig_fury_pig_atk_1_left, pig_fury_pig_atk_1_right},
    {pig_fury_pig_atk_2_left, pig_fury_pig_atk_2_right},
    {pig_fury_pig_atk_3_left, pig_fury_pig_atk_3_right},
};
static const uint8_t *const pf_config_white[PF_CONFIG_COUNT] = {pig_fury_menu_config_gamemode_white,
                                                                pig_fury_menu_config_sound_white,
                                                                pig_fury_menu_config_exit_white};
static const uint8_t *const pf_config_black[PF_CONFIG_COUNT] = {pig_fury_menu_config_gamemode_black,
                                                                pig_fury_menu_config_sound_black,
                                                                pig_fury_menu_config_exit_black};

static const Tone_TypeDef pf_tones_intro[] = {{1175u, 12u}, {0u, 3u},    {1568u, 10u}, {0u, 2u},
                                              {1976u, 10u}, {0u, 3u},    {1568u, 8u},  {1760u, 8u},
                                              {1976u, 12u}, {1760u, 8u}, {1568u, 20u}, {0u, 0u}};
static const Tone_TypeDef pf_tones_select[] = {{1319u, 2u}, {1568u, 2u}, {1976u, 2u}, {2349u, 2u},
                                               {2637u, 2u}, {3136u, 2u}, {3520u, 2u}, {3136u, 2u},
                                               {2637u, 2u}, {2349u, 2u}, {3136u, 8u}, {0u, 0u}};
static const Tone_TypeDef pf_tones_scroll[] = {{1200u, 1u}, {1500u, 1u}, {1800u, 1u},
                                               {2100u, 1u}, {2400u, 1u}, {0u, 0u}};
static const Tone_TypeDef pf_tones_wolf_attack[] = {{1300u, 1u}, {900u, 2u}, {650u, 2u},
                                                    {520u, 3u},  {0u, 2u},   {520u, 3u},
                                                    {0u, 2u},    {480u, 3u}, {0u, 0u}};
static const Tone_TypeDef pf_tones_punch[] = {{1700u, 1u}, {1300u, 1u}, {950u, 1u},
                                              {700u, 2u},  {500u, 2u},  {0u, 0u}};
static const Tone_TypeDef pf_tones_config_scroll[] = {
    {4200u, 1u}, {3000u, 1u}, {1800u, 1u}, {900u, 1u}, {0u, 0u}};
static const Tone_TypeDef pf_tones_config_change[] = {
    {2200u, 2u}, {2800u, 3u}, {2400u, 2u}, {0u, 0u}};
static const Tone_TypeDef pf_tones_game_over[] = {{1800u, 4u}, {1600u, 4u}, {1400u, 4u},
                                                  {1200u, 5u}, {950u, 8u},  {0u, 0u}};
static const Tone_TypeDef pf_tones_axe_hit[] = {{2200u, 1u}, {1700u, 1u}, {1300u, 2u}, {0u, 0u}};

/*==================================================================================================
*                                    LOCAL FUNCTION PROTOTYPES
==================================================================================================*/
static uint32_t pf_random(pig_fury_game_t *game);
static void pf_play(pig_fury_game_t *game, const Tone_TypeDef *tones);
static void pf_record_read(pig_fury_game_t *game);
static void pf_record_write(pig_fury_game_t *game);

static void pf_axe_reset(pig_fury_axe_t *axe);
static void pf_axe_update(pig_fury_axe_t *axe);
static void pf_wolf_reset(pig_fury_game_t *game, pig_fury_wolf_t *wolf);
static void pf_wolf_update(pig_fury_game_t *game, pig_fury_wolf_t *wolf);
static void pf_wolf_update_axe(pig_fury_game_t *game, pig_fury_wolf_t *wolf);
static void pf_wolf_take_damage(pig_fury_game_t *game, pig_fury_wolf_t *wolf, int8_t damage);
static bool pf_wolf_hit_frame(const pig_fury_wolf_t *wolf);
static void pf_pig_hold_pose(pig_fury_game_t *game);
static void pf_pig_update(pig_fury_game_t *game);
static void pf_pig_attack(pig_fury_game_t *game, uint8_t dir);
static bool pf_pig_hit_frame(const pig_fury_game_t *game);
static bool pf_pig_try_pickup(pig_fury_game_t *game);

static void pf_start_play(pig_fury_game_t *game);
static void pf_spawn(pig_fury_game_t *game);
static void pf_check_throw_hit(pig_fury_game_t *game);
static void pf_check_pig_hit(pig_fury_game_t *game);
static void pf_check_wolf_hit(pig_fury_game_t *game);
static void pf_play_tick(pig_fury_game_t *game);

static void pf_icons_init(pig_fury_icons_t *icons);
static void pf_icon_update(pig_fury_icons_t *icons, uint8_t item);
static void pf_menu_tick(pig_fury_game_t *game);
static void pf_menu_input(pig_fury_game_t *game, uint8_t pressed);
static void pf_config_input(pig_fury_game_t *game, uint8_t pressed);

static void pf_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h);
static void pf_draw_rotated(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h,
                            uint16_t degree);
static void pf_draw_axe(const pig_fury_axe_t *axe);
static void pf_draw_wolf(const pig_fury_wolf_t *wolf);
static void pf_draw_pig(const pig_fury_game_t *game);
static void pf_draw_play(const pig_fury_game_t *game);
static void pf_draw_menu_item(const pig_fury_game_t *game, uint8_t item, int16_t x);
static void pf_draw_menu(const pig_fury_game_t *game);
static void pf_draw_config(const pig_fury_game_t *game);
static void pf_draw_game_over(const pig_fury_game_t *game);

/*==================================================================================================
*                                         LOCAL FUNCTIONS
==================================================================================================*/
static uint32_t pf_random(pig_fury_game_t *game) {
    uint32_t x = game->random_state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->random_state = x;
    return x;
}

static void pf_play(pig_fury_game_t *game, const Tone_TypeDef *tones) {
    if (game->record.sound != 0u) {
        audio_play_sequence(&game->audio, tones);
    }
}

static void pf_record_read(pig_fury_game_t *game) {
    eeprom_read(PF_EEPROM_ADDR, (uint8_t *)&game->record, sizeof(game->record));
    if ((game->record.magic != PF_EEPROM_MAGIC) || (game->record.hard > 1u) ||
        (game->record.sound > 1u)) {
        memset(&game->record, 0, sizeof(game->record));
        game->record.magic = PF_EEPROM_MAGIC;
        game->record.sound = 1u;
    }
}

static void pf_record_write(pig_fury_game_t *game) {
    eeprom_write(PF_EEPROM_ADDR, (uint8_t *)&game->record, sizeof(game->record));
}

/*-------------------- Axe --------------------*/
static void pf_axe_reset(pig_fury_axe_t *axe) {
    memset(axe, 0, sizeof(*axe));
    axe->state = PF_AXE_IDLE;
}

static void pf_axe_update(pig_fury_axe_t *axe) {
    switch (axe->state) {
        case PF_AXE_DETACH:
            axe->state = PF_AXE_FLY;
            axe->rotation = 0u;
            /* fall through */
        case PF_AXE_FLY:
            axe->rotation = (uint16_t)((axe->rotation + PF_AXE_SPIN_DEG) % 360u);
            axe->y = (int16_t)(axe->y - PF_AXE_STEP);
            if (axe->y <= PF_AXE_FLY_TOP_Y) {
                axe->y = PF_AXE_FLY_TOP_Y;
                axe->state = PF_AXE_FALL;
            }
            break;

        case PF_AXE_FALL:
            axe->rotation = (uint16_t)((axe->rotation + PF_AXE_SPIN_DEG) % 360u);
            axe->y = (int16_t)(axe->y + PF_AXE_STEP);
            if (axe->y >= PF_LCD_H + PF_AXE_W) {
                axe->state = PF_AXE_DELETE;
            }
            break;

        case PF_AXE_THROW:
            if ((axe->x <= -10) || (axe->x >= PF_LCD_W + 10)) {
                axe->state = PF_AXE_DELETE;
            } else {
                axe->x =
                    (int16_t)(axe->x + ((axe->dir == PF_DIR_LEFT) ? PF_AXE_STEP : -PF_AXE_STEP));
            }
            break;

        default:
            break;
    }
}

/*-------------------- Wolf --------------------*/
static void pf_wolf_reset(pig_fury_game_t *game, pig_fury_wolf_t *wolf) {
    memset(wolf, 0, sizeof(*wolf));
    wolf->hp = (game->record.hard != 0u) ? PF_WOLF_HP_HARD : PF_WOLF_HP_NORMAL;
    wolf->axe = PIG_FURY_NO_AXE;
    wolf->state = PF_WOLF_IDLE;
    wolf->anim_ticks = PF_WOLF_MOVE_TICKS;
}

static void pf_wolf_update_axe(pig_fury_game_t *game, pig_fury_wolf_t *wolf) {
    pig_fury_axe_t *axe;
    const uint8_t side = (wolf->dir == PF_DIR_LEFT) ? 0u : 1u;

    if (wolf->axe == PIG_FURY_NO_AXE) {
        return;
    }
    axe = &game->axes[wolf->axe];
    if (axe->state != PF_AXE_ATTACH) {
        return;
    }
    if ((wolf->state == PF_WOLF_IDLE) || (wolf->state == PF_WOLF_MOVE)) {
        axe->x = (int16_t)(wolf->x +
                           ((side == 0u) ? PF_WOLF_MOVE_HAND_LEFT_X : PF_WOLF_MOVE_HAND_RIGHT_X));
        axe->y = (int16_t)(wolf->y + PF_WOLF_MOVE_HAND_Y);
    } else if (wolf->state == PF_WOLF_ATTACK) {
        const uint16_t degree = pf_wolf_axe_deg[wolf->attack_frame];

        axe->x = (int16_t)(wolf->x + pf_wolf_hand_x[wolf->attack_frame][side]);
        axe->y = (int16_t)(wolf->y + pf_wolf_hand_y[wolf->attack_frame]);
        axe->rotation = (side == 0u) ? degree : (uint16_t)((360u - degree) % 360u);
    }
}

static void pf_wolf_update(pig_fury_game_t *game, pig_fury_wolf_t *wolf) {
    wolf->anim_ticks--;
    switch (wolf->state) {
        case PF_WOLF_IDLE:
            wolf->state = PF_WOLF_MOVE;
            /* fall through */
        case PF_WOLF_MOVE:
            if (wolf->anim_ticks > 0u) {
                wolf->anim_ticks--;
            }
            if (wolf->anim_ticks == 0u) {
                wolf->move_frame = (uint8_t)((wolf->move_frame + 1u) % 4u);
                wolf->anim_ticks = PF_WOLF_MOVE_TICKS;
            }
            if (wolf->dir == PF_DIR_LEFT) {
                if (wolf->x + PF_WOLF_STEP >= PF_WOLF_STOP_LEFT) {
                    wolf->state = PF_WOLF_ATTACK;
                    wolf->attack_frame = PF_WOLF_ATK_1;
                    wolf->anim_ticks = PF_WOLF_COOLDOWN_TICKS;
                    break;
                }
                wolf->x = (int16_t)(wolf->x + PF_WOLF_STEP);
            } else {
                if (wolf->x - PF_WOLF_STEP <= PF_WOLF_STOP_RIGHT) {
                    wolf->state = PF_WOLF_ATTACK;
                    wolf->attack_frame = PF_WOLF_ATK_1;
                    wolf->anim_ticks = PF_WOLF_COOLDOWN_TICKS;
                    break;
                }
                wolf->x = (int16_t)(wolf->x - PF_WOLF_STEP);
            }
            if (wolf->axe != PIG_FURY_NO_AXE) {
                game->axes[wolf->axe].rotation = 0u;
            }
            break;

        case PF_WOLF_HIT:
            switch (wolf->anim_ticks) {
                case 0u:
                    wolf->state = PF_WOLF_MOVE;
                    wolf->anim_ticks = PF_WOLF_MOVE_TICKS;
                    if (wolf->axe != PIG_FURY_NO_AXE) {
                        game->axes[wolf->axe].visible = true;
                    }
                    break;
                case 3u:
                case 2u:
                    wolf->y = (int16_t)(wolf->y + 2);
                    break;
                case 5u:
                case 4u:
                    wolf->y = (int16_t)(wolf->y - 2);
                    break;
                default:
                    break;
            }
            wolf->x = (int16_t)(wolf->x + ((wolf->dir == PF_DIR_LEFT) ? -1 : 1));
            break;

        case PF_WOLF_KNOCKBACK:
            if (wolf->anim_ticks == 0u) {
                wolf->y = (int16_t)(wolf->y + 15);
                wolf->anim_ticks = PF_WOLF_DEAD_TICKS;
                wolf->state = PF_WOLF_DEAD;
                break;
            }
            wolf->y =
                (int16_t)(wolf->y + ((wolf->anim_ticks >= PF_WOLF_KNOCK_TICKS / 2u) ? -2 : 2));
            wolf->x = (int16_t)(wolf->x + ((wolf->dir == PF_DIR_LEFT) ? -2 : 2));
            break;

        case PF_WOLF_DEAD:
            if (wolf->anim_ticks == 0u) {
                wolf->state = PF_WOLF_DELETE;
                break;
            }
            if (wolf->anim_ticks >= PF_WOLF_DEAD_TICKS / 2u) {
                wolf->y = (int16_t)(wolf->y - 3);
            }
            break;

        case PF_WOLF_ATTACK:
            if (wolf->anim_ticks > 0u) {
                wolf->anim_ticks--;
            }
            if (wolf->anim_ticks == 0u) {
                wolf->attack_frame = (uint8_t)((wolf->attack_frame + 1u) % PF_WOLF_ATK_COUNT);
                wolf->anim_ticks =
                    ((wolf->attack_frame == PF_WOLF_ATK_2) || (wolf->attack_frame == PF_WOLF_ATK_4))
                        ? PF_WOLF_ATTACK_TICKS
                        : PF_WOLF_COOLDOWN_TICKS;
            }
            break;

        default:
            break;
    }
    pf_wolf_update_axe(game, wolf);
}

static void pf_wolf_take_damage(pig_fury_game_t *game, pig_fury_wolf_t *wolf, int8_t damage) {
    if (wolf->state >= PF_WOLF_HIT) {
        return;
    }
    wolf->hp = (int8_t)(wolf->hp - damage);
    if (wolf->hp <= 0) {
        wolf->anim_ticks = PF_WOLF_KNOCK_TICKS;
        if (wolf->axe != PIG_FURY_NO_AXE) {
            pig_fury_axe_t *axe = &game->axes[wolf->axe];

            axe->x = (int16_t)(axe->x + ((wolf->dir == PF_DIR_LEFT) ? 10 : -10));
            axe->y = wolf->y;
            axe->state = PF_AXE_DETACH;
            wolf->axe = PIG_FURY_NO_AXE;
        }
        wolf->state = PF_WOLF_KNOCKBACK;
        return;
    }
    wolf->anim_ticks = PF_WOLF_HIT_TICKS;
    wolf->state = PF_WOLF_HIT;
    if (wolf->axe != PIG_FURY_NO_AXE) {
        game->axes[wolf->axe].visible = false;
    }
}

static bool pf_wolf_hit_frame(const pig_fury_wolf_t *wolf) {
    return (wolf->state == PF_WOLF_ATTACK) && (wolf->attack_frame == PF_WOLF_ATK_3) &&
           ((PF_WOLF_COOLDOWN_TICKS - wolf->anim_ticks) <= 2u);
}

/*-------------------- Pig --------------------*/
static void pf_pig_hold_pose(pig_fury_game_t *game) {
    pig_fury_pig_t *pig = &game->pig;
    pig_fury_axe_t *axe;

    if (pig->axe == PIG_FURY_NO_AXE) {
        return;
    }
    axe = &game->axes[pig->axe];
    axe->rotation =
        (pig->dir == PF_DIR_LEFT) ? PF_PIG_HOLD_LEFT_DEG : (360u - PF_PIG_HOLD_LEFT_DEG);
    axe->x = (pig->dir == PF_DIR_LEFT) ? PF_PIG_HOLD_LEFT_X : PF_PIG_HOLD_RIGHT_X;
    axe->y = (int16_t)(pig->y + PF_PIG_HOLD_OFFSET_Y);
    axe->dir = pig->dir;
}

static void pf_pig_update(pig_fury_game_t *game) {
    pig_fury_pig_t *pig = &game->pig;

    if (pig->hit_ticks > 0u) {
        pig->hit_ticks--;
    }
    if (pig->hit_ticks == 0u) {
        pig->hurt = false;
    }

    if ((pig->attack == PF_ATTACK_PICKUP) && (pig->attack_ticks == 0u) &&
        (pig->axe != PIG_FURY_NO_AXE)) {
        game->axes[pig->axe].state = PF_AXE_ATTACH;
        pf_pig_hold_pose(game);
    }
    if (pig->attack != PF_ATTACK_NONE) {
        if (pig->attack_ticks > 0u) {
            pig->attack_ticks--;
        } else {
            pig->attack = PF_ATTACK_NONE;
            pf_pig_hold_pose(game);
        }
    }

    if (pig->state == PF_PIG_JUMP) {
        pig->y = (int16_t)(pig->y - PF_PIG_JUMP_STEP);
        if (pig->y <= PF_PIG_Y - PF_PIG_JUMP_HEIGHT) {
            pig->y = PF_PIG_Y - PF_PIG_JUMP_HEIGHT;
            pig->state = PF_PIG_FALL;
        }
    } else if (pig->state == PF_PIG_FALL) {
        pig->y = (int16_t)(pig->y + PF_PIG_JUMP_STEP);
        if (pig->y >= PF_PIG_Y) {
            pig->y = PF_PIG_Y;
            pig->state = PF_PIG_GROUND;
            pig->attack = PF_ATTACK_NONE;
        }
    } else {
        return;
    }
    if (pig->axe != PIG_FURY_NO_AXE) {
        game->axes[pig->axe].y = (int16_t)(pig->y + PF_PIG_HOLD_OFFSET_Y);
    }
}

static void pf_pig_attack(pig_fury_game_t *game, uint8_t dir) {
    pig_fury_pig_t *pig = &game->pig;

    pig->dir = dir;
    if (pig->axe != PIG_FURY_NO_AXE) {
        pig_fury_axe_t *axe = &game->axes[pig->axe];

        pig->attack_ticks = PF_PIG_ATTACK_TICKS;
        pig->attack = PF_ATTACK_THROW;
        axe->dir = (uint8_t)(dir ^ 1u);
        axe->x = (dir == PF_DIR_LEFT) ? PF_PIG_THROW_LEFT_X : PF_PIG_THROW_RIGHT_X;
        axe->y = (int16_t)(pig->y + PF_PIG_THROW_OFFSET_Y);
        axe->rotation = PF_PIG_THROW_DEG;
        axe->state = PF_AXE_THROW;
        pig->axe = PIG_FURY_NO_AXE;
    } else if ((pig->state == PF_PIG_JUMP) || (pig->state == PF_PIG_FALL)) {
        pig->attack = PF_ATTACK_JUMP_KICK;
        pig->attack_ticks = PF_PIG_ATTACK_TICKS;
    } else if (pig->attack <= PF_ATTACK_PUNCH_3) {
        pig->attack =
            (pig->attack >= PF_ATTACK_PUNCH_3) ? PF_ATTACK_PUNCH_1 : (uint8_t)(pig->attack + 1u);
        pig->attack_ticks = PF_PIG_ATTACK_TICKS;
    }
    pf_play(game, pf_tones_punch);
}

static bool pf_pig_hit_frame(const pig_fury_game_t *game) {
    const pig_fury_pig_t *pig = &game->pig;
    const uint8_t since = (uint8_t)(PF_PIG_ATTACK_TICKS - pig->attack_ticks);

    if (pig->attack == PF_ATTACK_NONE) {
        return false;
    }
    return (since <= 2u) || ((pig->axe != PIG_FURY_NO_AXE) && (since <= 3u));
}

static bool pf_pig_try_pickup(pig_fury_game_t *game) {
    pig_fury_pig_t *pig = &game->pig;
    const int16_t pig_left = PF_PIG_X;
    const int16_t pig_mid = PF_PIG_X + PF_PIG_W / 2;
    const int16_t pig_right = PF_PIG_X + PF_PIG_W;
    uint8_t i;

    if (pig->axe != PIG_FURY_NO_AXE) {
        return false;
    }
    for (i = 0u; i < game->axe_count; ++i) {
        const uint8_t index = game->axe_order[i];
        pig_fury_axe_t *axe = &game->axes[index];
        const int16_t axe_mid = (int16_t)(axe->x + PF_AXE_W / 2);
        bool pickup;

        if (((axe->state != PF_AXE_FALL) && (axe->state != PF_AXE_FLY)) || axe->picked) {
            continue;
        }
        if (pig->dir == PF_DIR_LEFT) {
            pickup = (axe_mid >= pig_left - PF_PIG_PICKUP_RANGE) && (axe_mid <= pig_mid);
        } else {
            pickup = (axe_mid >= pig_mid) && (axe_mid <= pig_right + PF_PIG_PICKUP_RANGE);
        }
        if (pickup) {
            pig->axe = (int8_t)index;
            pig->attack = PF_ATTACK_PICKUP;
            pig->attack_ticks = PF_PIG_ATTACK_TICKS;
            axe->dir = pig->dir;
            axe->state = PF_AXE_PENDING_ATTACH;
            axe->picked = true;
            return true;
        }
    }
    return false;
}

/*-------------------- Play --------------------*/
static void pf_start_play(pig_fury_game_t *game) {
    uint8_t i;

    memset(&game->pig, 0, sizeof(game->pig));
    game->pig.hp = (game->record.hard != 0u) ? PF_PIG_HP_HARD : PF_PIG_HP_NORMAL;
    game->pig.y = PF_PIG_Y;
    game->pig.dir = PF_DIR_RIGHT;
    game->pig.axe = PIG_FURY_NO_AXE;
    for (i = 0u; i < PIG_FURY_MAX_WOLF; ++i) {
        pf_wolf_reset(game, &game->wolves[i]);
    }
    for (i = 0u; i < PIG_FURY_MAX_AXE; ++i) {
        pf_axe_reset(&game->axes[i]);
    }
    game->wolf_count = 0u;
    game->axe_count = 0u;
    game->score = 0u;
    game->tick_ms = 0u;
    game->screen = PIG_FURY_SCREEN_PLAY;
}

static void pf_spawn(pig_fury_game_t *game) {
    uint8_t w;
    uint8_t a;

    if ((game->wolf_count >= PIG_FURY_MAX_WOLF) || (game->axe_count >= PIG_FURY_MAX_AXE)) {
        return;
    }
    for (w = 0u; w < PIG_FURY_MAX_WOLF; ++w) {
        if (game->wolves[w].state == PF_WOLF_IDLE) {
            break;
        }
    }
    for (a = 0u; a < PIG_FURY_MAX_AXE; ++a) {
        if (game->axes[a].state == PF_AXE_IDLE) {
            break;
        }
    }
    if ((w >= PIG_FURY_MAX_WOLF) || (a >= PIG_FURY_MAX_AXE)) {
        return;
    }

    {
        pig_fury_wolf_t *wolf = &game->wolves[w];
        pig_fury_axe_t *axe = &game->axes[a];

        wolf->dir = (uint8_t)(pf_random(game) & 1u);
        wolf->x = (wolf->dir == PF_DIR_LEFT) ? PF_WOLF_SPAWN_LEFT_X : PF_WOLF_SPAWN_RIGHT_X;
        wolf->y = PF_WOLF_Y;
        wolf->axe = (int8_t)a;
        axe->dir = wolf->dir;
        axe->state = PF_AXE_ATTACH;
        axe->visible = true;
        pf_wolf_update_axe(game, wolf);
        game->wolf_order[game->wolf_count++] = w;
        game->axe_order[game->axe_count++] = a;
    }
}

static bool pf_overlap(const pig_fury_axe_t *axe, const pig_fury_wolf_t *wolf) {
    return (axe->x < wolf->x + PF_WOLF_W) && (axe->x + PF_AXE_W > wolf->x) &&
           (axe->y < wolf->y + PF_WOLF_H) && (axe->y + PF_AXE_H > wolf->y);
}

static void pf_check_throw_hit(pig_fury_game_t *game) {
    uint8_t i;
    uint8_t j;

    for (i = 0u; i < game->axe_count; ++i) {
        pig_fury_axe_t *axe = &game->axes[game->axe_order[i]];

        if (axe->state != PF_AXE_THROW) {
            continue;
        }
        for (j = 0u; j < game->wolf_count; ++j) {
            pig_fury_wolf_t *wolf = &game->wolves[game->wolf_order[j]];

            if (!pf_overlap(axe, wolf) || (wolf->state >= PF_WOLF_KNOCKBACK)) {
                continue;
            }
            pf_play(game, pf_tones_axe_hit);
            pf_wolf_take_damage(game, wolf, PF_AXE_DAMAGE);
            axe->state = PF_AXE_FALL;
            return;
        }
    }
}

static void pf_check_pig_hit(pig_fury_game_t *game) {
    const pig_fury_pig_t *pig = &game->pig;
    uint8_t i;

    if (!pf_pig_hit_frame(game)) {
        return;
    }
    for (i = 0u; i < game->wolf_count; ++i) {
        pig_fury_wolf_t *wolf = &game->wolves[game->wolf_order[i]];
        bool in_range;

        if (pig->dir == PF_DIR_LEFT) {
            in_range =
                (wolf->x + PF_WOLF_W >= PF_PIG_X - PF_PIG_ATTACK_RANGE) && (wolf->x <= PF_PIG_X);
        } else {
            in_range = (wolf->x <= PF_PIG_X + PF_PIG_W + PF_PIG_ATTACK_RANGE) &&
                       (wolf->x + PF_WOLF_W >= PF_PIG_X + PF_PIG_W);
        }
        if (in_range) {
            pf_wolf_take_damage(
                game, wolf, (pig->axe != PIG_FURY_NO_AXE) ? PF_AXE_DAMAGE : PF_PIG_PUNCH_DAMAGE);
            return;
        }
    }
}

static void pf_check_wolf_hit(pig_fury_game_t *game) {
    pig_fury_pig_t *pig = &game->pig;
    uint8_t i;

    if (pig->hit_ticks > 0u) {
        return;
    }
    for (i = 0u; i < game->wolf_count; ++i) {
        if (!pf_wolf_hit_frame(&game->wolves[game->wolf_order[i]])) {
            continue;
        }
        pf_play(game, pf_tones_wolf_attack);
        pig->hit_ticks = PF_PIG_HIT_TICKS;
        if (!pig->hurt) {
            pig->hurt = true;
            pig->hp = (int8_t)(pig->hp - PF_WOLF_DAMAGE);
            if (pig->hp < 0) {
                pig->hp = 0;
            }
        }
        break;
    }
}

static void pf_play_tick(pig_fury_game_t *game) {
    uint8_t i;

    pf_spawn(game);
    pf_pig_update(game);

    for (i = 0u; i < game->wolf_count;) {
        const uint8_t index = game->wolf_order[i];

        pf_wolf_update(game, &game->wolves[index]);
        if (game->wolves[index].state == PF_WOLF_DELETE) {
            pf_wolf_reset(game, &game->wolves[index]);
            game->wolf_count--;
            memmove(&game->wolf_order[i], &game->wolf_order[i + 1u], game->wolf_count - i);
            game->score++;
        } else {
            ++i;
        }
    }
    for (i = 0u; i < game->axe_count;) {
        const uint8_t index = game->axe_order[i];

        pf_axe_update(&game->axes[index]);
        if (game->axes[index].state == PF_AXE_DELETE) {
            pf_axe_reset(&game->axes[index]);
            game->axe_count--;
            memmove(&game->axe_order[i], &game->axe_order[i + 1u], game->axe_count - i);
        } else {
            ++i;
        }
    }

    pf_check_throw_hit(game);
    pf_check_pig_hit(game);
    pf_check_wolf_hit(game);

    if (game->pig.hp <= 0) {
        game->screen = PIG_FURY_SCREEN_GAME_OVER;
        game->over_ms = 0u;
        pf_play(game, pf_tones_game_over);
    }
}

/*-------------------- Menu --------------------*/
static void pf_icons_init(pig_fury_icons_t *icons) {
    uint8_t i;

    memset(icons, 0, sizeof(*icons));
    icons->heart_ticks = PF_HEART_ACT_TICKS;
    for (i = 0u; i < PIG_FURY_ICON_COUNT; ++i) {
        icons->dot_x[i] = (int8_t)(i * 11u);
        icons->dot_target[i] = icons->dot_x[i];
        icons->dot_seq[i] = (uint8_t)(i * 10u);
    }
    icons->dot_arrived = 0x07u;
    icons->dot_idle = true;
    icons->dot_ticks = PF_DOT_IDLE_TICKS;
}

static void pf_icon_update(pig_fury_icons_t *icons, uint8_t item) {
    uint8_t i;

    if (item == PF_MENU_PLAY) {
        if (icons->heart_ticks == 0u) {
            if (!icons->heart_idle) {
                icons->heart_phase = (uint8_t)((icons->heart_phase + 1u) % PIG_FURY_ICON_COUNT);
            }
            if ((icons->heart_phase == 0u) && !icons->heart_idle) {
                icons->heart_idle = true;
                icons->heart_ticks = PF_HEART_IDLE_TICKS;
            } else {
                icons->heart_idle = false;
                icons->heart_ticks = PF_HEART_ACT_TICKS;
            }
        }
        if (!icons->heart_idle) {
            icons->heart_y[icons->heart_phase] =
                (int8_t)(icons->heart_y[icons->heart_phase] +
                         ((icons->heart_ticks > PF_HEART_ACT_TICKS / 2u) ? -2 : 2));
        }
        icons->heart_ticks--;
    } else if (item == PF_MENU_CONFIG) {
        for (i = 0u; i < PIG_FURY_ICON_COUNT; ++i) {
            if (icons->dot_x[i] < icons->dot_target[i]) {
                icons->dot_x[i]++;
            } else if (icons->dot_x[i] > icons->dot_target[i]) {
                icons->dot_x[i]--;
            }
            if (icons->dot_x[i] == icons->dot_target[i]) {
                icons->dot_arrived |= (uint8_t)(1u << i);
            }
        }
        if (icons->dot_arrived != 0x07u) {
            return;
        }
        if (!icons->dot_idle) {
            icons->dot_ticks = PF_DOT_IDLE_TICKS;
            icons->dot_idle = true;
        } else {
            icons->dot_ticks--;
        }
        if (icons->dot_ticks == 0u) {
            icons->dot_idle = false;
            icons->dot_arrived = 0u;
            for (i = 0u; i < PIG_FURY_ICON_COUNT; ++i) {
                int8_t next;

                do {
                    next = (int8_t)pf_dot_steps[pf_dot_seq[icons->dot_seq[i]]];
                    icons->dot_seq[i] = (uint8_t)((icons->dot_seq[i] + 1u) % PF_DOT_SEQ_COUNT);
                } while (next == icons->dot_x[i]);
                icons->dot_target[i] = next;
            }
        }
    }
}

static void pf_menu_tick(pig_fury_game_t *game) {
    if (--game->arrow_ticks == 0u) {
        game->arrow_visible = !game->arrow_visible;
        game->arrow_ticks = PF_ARROW_BLINK_TICKS;
    }
    pf_icon_update(&game->icons, game->menu_index);
    if (!game->menu_animating) {
        return;
    }
    if (game->menu_target != game->menu_index) {
        pf_icon_update(&game->icons, game->menu_target);
    }
    game->menu_offset = (int16_t)(game->menu_offset + PF_MENU_SLIDE_STEP);
    if (game->menu_offset >= PF_MENU_SLIDE) {
        game->menu_offset = 0;
        game->menu_animating = false;
        game->arrow_visible = true;
        game->arrow_ticks = PF_ARROW_BLINK_TICKS;
        game->menu_index = game->menu_target;
    }
}

static void pf_menu_input(pig_fury_game_t *game, uint8_t pressed) {
    if ((pressed & (GAME_INPUT_UP | GAME_INPUT_DOWN)) != 0u) {
        pf_play(game, pf_tones_scroll);
        if (game->menu_animating) {
            return;
        }
        if ((pressed & GAME_INPUT_UP) != 0u) {
            game->menu_slide = PF_DIR_LEFT;
            game->menu_target = (uint8_t)((game->menu_index + 1u) % PIG_FURY_MENU_ITEMS);
        } else {
            game->menu_slide = PF_DIR_RIGHT;
            game->menu_target =
                (uint8_t)((game->menu_index + PIG_FURY_MENU_ITEMS - 1u) % PIG_FURY_MENU_ITEMS);
        }
        game->menu_animating = true;
        game->menu_offset = 0;
    } else if (((pressed & GAME_INPUT_MODE) != 0u) && !game->menu_animating) {
        pf_play(game, pf_tones_select);
        if (game->menu_index == PF_MENU_PLAY) {
            pf_start_play(game);
        } else if (game->menu_index == PF_MENU_CONFIG) {
            game->screen = PIG_FURY_SCREEN_CONFIG;
            game->config_item = PF_CONFIG_MODE;
            game->value_visible = true;
            game->blink_ticks = PF_CONFIG_BLINK;
        } else {
            game->return_to_menu = true;
        }
    }
}

static void pf_config_input(pig_fury_game_t *game, uint8_t pressed) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        pf_play(game, pf_tones_config_scroll);
        game->config_item = (uint8_t)((game->config_item + PF_CONFIG_COUNT - 1u) % PF_CONFIG_COUNT);
    } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
        pf_play(game, pf_tones_config_scroll);
        game->config_item = (uint8_t)((game->config_item + 1u) % PF_CONFIG_COUNT);
    } else if ((pressed & GAME_INPUT_MODE) != 0u) {
        if (game->config_item == PF_CONFIG_MODE) {
            game->record.hard ^= 1u;
        } else if (game->config_item == PF_CONFIG_SOUND) {
            game->record.sound ^= 1u;
        } else {
            pf_record_write(game);
            game->screen = PIG_FURY_SCREEN_MENU;
        }
        pf_play(game, pf_tones_config_change);
        game->value_visible = true;
        game->blink_ticks = PF_CONFIG_BLINK;
    }
}

/*-------------------- Draw --------------------*/
static void pf_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h) {
    gfx_draw_bitmap_rows(x, y, bitmap, w, h, true);
}

/* Same forward mapping as the original drawBitmapRotate: every set pixel is turned about the
 * bitmap centre and rounded half away from zero. */
static void pf_draw_rotated(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h,
                            uint16_t degree) {
    const int16_t byte_width = (int16_t)((w + 7) >> 3);
    const int16_t cx = (int16_t)(w / 2);
    const int16_t cy = (int16_t)(h / 2);
    const uint16_t angle = (uint16_t)(degree % 360u);
    const uint16_t quarter = (uint16_t)(angle % 90u);
    int32_t s;
    int32_t c;
    int16_t sx;
    int16_t sy;

    switch (angle / 90u) {
        case 0u:
            s = pf_sin_q14[quarter / 5u];
            c = pf_sin_q14[(90u - quarter) / 5u];
            break;
        case 1u:
            s = pf_sin_q14[(90u - quarter) / 5u];
            c = -pf_sin_q14[quarter / 5u];
            break;
        case 2u:
            s = -pf_sin_q14[quarter / 5u];
            c = -pf_sin_q14[(90u - quarter) / 5u];
            break;
        default:
            s = -pf_sin_q14[(90u - quarter) / 5u];
            c = pf_sin_q14[quarter / 5u];
            break;
    }

    for (sy = 0; sy < h; ++sy) {
        const uint8_t *row = bitmap + sy * byte_width;

        for (sx = 0; sx < w; ++sx) {
            int32_t vx;
            int32_t vy;
            int16_t px;
            int16_t py;

            if ((row[sx >> 3] & (0x80u >> (sx & 7))) == 0u) {
                continue;
            }
            vx = (int32_t)(sx - cx) * c - (int32_t)(sy - cy) * s;
            vy = (int32_t)(sx - cx) * s + (int32_t)(sy - cy) * c;
            px = (int16_t)(x + cx + ((vx >= 0) ? ((vx + 8192) >> 14) : -((-vx + 8192) >> 14)));
            py = (int16_t)(y + cy + ((vy >= 0) ? ((vy + 8192) >> 14) : -((-vy + 8192) >> 14)));
            if ((px >= 0) && (px < PF_LCD_W) && (py >= 0) && (py < PF_LCD_H)) {
                gfx_draw_pixel((uint8_t)px, (uint8_t)py, true);
            }
        }
    }
}

static void pf_draw_axe(const pig_fury_axe_t *axe) {
    if (!axe->visible || (axe->state == PF_AXE_IDLE) || (axe->state == PF_AXE_DELETE)) {
        return;
    }
    pf_draw_rotated(axe->x, axe->y,
                    (axe->dir == PF_DIR_LEFT) ? pig_fury_axe_left : pig_fury_axe_right, PF_AXE_W,
                    PF_AXE_H, axe->rotation);
}

static void pf_draw_wolf(const pig_fury_wolf_t *wolf) {
    const uint8_t side = (wolf->dir == PF_DIR_LEFT) ? 0u : 1u;
    const uint8_t *bitmap;

    switch (wolf->state) {
        case PF_WOLF_MOVE:
            bitmap = pf_wolf_run[side][wolf->move_frame];
            break;
        case PF_WOLF_HIT:
            bitmap = (side == 0u) ? pig_fury_wolf_hit_left : pig_fury_wolf_hit_right;
            break;
        case PF_WOLF_ATTACK:
            bitmap = pf_wolf_atk[side][wolf->attack_frame];
            break;
        case PF_WOLF_KNOCKBACK:
            bitmap = (side == 0u) ? pig_fury_wolf_knockback_left : pig_fury_wolf_knockback_right;
            break;
        case PF_WOLF_DEAD:
            bitmap = pig_fury_wolf_dead;
            break;
        default:
            return;
    }
    pf_bitmap(wolf->x, wolf->y, bitmap, PF_WOLF_W, PF_WOLF_H);
}

static void pf_draw_pig(const pig_fury_game_t *game) {
    const pig_fury_pig_t *pig = &game->pig;
    const uint8_t side = (pig->dir == PF_DIR_LEFT) ? 0u : 1u;
    const uint8_t *bitmap = NULL;
    int8_t i;

    if ((pig->hit_ticks > 0u) && ((pig->hit_ticks % 2u) == 0u)) {
        return;
    }
    switch (pig->attack) {
        case PF_ATTACK_NONE:
            if (pig->state == PF_PIG_JUMP) {
                bitmap = pig_fury_pig_jump;
            } else if (pig->state == PF_PIG_FALL) {
                bitmap = pig_fury_pig_fall;
            } else {
                bitmap = (side == 0u) ? pig_fury_pig_idle_left : pig_fury_pig_idle_right;
            }
            break;
        case PF_ATTACK_PUNCH_1:
        case PF_ATTACK_PUNCH_2:
        case PF_ATTACK_PUNCH_3:
            bitmap = pf_pig_punch[pig->attack - PF_ATTACK_PUNCH_1][side];
            break;
        case PF_ATTACK_PICKUP:
            bitmap = pf_pig_punch[2][side];
            break;
        case PF_ATTACK_JUMP_KICK:
            bitmap = (side == 0u) ? pig_fury_pig_kick_left : pig_fury_pig_kick_right;
            break;
        case PF_ATTACK_THROW:
            bitmap = (side == 0u) ? pig_fury_pig_atk_throw_left : pig_fury_pig_atk_throw_right;
            break;
        default:
            break;
    }
    if (bitmap != NULL) {
        pf_bitmap(PF_PIG_X, pig->y, bitmap, PF_PIG_W, PF_PIG_H);
    }
    for (i = 0; i < pig->hp; ++i) {
        pf_bitmap((int16_t)(2 + i * (PF_HEART_W + 1)), 1, pig_fury_heart, PF_HEART_W, PF_HEART_H);
    }
}

static void pf_draw_play(const pig_fury_game_t *game) {
    uint8_t i;

    pf_draw_pig(game);
    for (i = 0u; i < game->wolf_count; ++i) {
        pf_draw_wolf(&game->wolves[game->wolf_order[i]]);
    }
    for (i = 0u; i < game->axe_count; ++i) {
        pf_draw_axe(&game->axes[game->axe_order[i]]);
    }
    gfx_draw_text_at(60, -1, "score: ", 1u, true);
    gfx_draw_number_at(102, 0, game->score, 1u, true);
}

static void pf_draw_menu_item(const pig_fury_game_t *game, uint8_t item, int16_t x) {
    const pig_fury_icons_t *icons = &game->icons;
    uint8_t i;

    if (item == PF_MENU_PLAY) {
        pf_bitmap(x, PF_MENU_Y, pig_fury_menu_gameplay, PF_MENU_W, PF_MENU_H);
        for (i = 0u; i < PIG_FURY_ICON_COUNT; ++i) {
            pf_bitmap((int16_t)(x + 32 + i * 10), (int16_t)(PF_MENU_Y + 4 + icons->heart_y[i]),
                      pig_fury_heart, PF_HEART_W, PF_HEART_H);
        }
    } else if (item == PF_MENU_CONFIG) {
        pf_bitmap(x, PF_MENU_Y, pig_fury_menu_config, PF_MENU_W, PF_MENU_H);
        for (i = 0u; i < PIG_FURY_ICON_COUNT; ++i) {
            const int16_t line_x = (int16_t)(x + 42);
            const int16_t line_y = (int16_t)(PF_MENU_Y + i * 4);

            gfx_draw_line(line_x, line_y, (int16_t)(line_x + PF_DOT_LINE_W), line_y, true);
            gfx_draw_round_rect((int16_t)(line_x + icons->dot_x[i]), (int16_t)(line_y - 1), 3, 3, 0,
                                true);
        }
    } else {
        pf_bitmap((int16_t)(x + 20), (int16_t)(PF_MENU_Y + 4), pig_fury_menu_config_exit_black,
                  PF_CONFIG_ICON_W, PF_CONFIG_ICON_H);
        gfx_draw_text_at((int16_t)(x + 6), (int16_t)(PF_MENU_Y + 22), "EXIT", 2u, true);
    }
}

static void pf_draw_menu(const pig_fury_game_t *game) {
    if (!game->menu_animating) {
        if (game->arrow_visible) {
            pf_bitmap(120, PF_LCD_H / 2, pig_fury_menu_arrow_left, PF_ARROW_W, PF_ARROW_H);
            pf_bitmap(0, PF_LCD_H / 2, pig_fury_menu_arrow_right, PF_ARROW_W, PF_ARROW_H);
        }
        pf_draw_menu_item(game, game->menu_index, PF_MENU_X);
        return;
    }
    if (game->menu_slide == PF_DIR_LEFT) {
        pf_draw_menu_item(game, game->menu_index, (int16_t)(PF_MENU_X - game->menu_offset));
        pf_draw_menu_item(game, game->menu_target, (int16_t)(PF_LCD_W - game->menu_offset));
    } else {
        pf_draw_menu_item(game, game->menu_index, (int16_t)(PF_MENU_X + game->menu_offset));
        pf_draw_menu_item(game, game->menu_target, (int16_t)(game->menu_offset - PF_MENU_W));
    }
}

static void pf_draw_text_centered(int16_t y, const uint8_t *bitmap, int16_t w) {
    pf_bitmap((int16_t)(40 + (PF_LCD_W - 40 - w) / 2), y, bitmap, w, PF_CONFIG_TEXT_H);
}

static void pf_draw_config(const pig_fury_game_t *game) {
    int16_t y = PF_CONFIG_BOX_Y;
    uint8_t i;

    gfx_draw_line(33, 0, 33, PF_LCD_H, true);
    for (i = 0u; i < PF_CONFIG_COUNT; ++i) {
        pf_bitmap(PF_CONFIG_BOX_X + 1, (int16_t)(y + 1),
                  (i == game->config_item) ? pf_config_white[i] : pf_config_black[i],
                  PF_CONFIG_ICON_W, PF_CONFIG_ICON_H);
        gfx_draw_rect(PF_CONFIG_BOX_X, (uint8_t)y, PF_CONFIG_BOX_W, PF_CONFIG_BOX_H, true);
        y = (int16_t)(y + PF_CONFIG_BOX_H + PF_CONFIG_BOX_GAP);
    }

    if (game->config_item == PF_CONFIG_MODE) {
        pf_draw_text_centered(20, pig_fury_config_gamemode, 67);
        if (game->value_visible) {
            if (game->record.hard != 0u) {
                pf_draw_text_centered(35, pig_fury_config_gamemode_hard, 31);
            } else {
                pf_draw_text_centered(35, pig_fury_config_gamemode_normal, 48);
            }
        }
    } else if (game->config_item == PF_CONFIG_SOUND) {
        pf_draw_text_centered(20, pig_fury_config_gamesound, 74);
        if (game->value_visible) {
            if (game->record.sound != 0u) {
                pf_draw_text_centered(35, pig_fury_config_gamesound_on, 15);
            } else {
                pf_draw_text_centered(35, pig_fury_config_gamesound_off, 23);
            }
        }
    } else {
        pf_draw_text_centered(30, pig_fury_config_exit, 80);
    }
}

static void pf_draw_game_over(const pig_fury_game_t *game) {
    pf_bitmap((PF_LCD_W - 125) / 2, 5, pig_fury_gameover, 125, 19);
    pf_bitmap(25, 40, pig_fury_head_wolf, 27, 18);
    gfx_draw_text_at(67, 41, "X", 2u, true);
    gfx_draw_number_at(91, 41, game->score, 2u, true);
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void pig_fury_game_init(void *context, uint32_t seed) {
    pig_fury_game_t *game = (pig_fury_game_t *)context;

    if (game == NULL) {
        return;
    }
    memset(game, 0, sizeof(*game));
    audio_player_init(&game->audio);
    game->random_state = (seed == 0u) ? 0x70696766u : seed;
    pf_record_read(game);
    pf_icons_init(&game->icons);
    game->arrow_visible = true;
    game->arrow_ticks = PF_ARROW_BLINK_TICKS;
    game->screen = PIG_FURY_SCREEN_MENU;
    pf_play(game, pf_tones_intro);
}

void pig_fury_game_deinit(void *context) {
    pig_fury_game_t *game = (pig_fury_game_t *)context;

    if (game != NULL) {
        audio_stop(&game->audio);
    }
}

void pig_fury_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms) {
    pig_fury_game_t *game = (pig_fury_game_t *)context;
    uint8_t pressed;

    if (game == NULL) {
        return;
    }
    pressed = (uint8_t)(input_state & ~game->input_previous);
    game->input_previous = input_state;
    audio_update(&game->audio, elapsed_ms);
    game->random_state ^= elapsed_ms;

    switch (game->screen) {
        case PIG_FURY_SCREEN_MENU:
            pf_menu_input(game, pressed);
            break;
        case PIG_FURY_SCREEN_CONFIG:
            pf_config_input(game, pressed);
            break;
        case PIG_FURY_SCREEN_PLAY:
            if ((pressed & GAME_INPUT_MODE) != 0u) {
                if (game->pig.state != PF_PIG_FALL) {
                    game->pig.state = PF_PIG_JUMP;
                }
            }
            if ((pressed & GAME_INPUT_UP) != 0u) {
                if (!pf_pig_try_pickup(game)) {
                    pf_pig_attack(game, PF_DIR_RIGHT);
                }
            } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
                if (!pf_pig_try_pickup(game)) {
                    pf_pig_attack(game, PF_DIR_LEFT);
                }
            }
            break;
        case PIG_FURY_SCREEN_GAME_OVER:
        default:
            game->over_ms = (uint16_t)(game->over_ms + elapsed_ms);
            if (game->over_ms >= PF_GAME_OVER_MS) {
                game->screen = PIG_FURY_SCREEN_MENU;
            }
            break;
    }

    game->tick_ms = (uint16_t)(game->tick_ms + elapsed_ms);
    while (game->tick_ms >= PF_TICK_MS) {
        game->tick_ms = (uint16_t)(game->tick_ms - PF_TICK_MS);
        if (game->screen == PIG_FURY_SCREEN_PLAY) {
            pf_play_tick(game);
        } else if (game->screen == PIG_FURY_SCREEN_MENU) {
            pf_menu_tick(game);
        } else if (game->screen == PIG_FURY_SCREEN_CONFIG) {
            if (game->blink_ticks > 0u) {
                game->blink_ticks--;
            }
            if (game->blink_ticks == 0u) {
                game->value_visible = !game->value_visible;
                game->blink_ticks = PF_CONFIG_BLINK;
            }
        }
    }
}

void pig_fury_game_draw(const void *context) {
    const pig_fury_game_t *game = (const pig_fury_game_t *)context;

    gfx_clear();
    if (game == NULL) {
        return;
    }
    switch (game->screen) {
        case PIG_FURY_SCREEN_MENU:
            pf_draw_menu(game);
            break;
        case PIG_FURY_SCREEN_CONFIG:
            pf_draw_config(game);
            break;
        case PIG_FURY_SCREEN_GAME_OVER:
            pf_draw_game_over(game);
            break;
        case PIG_FURY_SCREEN_PLAY:
        default:
            pf_draw_play(game);
            break;
    }
}

bool pig_fury_game_wants_menu(const void *context) {
    const pig_fury_game_t *game = (const pig_fury_game_t *)context;

    return (game != NULL) && game->return_to_menu;
}
