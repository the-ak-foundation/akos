/**
 ******************************************************************************
 * @file    cat_dog_game.c
 * @brief   Cat vs Dog Fight game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

/*
 * Port of Cat vs Dog Fight (https://github.com/caotrongphuoc/cat-dog-fight, MIT, Copyright (c)
 * 2022 AK Foundation). The original runs every object as an AK task driven by a 50 ms tick; here
 * the same object logic runs in one 50 ms game tick. The 2-player mode of the original needs an
 * nRF24 radio, which the AK Embedded Base Kit v3 does not have, so only the 1-player mode
 * (the cat against the computer dog) is ported.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "cat_dog_game.h"

#include <stddef.h>
#include <string.h>

#include "cat_dog_bitmap.h"
#include "eeprom.h"
#include "game_input.h"
#include "graphics.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/

/* Screen */
#define CD_LCD_WIDTH (128)
#define CD_CHAR_W    (6)

/* Timing */
#define CD_TICK_MS           (50u)
#define CD_EXIT_MS           (2000u)
#define CD_CPU_THINK_MS      (800u)

/* Match */
#define CD_GROUND_Y      (63)
#define CD_ANGLE_MIN     (15u)
#define CD_ANGLE_MAX     (75u)
#define CD_ANGLE_STEP    (5u)
#define CD_ANGLE_DEFAULT (45u)
#define CD_HIT_DAMAGE    (20u)

/* Players: the player is the cat, the computer is the dog */
#define CAT_W          (18)
#define CAT_H          (18)
#define CAT_X          (2)
#define CAT_Y          (CD_GROUND_Y - CAT_H)
#define DOG_W          (18)
#define DOG_H          (17)
#define DOG_X          (CD_LCD_WIDTH - DOG_W - 2)
#define DOG_Y          (CD_GROUND_Y - DOG_H)
#define PLAYER_HP_MAX  (100u)
#define HAND_OFFSET_Y  (4)
#define HIT_TICKS      (12u)
#define HIT_SHAKE      (1)

/* Border wall */
#define BORDER_W            (6)
#define BORDER_H            (26)
#define BORDER_X            ((CD_LCD_WIDTH - BORDER_W) / 2)
#define BORDER_Y            (CD_GROUND_Y - BORDER_H)
#define BORDER_BRICK_H      (4)
#define BORDER_HIT_TICKS    (10u)
#define BORDER_DUST_W       (7)
#define BORDER_DUST_H       (5)

/* Wind */
#define WIND_SPEED_MAX (5)

/* Power */
#define POWER_VALUE_MAX (100u)
#define POWER_STEP      (4u)

/* Missile (fixed point, 8 fractional bits) */
#define MISSILE_FIXED_SHIFT       (8)
#define MISSILE_GRAVITY           (64)
#define MISSILE_SPEED_MIN         (512)
#define MISSILE_SPEED_MAX         (1664)
#define MISSILE_WIND_FORCE        (4)
#define MISSILE_PREDICT_TICKS_MAX (200u)
#define MISSILE_FISH_W            (8)
#define MISSILE_FISH_H            (5)
#define MISSILE_BONE_W            (9)
#define MISSILE_BONE_H            (4)

/* Computer */
#define CPU_ANGLE_MIN        (45u)
#define CPU_ANGLE_MAX        (70u)
#define CPU_POWER_STEP       (5u)
#define CPU_POWER_ERROR_EASY (30)
#define CPU_POWER_ERROR_HARD (16)

/* HUD */
#define HUD_HP_BAR_W        (44)
#define HUD_HP_BAR_H        (5)
#define HUD_DOG_HP_BAR_X    (CD_LCD_WIDTH - HUD_HP_BAR_W)
#define HUD_TURN_MARK_Y     (HUD_HP_BAR_H + 2)
#define HUD_TURN_MARK_SIZE  (2)
#define HUD_WIND_X          (CD_LCD_WIDTH / 2)
#define HUD_WIND_Y          (2)
#define HUD_WIND_STEP       (3)
#define HUD_WIND_HEAD       (2)
#define HUD_WIND_TEXT_X     (HUD_WIND_X - 2)
#define HUD_WIND_TEXT_Y     (HUD_WIND_Y + HUD_WIND_HEAD + 3)
#define HUD_POWER_OFFSET_Y  (6)
#define HUD_POWER_H         (4)
#define HUD_AIM_LENGTH      (10)
#define HUD_STAR_W          (7)
#define HUD_STAR_H          (7)
#define HUD_STAR_GAP        (2)

/* EEPROM: same address and magic as the standalone game ("cdft") */
#define CD_EEPROM_RECORD_ADDR (0x0200u)
#define CD_EEPROM_MAGIC       (0x63646674u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/

enum {
    MATCH_STATE_OFF = 0,
    MATCH_STATE_PLAY,
    MATCH_STATE_OVER,
};

enum {
    MATCH_TURN_CAT = 0,
    MATCH_TURN_DOG,
};

enum {
    MATCH_LEVEL_EASY = 0,
    MATCH_LEVEL_HARD,
};

enum {
    MATCH_PHASE_AIM = 0,
    MATCH_PHASE_FLY,
};

enum {
    MISSILE_TYPE_FISH = 0,
    MISSILE_TYPE_BONE,
};

enum {
    MISSILE_STATE_IDLE = 0,
    MISSILE_STATE_FLY,
};

enum {
    MISSILE_RESULT_NONE = 0,
    MISSILE_RESULT_HIT_CAT,
    MISSILE_RESULT_HIT_DOG,
    MISSILE_RESULT_HIT_BORDER,
    MISSILE_RESULT_MISS,
};

enum {
    POWER_STATE_IDLE = 0,
    POWER_STATE_CHARGE,
    POWER_STATE_LOCKED,
};

enum {
    MENU_ITEM_ONE_PLAYER = 0,
    MENU_ITEM_LEVEL,
    MENU_ITEM_SOUND,
    MENU_ITEM_EXIT,
    MENU_ITEM_NUMBER,
};

typedef struct __attribute__((packed)) {
    uint32_t magic_number;
    cat_dog_record_t data;
    uint8_t check_sum;
} cat_dog_record_eeprom_t;

/*==================================================================================================
*                                       LOCAL CONSTANTS
==================================================================================================*/

static const int16_t cd_cos_table[] = {247, 241, 232, 222, 210, 196, 181,
                                       165, 147, 128, 108, 88,  66};

static const Tone_TypeDef cd_tones_wall[] = {{2000, 10}, {0, 0}};

static const char *const cd_menu_item_name[MENU_ITEM_NUMBER] = {
    "<< 1 Player >>",
    "<<Level:EASY>>",
    "<<Sound: ON>>",
    "<< Exit >>",
};

/*==================================================================================================
*                                       LOCAL FUNCTIONS
==================================================================================================*/

/*----------------------------------------------------------------------------------------------
 * Helpers
 *--------------------------------------------------------------------------------------------*/
static uint32_t cd_random(cat_dog_game_t *game) {
    uint32_t value = game->random_state;

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random_state = (value == 0u) ? 0x63646674u : value;
    return game->random_state;
}

static void cd_sound(cat_dog_game_t *game, const Tone_TypeDef *sequence) {
    if (game->record.silent == 0u) {
        audio_play_sequence(&game->audio, sequence);
    }
}

static int16_t cd_cos(uint8_t angle) {
    return cd_cos_table[(angle - CD_ANGLE_MIN) / CD_ANGLE_STEP];
}

static int16_t cd_sin(uint8_t angle) {
    return cd_cos((uint8_t)(90u - angle));
}

static uint8_t cd_digits(uint16_t value) {
    uint8_t digits = 1u;

    while (value >= 10u) {
        value = (uint16_t)(value / 10u);
        digits++;
    }
    return digits;
}

/*----------------------------------------------------------------------------------------------
 * EEPROM
 *--------------------------------------------------------------------------------------------*/
static uint8_t cd_checksum(const uint8_t *data, uint32_t size) {
    uint8_t check_sum = 0u;

    for (uint32_t index = 0u; index < size; index++) {
        check_sum = (uint8_t)(check_sum + data[index]);
    }
    return check_sum;
}

static void cd_record_read(cat_dog_game_t *game) {
    cat_dog_record_eeprom_t record;
    const uint32_t size = sizeof(uint32_t) + sizeof(cat_dog_record_t);

    if (eeprom_read(CD_EEPROM_RECORD_ADDR, &record, sizeof(record)) &&
        (record.magic_number == CD_EEPROM_MAGIC) &&
        (record.check_sum == cd_checksum((const uint8_t *)&record, size))) {
        game->record = record.data;
        return;
    }
    memset(&game->record, 0, sizeof(game->record));
}

static void cd_record_write(const cat_dog_game_t *game) {
    cat_dog_record_eeprom_t record;

    memset(&record, 0, sizeof(record));
    record.magic_number = CD_EEPROM_MAGIC;
    record.data = game->record;
    record.check_sum =
        cd_checksum((const uint8_t *)&record, sizeof(uint32_t) + sizeof(cat_dog_record_t));
    (void)eeprom_write(CD_EEPROM_RECORD_ADDR, &record, sizeof(record));
}

/*----------------------------------------------------------------------------------------------
 * Missile
 *--------------------------------------------------------------------------------------------*/
static bool cd_overlap(int16_t x, int16_t y, int16_t w, int16_t h, int16_t rx, int16_t ry,
                       int16_t rw, int16_t rh) {
    return (x < rx + rw) && (rx < x + w) && (y < ry + rh) && (ry < y + h);
}

static void cd_missile_launch(const cat_dog_game_t *game, cat_dog_missile_t *missile,
                              uint8_t thrower, uint8_t angle, uint8_t power_value) {
    int32_t speed = MISSILE_SPEED_MIN +
                    (int32_t)(MISSILE_SPEED_MAX - MISSILE_SPEED_MIN) * power_value /
                        (int32_t)POWER_VALUE_MAX;

    if (thrower == MATCH_TURN_CAT) {
        missile->type = MISSILE_TYPE_FISH;
        missile->x = (int32_t)(game->cat.x + CAT_W) << MISSILE_FIXED_SHIFT;
        missile->y = (int32_t)(game->cat.y + HAND_OFFSET_Y) << MISSILE_FIXED_SHIFT;
        missile->vx = (speed * cd_cos(angle)) >> MISSILE_FIXED_SHIFT;
    } else {
        missile->type = MISSILE_TYPE_BONE;
        missile->x = (int32_t)(game->dog.x - MISSILE_BONE_W) << MISSILE_FIXED_SHIFT;
        missile->y = (int32_t)(game->dog.y + HAND_OFFSET_Y) << MISSILE_FIXED_SHIFT;
        missile->vx = -((speed * cd_cos(angle)) >> MISSILE_FIXED_SHIFT);
    }
    missile->vy = -((speed * cd_sin(angle)) >> MISSILE_FIXED_SHIFT);
    missile->state = MISSILE_STATE_FLY;
    missile->result = MISSILE_RESULT_NONE;
}

static uint8_t cd_missile_check(const cat_dog_game_t *game, uint8_t type, int16_t x, int16_t y,
                                int16_t w, int16_t h) {
    if (cd_overlap(x, y, w, h, BORDER_X, BORDER_Y, BORDER_W, BORDER_H)) {
        return MISSILE_RESULT_HIT_BORDER;
    }
    if ((type == MISSILE_TYPE_FISH) &&
        cd_overlap(x, y, w, h, game->dog.x, game->dog.y, DOG_W, DOG_H)) {
        return MISSILE_RESULT_HIT_DOG;
    }
    if ((type == MISSILE_TYPE_BONE) &&
        cd_overlap(x, y, w, h, game->cat.x, game->cat.y, CAT_W, CAT_H)) {
        return MISSILE_RESULT_HIT_CAT;
    }
    if ((y + h >= CD_GROUND_Y) || (x + w < 0) || (x > CD_LCD_WIDTH)) {
        return MISSILE_RESULT_MISS;
    }
    return MISSILE_RESULT_NONE;
}

static uint8_t cd_missile_step(const cat_dog_game_t *game, cat_dog_missile_t *missile) {
    bool fish = (missile->type == MISSILE_TYPE_FISH);

    missile->vx += (int32_t)game->wind * MISSILE_WIND_FORCE;
    missile->vy += MISSILE_GRAVITY;
    missile->x += missile->vx;
    missile->y += missile->vy;
    return cd_missile_check(game, missile->type, (int16_t)(missile->x >> MISSILE_FIXED_SHIFT),
                            (int16_t)(missile->y >> MISSILE_FIXED_SHIFT),
                            fish ? MISSILE_FISH_W : MISSILE_BONE_W,
                            fish ? MISSILE_FISH_H : MISSILE_BONE_H);
}

static uint8_t cd_missile_predict(const cat_dog_game_t *game, uint8_t thrower, uint8_t angle,
                                  uint8_t power_value) {
    cat_dog_missile_t missile;

    cd_missile_launch(game, &missile, thrower, angle, power_value);
    for (uint16_t tick = 0u; tick < MISSILE_PREDICT_TICKS_MAX; tick++) {
        uint8_t result = cd_missile_step(game, &missile);

        if (result != MISSILE_RESULT_NONE) {
            return result;
        }
    }
    return MISSILE_RESULT_MISS;
}

/*----------------------------------------------------------------------------------------------
 * Match
 *--------------------------------------------------------------------------------------------*/
static void cd_wind_change(cat_dog_game_t *game) {
    game->wind = (int8_t)((int32_t)(cd_random(game) % (2u * WIND_SPEED_MAX + 1u)) - WIND_SPEED_MAX);
}

static void cd_power_setup(cat_dog_game_t *game) {
    game->power.state = POWER_STATE_IDLE;
    game->power.value = 0u;
    game->power.rising = true;
}

/* Find the widest power window that hits at one of the angles, then aim for its middle with an
 * error that depends on the level. */
static void cd_cpu_plan(cat_dog_game_t *game) {
    uint8_t target = (game->turn == MATCH_TURN_CAT) ? MISSILE_RESULT_HIT_DOG
                                                     : MISSILE_RESULT_HIT_CAT;
    uint8_t best_width = 0u;
    int16_t error;
    int16_t value;

    game->cpu.angle = CD_ANGLE_DEFAULT;
    game->cpu.hit_from = POWER_VALUE_MAX / 2u;
    game->cpu.hit_to = POWER_VALUE_MAX / 2u;
    for (uint8_t angle = CPU_ANGLE_MIN; angle <= CPU_ANGLE_MAX;
         angle = (uint8_t)(angle + CD_ANGLE_STEP)) {
        int16_t run_from = -1;

        for (uint8_t power = 0u; power <= POWER_VALUE_MAX;
             power = (uint8_t)(power + CPU_POWER_STEP)) {
            bool hit = (cd_missile_predict(game, game->turn, angle, power) == target);
            bool run_ends;

            if (hit && (run_from < 0)) {
                run_from = power;
            }
            run_ends = !hit || ((power + CPU_POWER_STEP) > POWER_VALUE_MAX);
            if ((run_from >= 0) && run_ends) {
                uint8_t run_to = hit ? power : (uint8_t)(power - CPU_POWER_STEP);
                uint8_t width = (uint8_t)(run_to - run_from + CPU_POWER_STEP);

                if (width > best_width) {
                    best_width = width;
                    game->cpu.angle = angle;
                    game->cpu.hit_from = (uint8_t)run_from;
                    game->cpu.hit_to = run_to;
                }
                run_from = -1;
            }
        }
    }
    error = (game->record.level == MATCH_LEVEL_HARD) ? CPU_POWER_ERROR_HARD
                                                      : CPU_POWER_ERROR_EASY;
    value = (int16_t)((game->cpu.hit_from + game->cpu.hit_to) / 2 +
                      (int16_t)(cd_random(game) % (uint32_t)(2 * error + 1)) - error);
    game->cpu.power = (value < 0) ? 0u
                                  : ((value > (int16_t)POWER_VALUE_MAX) ? (uint8_t)POWER_VALUE_MAX
                                                                        : (uint8_t)value);
}

static void cd_cpu_turn(cat_dog_game_t *game) {
    if ((game->match_state != MATCH_STATE_PLAY) || (game->turn != MATCH_TURN_DOG)) {
        return;
    }
    cd_cpu_plan(game);
    game->dog.angle = game->cpu.angle;
    game->cpu_thinking = true;
    game->cpu_think_ms = 0u;
}

static void cd_throw(cat_dog_game_t *game) {
    if ((game->match_state != MATCH_STATE_PLAY) || (game->phase != MATCH_PHASE_AIM)) {
        return;
    }
    game->phase = MATCH_PHASE_FLY;
    cd_sound(game, tones_click);
    cd_missile_launch(game, &game->missile, game->turn,
                      (game->turn == MATCH_TURN_CAT) ? game->cat.angle : game->dog.angle,
                      game->power.value);
}

static void cd_next_turn(cat_dog_game_t *game) {
    if ((game->cat.hp == 0u) || (game->dog.hp == 0u)) {
        game->match_state = MATCH_STATE_OVER;
        game->winner = (game->cat.hp == 0u) ? MATCH_TURN_DOG : MATCH_TURN_CAT;
        if (game->winner == MATCH_TURN_CAT) {
            game->record.cat_wins++;
        } else {
            game->record.dog_wins++;
        }
        cd_record_write(game);
        cd_sound(game, (game->winner == MATCH_TURN_CAT) ? tones_highscore : tones_lowscore);
        game->over_ms = 0u;
        return;
    }
    game->turn = (game->turn == MATCH_TURN_CAT) ? MATCH_TURN_DOG : MATCH_TURN_CAT;
    game->phase = MATCH_PHASE_AIM;
    cd_power_setup(game);
    cd_cpu_turn(game);
}

static void cd_player_hit(cat_dog_player_t *player) {
    player->hp = (player->hp > CD_HIT_DAMAGE) ? (uint8_t)(player->hp - CD_HIT_DAMAGE) : 0u;
    player->hit_ticks = HIT_TICKS;
}

static void cd_missile_run(cat_dog_game_t *game) {
    cat_dog_missile_t *missile = &game->missile;

    if (missile->state != MISSILE_STATE_FLY) {
        return;
    }
    missile->result = cd_missile_step(game, missile);
    if (missile->result == MISSILE_RESULT_NONE) {
        return;
    }
    missile->state = MISSILE_STATE_IDLE;
    switch (missile->result) {
        case MISSILE_RESULT_HIT_CAT:
            cd_sound(game, tones_bang);
            cd_player_hit(&game->cat);
            break;
        case MISSILE_RESULT_HIT_DOG:
            cd_sound(game, tones_bang);
            cd_player_hit(&game->dog);
            break;
        case MISSILE_RESULT_HIT_BORDER: {
            int16_t y = (int16_t)(missile->y >> MISSILE_FIXED_SHIFT);

            cd_sound(game, cd_tones_wall);
            game->border.hit_x = (missile->type == MISSILE_TYPE_FISH)
                                     ? (int16_t)(BORDER_X - BORDER_DUST_W / 2)
                                     : (int16_t)(BORDER_X + BORDER_W - BORDER_DUST_W / 2);
            game->border.hit_y = (y < BORDER_Y) ? (int16_t)(BORDER_Y - BORDER_DUST_H) : y;
            game->border.hit_ticks = BORDER_HIT_TICKS;
            break;
        }
        default:
            break;
    }

    /* Turn end */
    if ((game->match_state != MATCH_STATE_PLAY) || (game->phase != MATCH_PHASE_FLY)) {
        return;
    }
    if ((game->cat.hp != 0u) && (game->dog.hp != 0u)) {
        cd_wind_change(game);
    }
    cd_next_turn(game);
}

static void cd_power_run(cat_dog_game_t *game) {
    cat_dog_power_t *power = &game->power;

    if (power->state != POWER_STATE_CHARGE) {
        return;
    }
    if (power->rising) {
        power->value = (uint8_t)(power->value + POWER_STEP);
        if (power->value >= POWER_VALUE_MAX) {
            power->value = POWER_VALUE_MAX;
            power->rising = false;
        }
    } else {
        power->value = (power->value > POWER_STEP) ? (uint8_t)(power->value - POWER_STEP) : 0u;
        if (power->value == 0u) {
            power->rising = true;
        }
    }
}

static void cd_tick(cat_dog_game_t *game) {
    cd_power_run(game);
    cd_missile_run(game);
    if (game->cat.hit_ticks > 0u) {
        game->cat.hit_ticks--;
    }
    if (game->dog.hit_ticks > 0u) {
        game->dog.hit_ticks--;
    }
    if (game->border.hit_ticks > 0u) {
        game->border.hit_ticks--;
    }
}

static void cd_start_match(cat_dog_game_t *game) {
    game->cat.x = CAT_X;
    game->cat.y = CAT_Y;
    game->cat.hp = PLAYER_HP_MAX;
    game->cat.angle = CD_ANGLE_DEFAULT;
    game->cat.hit_ticks = 0u;
    game->dog.x = DOG_X;
    game->dog.y = DOG_Y;
    game->dog.hp = PLAYER_HP_MAX;
    game->dog.angle = CD_ANGLE_DEFAULT;
    game->dog.hit_ticks = 0u;
    memset(&game->border, 0, sizeof(game->border));
    memset(&game->missile, 0, sizeof(game->missile));
    cd_power_setup(game);
    cd_wind_change(game);

    game->match_state = MATCH_STATE_PLAY;
    game->turn = MATCH_TURN_CAT;
    game->phase = MATCH_PHASE_AIM;
    game->winner = MATCH_TURN_CAT;
    game->cpu_thinking = false;
    game->tick_ms = 0u;
    game->screen = CAT_DOG_SCREEN_PLAY;
    cd_sound(game, tones_lets_go);
}

static void cd_enter_menu(cat_dog_game_t *game) {
    game->match_state = MATCH_STATE_OFF;
    game->phase = MATCH_PHASE_AIM;
    game->cpu_thinking = false;
    game->menu_item = MENU_ITEM_ONE_PLAYER;
    game->screen = CAT_DOG_SCREEN_MENU;
}

/*----------------------------------------------------------------------------------------------
 * Input
 *--------------------------------------------------------------------------------------------*/
static void cd_menu_input(cat_dog_game_t *game, uint8_t pressed) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        game->menu_item = (game->menu_item == 0u) ? (uint8_t)(MENU_ITEM_NUMBER - 1u)
                                                  : (uint8_t)(game->menu_item - 1u);
        cd_sound(game, tones_click);
    } else if ((pressed & GAME_INPUT_DOWN) != 0u) {
        game->menu_item = (uint8_t)((game->menu_item + 1u) % MENU_ITEM_NUMBER);
        cd_sound(game, tones_click);
    } else if ((pressed & GAME_INPUT_MODE) != 0u) {
        cd_sound(game, tones_click);
        switch (game->menu_item) {
            case MENU_ITEM_ONE_PLAYER:
                cd_start_match(game);
                break;
            case MENU_ITEM_LEVEL:
                game->record.level =
                    (game->record.level == MATCH_LEVEL_EASY) ? MATCH_LEVEL_HARD : MATCH_LEVEL_EASY;
                cd_record_write(game);
                break;
            case MENU_ITEM_SOUND:
                game->record.silent = (game->record.silent != 0u) ? 0u : 1u;
                cd_record_write(game);
                if (game->record.silent != 0u) {
                    audio_stop(&game->audio);
                }
                break;
            case MENU_ITEM_EXIT:
            default:
                game->return_to_menu = true;
                break;
        }
    }
}

static void cd_play_input(cat_dog_game_t *game, uint8_t input_state, uint8_t pressed,
                          uint8_t released) {
    bool can_aim = (game->match_state == MATCH_STATE_PLAY) &&
                   (game->phase == MATCH_PHASE_AIM) && (game->turn == MATCH_TURN_CAT);

    /* Pressing Up and Down together leaves the match. */
    if (((pressed & (GAME_INPUT_UP | GAME_INPUT_DOWN)) != 0u) &&
        ((input_state & (GAME_INPUT_UP | GAME_INPUT_DOWN)) ==
         (GAME_INPUT_UP | GAME_INPUT_DOWN))) {
        cd_enter_menu(game);
        return;
    }
    if (can_aim && ((pressed & GAME_INPUT_UP) != 0u) &&
        ((game->cat.angle + CD_ANGLE_STEP) <= CD_ANGLE_MAX)) {
        game->cat.angle = (uint8_t)(game->cat.angle + CD_ANGLE_STEP);
    }
    if (can_aim && ((pressed & GAME_INPUT_DOWN) != 0u) &&
        (game->cat.angle >= (CD_ANGLE_MIN + CD_ANGLE_STEP))) {
        game->cat.angle = (uint8_t)(game->cat.angle - CD_ANGLE_STEP);
    }
    /* Hold Mode to charge the throw, release it to throw. */
    if (can_aim && ((pressed & GAME_INPUT_MODE) != 0u) &&
        (game->power.state == POWER_STATE_IDLE)) {
        game->power.state = POWER_STATE_CHARGE;
        game->power.value = 0u;
        game->power.rising = true;
    }
    if (((released & GAME_INPUT_MODE) != 0u) && (game->power.state == POWER_STATE_CHARGE)) {
        game->power.state = POWER_STATE_LOCKED;
        cd_throw(game);
    }
}

/*----------------------------------------------------------------------------------------------
 * Drawing
 *--------------------------------------------------------------------------------------------*/
static void cd_draw_text(int16_t x, int16_t y, const char *text) {
    gfx_draw_text_at(x, y, text, 1u, true);
}

static void cd_draw_ground_and_players(void) {
    gfx_draw_bitmap_rows(CAT_X, CAT_Y, cat_dog_cat, CAT_W, CAT_H, true);
    gfx_draw_bitmap_rows(DOG_X, DOG_Y, cat_dog_dog, DOG_W, DOG_H, true);
    gfx_draw_line(0, CD_GROUND_Y, CD_LCD_WIDTH - 1, CD_GROUND_Y, true);
}

static void cd_draw_menu(const cat_dog_game_t *game) {
    const char *item = cd_menu_item_name[game->menu_item];
    int16_t x;
    uint8_t length;

    gfx_draw_text_at(4, 0, "CAT vs DOG", 2u, true);

    if ((game->menu_item == MENU_ITEM_SOUND) && (game->record.silent != 0u)) {
        item = "<<Sound:OFF>>";
    }
    if ((game->menu_item == MENU_ITEM_LEVEL) && (game->record.level == MATCH_LEVEL_HARD)) {
        item = "<<Level:HARD>>";
    }
    cd_draw_text((int16_t)((CD_LCD_WIDTH - (int16_t)strlen(item) * CD_CHAR_W) / 2), 20, item);
    cd_draw_text(40, 30, "You: CAT");

    /* "<cat wins> : <dog wins>" centered */
    length = (uint8_t)(cd_digits(game->record.cat_wins) + 3u + cd_digits(game->record.dog_wins));
    x = (int16_t)((CD_LCD_WIDTH - length * CD_CHAR_W) / 2);
    gfx_draw_number_at(x, 40, game->record.cat_wins, 1u, true);
    x = (int16_t)(x + cd_digits(game->record.cat_wins) * CD_CHAR_W);
    cd_draw_text(x, 40, " : ");
    gfx_draw_number_at((int16_t)(x + 3 * CD_CHAR_W), 40, game->record.dog_wins, 1u, true);

    cd_draw_ground_and_players();
}

static void cd_draw_hp_bar(uint8_t x, uint8_t hp) {
    uint8_t fill = (uint8_t)((uint16_t)hp * (HUD_HP_BAR_W - 2) / PLAYER_HP_MAX);

    gfx_draw_rect(x, 0u, HUD_HP_BAR_W, HUD_HP_BAR_H, true);
    if (fill > 0u) {
        gfx_fill_rect((uint8_t)(x + 1u), 1u, fill, HUD_HP_BAR_H - 2, true);
    }
}

static void cd_draw_hud(const cat_dog_game_t *game) {
    int16_t tip = (int16_t)(HUD_WIND_X + game->wind * HUD_WIND_STEP);
    int16_t back = (game->wind > 0) ? -HUD_WIND_HEAD : HUD_WIND_HEAD;

    cd_draw_hp_bar(0u, game->cat.hp);
    cd_draw_hp_bar(HUD_DOG_HP_BAR_X, game->dog.hp);
    gfx_fill_rect((game->turn == MATCH_TURN_CAT) ? 0u : (uint8_t)(CD_LCD_WIDTH - HUD_TURN_MARK_SIZE),
                  HUD_TURN_MARK_Y, HUD_TURN_MARK_SIZE, HUD_TURN_MARK_SIZE, true);

    /* Wind arrow and strength */
    gfx_draw_line(HUD_WIND_X, HUD_WIND_Y - HUD_WIND_HEAD, HUD_WIND_X, HUD_WIND_Y + HUD_WIND_HEAD,
                  true);
    gfx_draw_number_at(HUD_WIND_TEXT_X, HUD_WIND_TEXT_Y, (game->wind < 0) ? -game->wind : game->wind,
                       1u, true);
    if (game->wind != 0) {
        gfx_draw_line(HUD_WIND_X, HUD_WIND_Y, tip, HUD_WIND_Y, true);
        gfx_draw_line(tip, HUD_WIND_Y, (int16_t)(tip + back), HUD_WIND_Y - HUD_WIND_HEAD, true);
        gfx_draw_line(tip, HUD_WIND_Y, (int16_t)(tip + back), HUD_WIND_Y + HUD_WIND_HEAD, true);
    }
}

static void cd_draw_border(const cat_dog_game_t *game) {
    gfx_draw_rect(BORDER_X, BORDER_Y, BORDER_W, BORDER_H, true);
    for (int16_t y = BORDER_Y + BORDER_BRICK_H; y < BORDER_Y + BORDER_H; y += BORDER_BRICK_H) {
        gfx_draw_line(BORDER_X, y, BORDER_X + BORDER_W - 1, y, true);
    }
    if (game->border.hit_ticks > 0u) {
        const uint8_t *dust = ((game->border.hit_ticks % 2u) != 0u) ? cat_dog_dust_i
                                                                     : cat_dog_dust_ii;

        for (int16_t row = 0; row < BORDER_DUST_H; row++) {
            gfx_draw_line(game->border.hit_x, (int16_t)(game->border.hit_y + row),
                          (int16_t)(game->border.hit_x + BORDER_DUST_W - 1),
                          (int16_t)(game->border.hit_y + row), false);
        }
        gfx_draw_bitmap_rows(game->border.hit_x, game->border.hit_y, dust, BORDER_DUST_W,
                             BORDER_DUST_H, true);
    }
}

/* Shake and blink while hit, with a star over the head. */
static void cd_draw_player(const cat_dog_player_t *player, int16_t w, int16_t h,
                           const uint8_t *bitmap) {
    int16_t dx;

    if (player->hit_ticks == 0u) {
        gfx_draw_bitmap_rows(player->x, player->y, bitmap, w, h, true);
        return;
    }
    dx = ((player->hit_ticks % 2u) != 0u) ? HIT_SHAKE : -HIT_SHAKE;
    if (((player->hit_ticks / 2u) % 2u) == 0u) {
        gfx_draw_bitmap_rows((int16_t)(player->x + dx), player->y, bitmap, w, h, true);
    }
    gfx_draw_bitmap_rows((int16_t)(player->x + (w - HUD_STAR_W) / 2),
                         (int16_t)(player->y - HUD_STAR_H - HUD_STAR_GAP), cat_dog_star,
                         HUD_STAR_W, HUD_STAR_H, true);
}

static void cd_draw_power(const cat_dog_game_t *game) {
    bool cat_turn = (game->turn == MATCH_TURN_CAT);
    const cat_dog_player_t *player = cat_turn ? &game->cat : &game->dog;
    uint8_t width = cat_turn ? CAT_W : DOG_W;
    uint8_t y;
    uint8_t fill;

    if ((game->phase == MATCH_PHASE_AIM) && (game->power.state == POWER_STATE_IDLE)) {
        return;
    }
    y = (uint8_t)(player->y - HUD_POWER_OFFSET_Y);
    fill = (uint8_t)((uint16_t)game->power.value * (width - 2u) / POWER_VALUE_MAX);
    gfx_draw_rect(player->x, y, width, HUD_POWER_H, true);
    if (fill > 0u) {
        gfx_fill_rect((uint8_t)(player->x + 1u), (uint8_t)(y + 1u), fill, HUD_POWER_H - 2, true);
    }
}

static void cd_draw_aim(const cat_dog_game_t *game) {
    bool cat_turn = (game->turn == MATCH_TURN_CAT);
    uint8_t angle;
    int16_t x;
    int16_t y;
    int16_t dx;
    int16_t dy;

    if ((game->match_state != MATCH_STATE_PLAY) || (game->phase != MATCH_PHASE_AIM)) {
        return;
    }
    angle = cat_turn ? game->cat.angle : game->dog.angle;
    x = cat_turn ? (int16_t)(game->cat.x + CAT_W) : (int16_t)game->dog.x;
    y = cat_turn ? (int16_t)(game->cat.y + HAND_OFFSET_Y) : (int16_t)(game->dog.y + HAND_OFFSET_Y);
    dx = (int16_t)((HUD_AIM_LENGTH * cd_cos(angle)) >> MISSILE_FIXED_SHIFT);
    dy = (int16_t)((HUD_AIM_LENGTH * cd_sin(angle)) >> MISSILE_FIXED_SHIFT);
    gfx_draw_line(x, y, cat_turn ? (int16_t)(x + dx) : (int16_t)(x - dx), (int16_t)(y - dy), true);
}

static void cd_draw_missile(const cat_dog_game_t *game) {
    int16_t x;
    int16_t y;

    if (game->missile.state != MISSILE_STATE_FLY) {
        return;
    }
    x = (int16_t)(game->missile.x >> MISSILE_FIXED_SHIFT);
    y = (int16_t)(game->missile.y >> MISSILE_FIXED_SHIFT);
    if (game->missile.type == MISSILE_TYPE_FISH) {
        gfx_draw_bitmap_rows(x, y, cat_dog_fish, MISSILE_FISH_W, MISSILE_FISH_H, true);
    } else {
        gfx_draw_bitmap_rows(x, y, cat_dog_bone, MISSILE_BONE_W, MISSILE_BONE_H, true);
    }
}

static void cd_draw_play(const cat_dog_game_t *game) {
    cd_draw_hud(game);
    cd_draw_border(game);
    cd_draw_player(&game->cat, CAT_W, CAT_H, cat_dog_cat);
    cd_draw_player(&game->dog, DOG_W, DOG_H, cat_dog_dog);
    gfx_draw_line(0, CD_GROUND_Y, CD_LCD_WIDTH - 1, CD_GROUND_Y, true);
    cd_draw_power(game);
    cd_draw_aim(game);
    cd_draw_missile(game);
}

static void cd_draw_game_over(const cat_dog_game_t *game) {
    bool cat_win = (game->winner == MATCH_TURN_CAT);

    gfx_draw_text_at(16, 2, cat_win ? "CAT WINS" : "DOG WINS", 2u, true);
    cd_draw_text(40, 22, cat_win ? "You win!" : "You lose");
    if (cat_win) {
        gfx_draw_bitmap_rows((CD_LCD_WIDTH - CAT_W) / 2, 34, cat_dog_cat, CAT_W, CAT_H, true);
    } else {
        gfx_draw_bitmap_rows((CD_LCD_WIDTH - CAT_W) / 2, 34, cat_dog_dog, DOG_W, DOG_H, true);
    }
    cd_draw_text(7, 56, "UP:again  MODE:menu");
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void cat_dog_game_init(void *context, uint32_t seed) {
    cat_dog_game_t *game = (cat_dog_game_t *)context;

    if (game == NULL) {
        return;
    }
    memset(game, 0, sizeof(*game));
    audio_player_init(&game->audio);
    game->random_state = (seed == 0u) ? 0x63646674u : seed;
    cd_record_read(game);
    cd_enter_menu(game);
    cd_sound(game, tones_startup);
}

void cat_dog_game_deinit(void *context) {
    cat_dog_game_t *game = (cat_dog_game_t *)context;

    if (game != NULL) {
        audio_stop(&game->audio);
    }
}

void cat_dog_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms) {
    cat_dog_game_t *game = (cat_dog_game_t *)context;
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
        case CAT_DOG_SCREEN_MENU:
            cd_menu_input(game, pressed);
            return;
        case CAT_DOG_SCREEN_GAME_OVER:
            if ((pressed & GAME_INPUT_UP) != 0u) {
                cd_sound(game, tones_click);
                cd_start_match(game);
            } else if ((pressed & GAME_INPUT_MODE) != 0u) {
                cd_sound(game, tones_click);
                cd_enter_menu(game);
            }
            return;
        case CAT_DOG_SCREEN_PLAY:
        default:
            break;
    }

    cd_play_input(game, input_state, pressed, released);
    if (game->screen != CAT_DOG_SCREEN_PLAY) {
        return;
    }

    if (game->cpu_thinking) {
        game->cpu_think_ms = (uint16_t)(game->cpu_think_ms + elapsed_ms);
        if (game->cpu_think_ms >= CD_CPU_THINK_MS) {
            game->cpu_thinking = false;
            game->power.state = POWER_STATE_LOCKED;
            game->power.value = game->cpu.power;
            cd_throw(game);
        }
    }

    game->tick_ms = (uint16_t)(game->tick_ms + elapsed_ms);
    while (game->tick_ms >= CD_TICK_MS) {
        game->tick_ms = (uint16_t)(game->tick_ms - CD_TICK_MS);
        cd_tick(game);
    }

    if (game->match_state == MATCH_STATE_OVER) {
        game->over_ms = (uint16_t)(game->over_ms + elapsed_ms);
        if (game->over_ms >= CD_EXIT_MS) {
            game->match_state = MATCH_STATE_OFF;
            game->screen = CAT_DOG_SCREEN_GAME_OVER;
        }
    }
}

void cat_dog_game_draw(const void *context) {
    const cat_dog_game_t *game = (const cat_dog_game_t *)context;

    gfx_clear();
    if (game == NULL) {
        return;
    }
    switch (game->screen) {
        case CAT_DOG_SCREEN_MENU:
            cd_draw_menu(game);
            break;
        case CAT_DOG_SCREEN_GAME_OVER:
            cd_draw_game_over(game);
            break;
        case CAT_DOG_SCREEN_PLAY:
        default:
            cd_draw_play(game);
            break;
    }
}

bool cat_dog_game_wants_menu(const void *context) {
    const cat_dog_game_t *game = (const cat_dog_game_t *)context;

    return (game != NULL) && game->return_to_menu;
}
