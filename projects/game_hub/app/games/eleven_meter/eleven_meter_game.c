/**
 ******************************************************************************
 * @file    eleven_meter_game.c
 * @brief   Eleven Meter game module
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

/*
 * Port of Eleven Meter (https://github.com/caotrongphuoc/11m-game, MIT, Copyright (c) 2022
 * AK Foundation). The original runs the match, shooter, ball, keeper and goal as AK tasks
 * driven by a 40 ms tick; here the same object logic runs in one 40 ms game tick.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "eleven_meter_game.h"

#include <stddef.h>
#include <string.h>

#include "eeprom.h"
#include "eleven_meter_bitmap.h"
#include "game_input.h"
#include "graphics.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/

/* Timing */
#define EM_TICK_MS               (40u)
#define EM_SELECTION_TIMEOUT_MS  (3000u)
#define EM_ROUND_END_MS          (1200u)
#define EM_FULL_TIME_MS          (2000u)
#define EM_EXIT_HOLD_MS          (1000u)

/* Scoreboard */
#define EM_TOTAL_KICKS   (5u)
#define EM_WIN_THRESHOLD (3u)

/* Shooter */
#define EM_SHOOTER_BITMAP_W         (40)
#define EM_SHOOTER_BITMAP_H         (40)
#define EM_SHOOTER_BOTTOM_PADDING   (6)
#define EM_SHOOTER_START_X          (44)
#define EM_SHOOTER_START_Y          (63)
#define EM_SHOOTER_STEP_COUNT       (4)
#define EM_SHOOTER_KICK_STEP_X      (2)
#define EM_SHOOTER_ANIM_MS          (80u)
#define EM_SHOOTER_MISS_BASE_CHANCE (10u)
#define EM_SHOOTER_MISS_FAST_BONUS  (20u)
#define EM_SHOOTER_MISS_MAX_CHANCE  (30u)
#define EM_SHOOTER_FAST_REACTION_MS (500u)

/* Ball */
#define EM_BALL_BITMAP_W       (7)
#define EM_BALL_BITMAP_H       (7)
#define EM_BALL_START_X        (64)
#define EM_BALL_START_Y        (59)
#define EM_BALL_TARGET_Y       (47)
#define EM_BALL_TARGET_LEFT_X  (40)
#define EM_BALL_TARGET_CENTER_X (64)
#define EM_BALL_TARGET_RIGHT_X (87)
#define EM_BALL_TARGET_WIDE_LEFT_X  (20)
#define EM_BALL_TARGET_WIDE_RIGHT_X (108)
#define EM_BALL_STEP_COUNT     (8)

/* Keeper */
#define EM_KEEPER_BITMAP_W          (40)
#define EM_KEEPER_BITMAP_H          (40)
#define EM_KEEPER_IDLE_Y_OFFSET     (-8)
#define EM_KEEPER_DIVE_LEFT_Y_OFFSET  (-6)
#define EM_KEEPER_DIVE_RIGHT_Y_OFFSET (-8)
#define EM_KEEPER_START_X           (64)
#define EM_KEEPER_START_Y           (29)
#define EM_KEEPER_TARGET_LEFT_X     (41)
#define EM_KEEPER_TARGET_CENTER_X   (64)
#define EM_KEEPER_TARGET_RIGHT_X    (87)
#define EM_KEEPER_STEP_COUNT        (6)
#define EM_KEEPER_DIRECTION_COUNT   (3u)
#define EM_KEEPER_EASY_FLIP_CHANCE  (60u)
#define EM_KEEPER_HARD_OVERRIDE_CHANCE (30u)

/* Goal and pitch */
#define EM_GOAL_BITMAP_W  (93)
#define EM_GOAL_BITMAP_H  (38)
#define EM_GOAL_BITMAP_X  (17)
#define EM_GOAL_BITMAP_Y  (15)
#define EM_GOAL_LINE_Y    (53)
#define EM_BOX_TOP_LEFT_X     (16)
#define EM_BOX_TOP_RIGHT_X    (111)
#define EM_BOX_BOTTOM_LEFT_X  (0)
#define EM_BOX_BOTTOM_RIGHT_X (127)
#define EM_BOX_BOTTOM_Y       (63)
#define EM_HUD_SCORE_WIDTH    (35)
#define EM_HUD_HEIGHT         (11)
#define EM_HUD_RESULT_X       (68)

/* Text */
#define EM_CHAR_W (6)

/* EEPROM: the standalone game used 0x0010, which Zomwar already uses in the Game Hub. */
#define EM_EEPROM_SCORE_ADDR (0x0300u)
#define EM_EEPROM_MAGIC      (0x656D6773u)

/*==================================================================================================
*                                  STRUCTURES AND OTHER TYPEDEFS
==================================================================================================*/

typedef enum {
    EM_DIFFICULTY_EASY = 0,
    EM_DIFFICULTY_NORMAL,
    EM_DIFFICULTY_HARD,
} em_difficulty_t;

typedef enum {
    EM_RESULT_NONE = 0,
    EM_RESULT_GOAL,
    EM_RESULT_SAVE,
    EM_RESULT_MISS,
} em_result_t;

typedef enum {
    EM_WINNER_NONE = 0,
    EM_WINNER_PLAYER,
    EM_WINNER_AI,
} em_winner_t;

typedef enum {
    EM_KICK_LEFT = 0,
    EM_KICK_CENTER,
    EM_KICK_RIGHT,
} em_kick_t;

typedef enum {
    EM_TARGET_NONE = 0,
    EM_TARGET_LEFT,
    EM_TARGET_CENTER,
    EM_TARGET_RIGHT,
    EM_TARGET_WIDE_LEFT,
    EM_TARGET_WIDE_RIGHT,
} em_target_t;

/* Keeper dives and goal zones share the same order: left, center, right. */
typedef enum {
    EM_ZONE_NONE = 0,
    EM_ZONE_LEFT,
    EM_ZONE_CENTER,
    EM_ZONE_RIGHT,
} em_zone_t;

typedef struct {
    uint8_t best_goals;
    uint8_t best_difficulty;
    uint8_t reserved[2];
} em_score_t;

/* Same layout as the standalone Eleven Meter EEPROM record. */
typedef struct __attribute__((packed)) {
    uint32_t magic_number;
    em_score_t data;
    uint8_t check_sum;
} em_score_record_t;

/*==================================================================================================
*                                       LOCAL CONSTANTS
==================================================================================================*/

static const Tone_TypeDef em_tones_kick[] = {{392, 8}, {0, 0}};
static const Tone_TypeDef em_tones_goal[] = {{262, 8}, {330, 8}, {392, 10}, {523, 15}, {0, 0}};
static const Tone_TypeDef em_tones_save[] = {{392, 8}, {0, 2}, {392, 8}, {294, 12}, {0, 0}};
static const Tone_TypeDef em_tones_miss[] = {{392, 10}, {294, 12}, {262, 15}, {0, 0}};
static const Tone_TypeDef em_tones_win[] = {
    {262, 8}, {294, 8}, {330, 10}, {392, 12}, {523, 15}, {0, 0}};
static const Tone_TypeDef em_tones_lose[] = {{392, 12}, {349, 12}, {330, 15}, {262, 15}, {0, 0}};

static const char *const em_difficulty_text[] = {"EASY", "NORMAL", "HARD"};

/*==================================================================================================
*                                       LOCAL FUNCTIONS
==================================================================================================*/

/*----------------------------------------------------------------------------------------------
 * Helpers
 *--------------------------------------------------------------------------------------------*/
static uint32_t em_random(eleven_meter_game_t *game) {
    uint32_t value = game->random_state;

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random_state = (value == 0u) ? 0xA341316Cu : value;
    return game->random_state;
}

static void em_set_state(eleven_meter_game_t *game, eleven_meter_state_t state) {
    game->state = state;
    game->state_ms = 0u;
}

static const char *em_difficulty_name(uint8_t difficulty) {
    return em_difficulty_text[(difficulty <= EM_DIFFICULTY_HARD) ? difficulty : 0u];
}

static void em_draw_text(int16_t x, int16_t y, const char *text, bool on) {
    gfx_draw_text_at(x, y, text, 1u, on);
}

/*----------------------------------------------------------------------------------------------
 * EEPROM
 *--------------------------------------------------------------------------------------------*/
static uint8_t em_checksum(const uint8_t *data, uint32_t size) {
    uint8_t check_sum = 0u;

    for (uint32_t index = 0u; index < size; index++) {
        check_sum = (uint8_t)(check_sum + data[index]);
    }
    return check_sum;
}

static void em_score_read(eleven_meter_game_t *game) {
    em_score_record_t record;
    const uint32_t size = sizeof(uint32_t) + sizeof(em_score_t);

    if (eeprom_read(EM_EEPROM_SCORE_ADDR, &record, sizeof(record)) &&
        (record.magic_number == EM_EEPROM_MAGIC) &&
        (record.check_sum == em_checksum((const uint8_t *)&record, size)) &&
        (record.data.best_goals <= EM_TOTAL_KICKS) &&
        (record.data.best_difficulty <= EM_DIFFICULTY_HARD)) {
        game->best_goals = record.data.best_goals;
        game->best_difficulty = record.data.best_difficulty;
        return;
    }
    game->best_goals = 0u;
    game->best_difficulty = EM_DIFFICULTY_EASY;
}

static void em_score_write(const eleven_meter_game_t *game) {
    em_score_record_t record;

    memset(&record, 0, sizeof(record));
    record.magic_number = EM_EEPROM_MAGIC;
    record.data.best_goals = game->best_goals;
    record.data.best_difficulty = game->best_difficulty;
    record.check_sum = em_checksum((const uint8_t *)&record, sizeof(uint32_t) + sizeof(em_score_t));
    (void)eeprom_write(EM_EEPROM_SCORE_ADDR, &record, sizeof(record));
}

/*----------------------------------------------------------------------------------------------
 * Objects: shooter, ball, keeper, goal
 *--------------------------------------------------------------------------------------------*/
static void em_reset_objects(eleven_meter_game_t *game) {
    memset(&game->shooter, 0, sizeof(game->shooter));
    game->shooter.x = EM_SHOOTER_START_X;

    memset(&game->ball, 0, sizeof(game->ball));
    game->ball.x = EM_BALL_START_X;
    game->ball.y = EM_BALL_START_Y;
    game->ball.target_x = EM_BALL_START_X;

    memset(&game->keeper, 0, sizeof(game->keeper));
    game->keeper.x = EM_KEEPER_START_X;
    game->keeper.target_x = EM_KEEPER_START_X;

    memset(&game->goal, 0, sizeof(game->goal));
}

static em_target_t em_shooter_pick_target(eleven_meter_game_t *game, em_kick_t kick) {
    uint32_t miss_chance = EM_SHOOTER_MISS_BASE_CHANCE;

    if (game->shooter.selection_ms < EM_SHOOTER_FAST_REACTION_MS) {
        miss_chance += EM_SHOOTER_MISS_FAST_BONUS;
    }
    if (miss_chance > EM_SHOOTER_MISS_MAX_CHANCE) {
        miss_chance = EM_SHOOTER_MISS_MAX_CHANCE;
    }
    if ((em_random(game) % 100u) < miss_chance) {
        if (kick == EM_KICK_LEFT) {
            return EM_TARGET_WIDE_LEFT;
        }
        if (kick == EM_KICK_RIGHT) {
            return EM_TARGET_WIDE_RIGHT;
        }
        return ((em_random(game) & 1u) == 0u) ? EM_TARGET_WIDE_LEFT : EM_TARGET_WIDE_RIGHT;
    }
    switch (kick) {
        case EM_KICK_LEFT:
            return EM_TARGET_LEFT;
        case EM_KICK_RIGHT:
            return EM_TARGET_RIGHT;
        case EM_KICK_CENTER:
        default:
            return EM_TARGET_CENTER;
    }
}

static int16_t em_ball_target_x(em_target_t target) {
    switch (target) {
        case EM_TARGET_LEFT:
            return EM_BALL_TARGET_LEFT_X;
        case EM_TARGET_CENTER:
            return EM_BALL_TARGET_CENTER_X;
        case EM_TARGET_RIGHT:
            return EM_BALL_TARGET_RIGHT_X;
        case EM_TARGET_WIDE_LEFT:
            return EM_BALL_TARGET_WIDE_LEFT_X;
        case EM_TARGET_WIDE_RIGHT:
            return EM_BALL_TARGET_WIDE_RIGHT_X;
        default:
            return EM_BALL_START_X;
    }
}

static int16_t em_keeper_target_x(em_zone_t dive) {
    switch (dive) {
        case EM_ZONE_LEFT:
            return EM_KEEPER_TARGET_LEFT_X;
        case EM_ZONE_RIGHT:
            return EM_KEEPER_TARGET_RIGHT_X;
        case EM_ZONE_CENTER:
        default:
            return EM_KEEPER_TARGET_CENTER_X;
    }
}

static em_zone_t em_keeper_pick_dive(eleven_meter_game_t *game, em_zone_t shot) {
    em_zone_t dive = (em_zone_t)((em_random(game) % EM_KEEPER_DIRECTION_COUNT) + EM_ZONE_LEFT);

    switch ((em_difficulty_t)game->difficulty) {
        case EM_DIFFICULTY_EASY:
            /* The keeper guessed right: most of the time it changes its mind. */
            if ((dive == shot) && ((em_random(game) % 100u) < EM_KEEPER_EASY_FLIP_CHANCE)) {
                uint32_t offset = (em_random(game) % (EM_KEEPER_DIRECTION_COUNT - 1u)) + 1u;

                dive = (em_zone_t)(((dive - EM_ZONE_LEFT + offset) % EM_KEEPER_DIRECTION_COUNT) +
                                   EM_ZONE_LEFT);
            }
            break;
        case EM_DIFFICULTY_HARD:
            /* The keeper guessed wrong: sometimes it reads the shot anyway. */
            if ((dive != shot) && ((em_random(game) % 100u) < EM_KEEPER_HARD_OVERRIDE_CHANCE)) {
                dive = shot;
            }
            break;
        case EM_DIFFICULTY_NORMAL:
        default:
            break;
    }
    return dive;
}

static void em_kick(eleven_meter_game_t *game, em_kick_t kick) {
    em_target_t target;
    em_zone_t shot;
    em_zone_t dive;

    if ((game->state != ELEVEN_METER_STATE_SHOOTER_WAIT) || game->shooter.kicked) {
        return;
    }
    game->countdown = 0u;
    em_set_state(game, ELEVEN_METER_STATE_REVEAL);

    /* Shooter */
    game->shooter.frame = 0u;
    game->shooter.moving = true;
    game->shooter.x = EM_SHOOTER_START_X + EM_SHOOTER_KICK_STEP_X;
    game->shooter.anim_ms = 0u;
    game->shooter.kicked = true;

    /* Ball */
    target = em_shooter_pick_target(game, kick);
    game->ball.target = (uint8_t)target;
    game->ball.target_x = em_ball_target_x(target);
    game->ball.frame = 0u;
    game->ball.moving = true;

    /* Keeper */
    shot = (kick == EM_KICK_LEFT) ? EM_ZONE_LEFT
                                  : ((kick == EM_KICK_RIGHT) ? EM_ZONE_RIGHT : EM_ZONE_CENTER);
    dive = em_keeper_pick_dive(game, shot);
    game->keeper.dive = (uint8_t)dive;
    game->keeper.target_x = em_keeper_target_x(dive);
    game->keeper.frame = 0u;
    game->keeper.moving = true;

    audio_play_sequence(&game->audio, em_tones_kick);
}

static void em_record_result(eleven_meter_game_t *game, em_result_t result) {
    const Tone_TypeDef *tones;

    switch (result) {
        case EM_RESULT_GOAL:
            game->goals++;
            tones = em_tones_goal;
            break;
        case EM_RESULT_SAVE:
            game->saves++;
            tones = em_tones_save;
            break;
        case EM_RESULT_MISS:
            game->misses++;
            tones = em_tones_miss;
            break;
        default:
            return;
    }
    game->last_result = (uint8_t)result;
    audio_play_sequence(&game->audio, tones);
    em_set_state(game, ELEVEN_METER_STATE_ROUND_END);
}

static void em_goal_resolve(eleven_meter_game_t *game) {
    em_result_t result;

    if (game->goal.resolved || !game->goal.ball_ready || !game->goal.keeper_ready) {
        return;
    }
    if (game->goal.ball_wide) {
        result = EM_RESULT_MISS;
    } else if (game->goal.ball_zone == game->goal.keeper_zone) {
        result = EM_RESULT_SAVE;
    } else {
        result = EM_RESULT_GOAL;
    }
    game->goal.resolved = true;
    if (game->state == ELEVEN_METER_STATE_REVEAL) {
        em_record_result(game, result);
    }
}

static void em_shooter_update(eleven_meter_game_t *game) {
    eleven_meter_shooter_t *shooter = &game->shooter;

    if (!shooter->kicked && (shooter->selection_ms < EM_SHOOTER_FAST_REACTION_MS)) {
        shooter->selection_ms = (uint16_t)(shooter->selection_ms + EM_TICK_MS);
    }
    if (!shooter->moving) {
        return;
    }
    shooter->anim_ms = (uint8_t)(shooter->anim_ms + EM_TICK_MS);
    if (shooter->anim_ms < EM_SHOOTER_ANIM_MS) {
        return;
    }
    shooter->anim_ms = (uint8_t)(shooter->anim_ms - EM_SHOOTER_ANIM_MS);
    shooter->frame++;
    /* A small forward step stands in for the kick, then the shooter settles back. */
    shooter->x = (int16_t)(EM_SHOOTER_START_X +
                           ((EM_SHOOTER_STEP_COUNT - (int16_t)shooter->frame) *
                            EM_SHOOTER_KICK_STEP_X) / EM_SHOOTER_STEP_COUNT);
    if (shooter->frame >= EM_SHOOTER_STEP_COUNT) {
        shooter->frame = EM_SHOOTER_STEP_COUNT;
        shooter->moving = false;
    }
}

static void em_ball_update(eleven_meter_game_t *game) {
    eleven_meter_ball_t *ball = &game->ball;
    em_target_t target;

    if (!ball->moving) {
        return;
    }
    ball->frame++;
    ball->x = (int16_t)(EM_BALL_START_X +
                        ((ball->target_x - EM_BALL_START_X) * (int16_t)ball->frame) /
                            EM_BALL_STEP_COUNT);
    ball->y = (int16_t)(EM_BALL_START_Y +
                        ((EM_BALL_TARGET_Y - EM_BALL_START_Y) * (int16_t)ball->frame) /
                            EM_BALL_STEP_COUNT);
    if (ball->frame < EM_BALL_STEP_COUNT) {
        return;
    }
    ball->x = ball->target_x;
    ball->y = EM_BALL_TARGET_Y;
    ball->moving = false;

    target = (em_target_t)ball->target;
    game->goal.ball_wide = (target == EM_TARGET_WIDE_LEFT) || (target == EM_TARGET_WIDE_RIGHT);
    game->goal.ball_zone = game->goal.ball_wide ? EM_ZONE_NONE : (uint8_t)target;
    game->goal.ball_ready = true;
    em_goal_resolve(game);
}

static void em_keeper_update(eleven_meter_game_t *game) {
    eleven_meter_keeper_t *keeper = &game->keeper;

    if (!keeper->moving) {
        return;
    }
    keeper->frame++;
    keeper->x = (int16_t)(EM_KEEPER_START_X +
                          ((keeper->target_x - EM_KEEPER_START_X) * (int16_t)keeper->frame) /
                              EM_KEEPER_STEP_COUNT);
    if (keeper->frame < EM_KEEPER_STEP_COUNT) {
        return;
    }
    keeper->x = keeper->target_x;
    keeper->moving = false;

    game->goal.keeper_zone = keeper->dive;
    game->goal.keeper_ready = true;
    em_goal_resolve(game);
}

/*----------------------------------------------------------------------------------------------
 * Match
 *--------------------------------------------------------------------------------------------*/
static void em_begin_round(eleven_meter_game_t *game) {
    game->round++;
    game->last_result = EM_RESULT_NONE;
    game->countdown = (uint8_t)(EM_SELECTION_TIMEOUT_MS / 1000u);
    em_reset_objects(game);
    em_set_state(game, ELEVEN_METER_STATE_SHOOTER_WAIT);
}

static void em_start_match(eleven_meter_game_t *game) {
    game->round = 0u;
    game->goals = 0u;
    game->saves = 0u;
    game->misses = 0u;
    game->winner = EM_WINNER_NONE;
    game->tick_ms = 0u;
    em_begin_round(game);
}

static void em_enter_menu(eleven_meter_game_t *game) {
    game->round = 0u;
    game->goals = 0u;
    game->saves = 0u;
    game->misses = 0u;
    game->winner = EM_WINNER_NONE;
    game->last_result = EM_RESULT_NONE;
    game->countdown = 0u;
    game->mode_armed = false;
    game->mode_hold_ms = 0u;
    em_set_state(game, ELEVEN_METER_STATE_MENU);
}

static void em_finish(eleven_meter_game_t *game) {
    game->winner = (game->goals >= EM_WIN_THRESHOLD) ? EM_WINNER_PLAYER : EM_WINNER_AI;
    if ((game->goals > game->best_goals) ||
        ((game->goals == game->best_goals) && (game->difficulty > game->best_difficulty))) {
        game->best_goals = game->goals;
        game->best_difficulty = game->difficulty;
        em_score_write(game);
    }
    em_set_state(game, ELEVEN_METER_STATE_FULL_TIME);
}

static void em_show_game_over(eleven_meter_game_t *game) {
    em_set_state(game, ELEVEN_METER_STATE_GAME_OVER);
    audio_play_sequence(&game->audio,
                        (game->winner == EM_WINNER_PLAYER) ? em_tones_win : em_tones_lose);
}

static void em_match_tick(eleven_meter_game_t *game) {
    if (game->state == ELEVEN_METER_STATE_SHOOTER_WAIT) {
        uint8_t countdown;

        game->state_ms = (uint16_t)(game->state_ms + EM_TICK_MS);
        if (game->state_ms >= EM_SELECTION_TIMEOUT_MS) {
            em_kick(game, EM_KICK_CENTER);
            return;
        }
        countdown = (uint8_t)((EM_SELECTION_TIMEOUT_MS - game->state_ms + 999u) / 1000u);
        game->countdown = countdown;
    } else if (game->state == ELEVEN_METER_STATE_ROUND_END) {
        game->state_ms = (uint16_t)(game->state_ms + EM_TICK_MS);
        if (game->state_ms < EM_ROUND_END_MS) {
            return;
        }
        if ((game->round >= EM_TOTAL_KICKS) &&
            ((uint8_t)(game->goals + game->saves + game->misses) >= EM_TOTAL_KICKS)) {
            em_finish(game);
        } else {
            em_begin_round(game);
        }
    }
}

static void em_tick(eleven_meter_game_t *game) {
    em_match_tick(game);
    em_shooter_update(game);
    em_ball_update(game);
    em_keeper_update(game);
}

/*----------------------------------------------------------------------------------------------
 * Input
 *--------------------------------------------------------------------------------------------*/
static void em_menu_input(eleven_meter_game_t *game, uint8_t input_state, uint8_t pressed,
                          uint8_t released, uint32_t elapsed_ms) {
    if ((pressed & GAME_INPUT_UP) != 0u) {
        game->difficulty = (game->difficulty == EM_DIFFICULTY_EASY)
                               ? (uint8_t)EM_DIFFICULTY_HARD
                               : (uint8_t)(game->difficulty - 1u);
    }
    if ((pressed & GAME_INPUT_DOWN) != 0u) {
        game->difficulty = (game->difficulty == EM_DIFFICULTY_HARD)
                               ? (uint8_t)EM_DIFFICULTY_EASY
                               : (uint8_t)(game->difficulty + 1u);
    }

    /* Tap Mode to start the match, hold it to go back to the Game Hub. */
    if ((pressed & GAME_INPUT_MODE) != 0u) {
        game->mode_armed = true;
        game->mode_hold_ms = 0u;
    }
    if (!game->mode_armed) {
        return;
    }
    if ((input_state & GAME_INPUT_MODE) != 0u) {
        game->mode_hold_ms = (uint16_t)(game->mode_hold_ms + elapsed_ms);
        if (game->mode_hold_ms >= EM_EXIT_HOLD_MS) {
            game->mode_armed = false;
            game->return_to_menu = true;
        }
    } else if ((released & GAME_INPUT_MODE) != 0u) {
        game->mode_armed = false;
        em_start_match(game);
    }
}

/*----------------------------------------------------------------------------------------------
 * Drawing
 *--------------------------------------------------------------------------------------------*/
static void em_draw_trophy(int16_t y) {
    gfx_draw_triangle(8, y, 11, (int16_t)(y + 6), 5, (int16_t)(y + 6), true);
    gfx_draw_line(3, (int16_t)(y + 2), 3, (int16_t)(y + 4), true);
    gfx_draw_pixel(4, (uint8_t)(y + 2), true);
    gfx_draw_pixel(4, (uint8_t)(y + 4), true);
    gfx_draw_line(13, (int16_t)(y + 2), 13, (int16_t)(y + 4), true);
    gfx_draw_pixel(12, (uint8_t)(y + 2), true);
    gfx_draw_pixel(12, (uint8_t)(y + 4), true);
    gfx_draw_line(8, (int16_t)(y + 6), 8, (int16_t)(y + 9), true);
    gfx_draw_line(5, (int16_t)(y + 9), 11, (int16_t)(y + 9), true);
}

static void em_draw_best(const eleven_meter_game_t *game, int16_t y) {
    em_draw_text(18, y, "BEST ", true);
    gfx_draw_number_at(18 + 5 * EM_CHAR_W, y, game->best_goals, 1u, true);
    em_draw_text(18 + 6 * EM_CHAR_W, y, " / ", true);
    em_draw_text(18 + 9 * EM_CHAR_W, y, em_difficulty_name(game->best_difficulty), true);
}

static void em_draw_difficulty_option(int16_t x, int16_t width, const char *text,
                                      bool selected) {
    int16_t text_x = (int16_t)(x + (width - (int16_t)strlen(text) * EM_CHAR_W) / 2);

    if (selected) {
        gfx_fill_rect((uint8_t)x, 24u, (uint8_t)width, 12u, true);
    } else {
        gfx_draw_rect((uint8_t)x, 24u, (uint8_t)width, 12u, true);
    }
    em_draw_text(text_x, 26, text, !selected);
}

static void em_draw_menu(const eleven_meter_game_t *game) {
    /* Title: ball, name, goal */
    gfx_draw_circle(7, 7, 5, true);
    gfx_draw_line(4, 4, 10, 10, true);
    gfx_draw_line(10, 4, 4, 10, true);
    em_draw_text(25, 3, "ELEVEN METER", true);
    gfx_draw_rect(113u, 2u, 13u, 10u, true);
    gfx_draw_line(113, 2, 119, 7, true);
    gfx_draw_line(126, 2, 120, 7, true);
    gfx_draw_line(119, 7, 113, 11, true);
    gfx_draw_line(120, 7, 126, 11, true);

    /* Difficulty */
    em_draw_text(37, 15, "DIFFICULTY", true);
    em_draw_difficulty_option(1, 36, "EASY", game->difficulty == EM_DIFFICULTY_EASY);
    em_draw_difficulty_option(39, 50, "NORMAL", game->difficulty == EM_DIFFICULTY_NORMAL);
    em_draw_difficulty_option(91, 36, "HARD", game->difficulty == EM_DIFFICULTY_HARD);

    /* Best record and the Up/Down arrows */
    em_draw_trophy(40);
    em_draw_best(game, 41);
    gfx_fill_triangle(118, 40, 114, 44, 122, 44, true);
    gfx_fill_triangle(118, 49, 114, 45, 122, 45, true);

    /* Start bar */
    gfx_fill_rect(18u, 52u, 92u, 12u, true);
    gfx_fill_triangle(27, 55, 27, 61, 33, 58, false);
    em_draw_text(42, 54, "MODE  START", false);
}

static void em_draw_result(const eleven_meter_game_t *game) {
    const char *text = NULL;

    switch ((em_result_t)game->last_result) {
        case EM_RESULT_GOAL:
            text = "GOAL";
            break;
        case EM_RESULT_SAVE:
            text = "SAVE";
            break;
        case EM_RESULT_MISS:
            text = "MISS";
            break;
        default:
            break;
    }
    if (text != NULL) {
        em_draw_text(EM_HUD_RESULT_X, 2, text, true);
    }
}

static void em_draw_hud(const eleven_meter_game_t *game) {
    gfx_fill_rect(0u, 0u, EM_HUD_SCORE_WIDTH, EM_HUD_HEIGHT, true);
    em_draw_text(3, 2, "YOU ", false);
    gfx_draw_number_at(3 + 4 * EM_CHAR_W, 2, game->goals, 1u, false);

    gfx_fill_rect(128u - EM_HUD_SCORE_WIDTH, 0u, EM_HUD_SCORE_WIDTH, EM_HUD_HEIGHT, true);
    em_draw_text(96, 2, "CPU ", false);
    gfx_draw_number_at(96 + 4 * EM_CHAR_W, 2, (int32_t)(game->saves + game->misses), 1u, false);

    em_draw_text(41, 2, "R", true);
    gfx_draw_number_at(41 + EM_CHAR_W, 2, game->round, 1u, true);
    em_draw_text(41 + 2 * EM_CHAR_W, 2, "/5", true);

    if ((game->state == ELEVEN_METER_STATE_SHOOTER_WAIT) && (game->countdown > 0u)) {
        gfx_fill_rect(74u, 0u, 11u, EM_HUD_HEIGHT, true);
        gfx_draw_number_at(77, 2, game->countdown, 1u, false);
    } else if (game->state == ELEVEN_METER_STATE_ROUND_END) {
        em_draw_result(game);
    }
}

static void em_draw_pitch(void) {
    /* Stand and corner flags */
    gfx_draw_line(0, 13, 127, 13, true);
    for (uint8_t x = 3u; x < 126u; x = (uint8_t)(x + 8u)) {
        gfx_draw_pixel(x, 11u, true);
    }
    gfx_draw_line(4, 16, 4, 25, true);
    gfx_fill_triangle(5, 16, 5, 21, 11, 18, true);
    gfx_draw_line(123, 16, 123, 25, true);
    gfx_fill_triangle(122, 16, 122, 21, 116, 18, true);

    gfx_draw_bitmap_rows(EM_GOAL_BITMAP_X, EM_GOAL_BITMAP_Y, eleven_meter_penalty_goal,
                         EM_GOAL_BITMAP_W, EM_GOAL_BITMAP_H, true);

    /* Goal line, penalty box and spot */
    gfx_draw_line(0, EM_GOAL_LINE_Y, 127, EM_GOAL_LINE_Y, true);
    gfx_draw_line(EM_BOX_TOP_LEFT_X, EM_GOAL_LINE_Y, EM_BOX_BOTTOM_LEFT_X, EM_BOX_BOTTOM_Y, true);
    gfx_draw_line(EM_BOX_TOP_RIGHT_X, EM_GOAL_LINE_Y, EM_BOX_BOTTOM_RIGHT_X, EM_BOX_BOTTOM_Y,
                  true);
    gfx_draw_line(EM_BOX_BOTTOM_LEFT_X, EM_BOX_BOTTOM_Y, EM_BOX_BOTTOM_RIGHT_X, EM_BOX_BOTTOM_Y,
                  true);
    gfx_draw_pixel(63u, 59u, true);
    gfx_draw_pixel(64u, 59u, true);
    gfx_draw_pixel(65u, 59u, true);
}

static void em_draw_penalty(const eleven_meter_game_t *game) {
    const uint8_t *keeper_bitmap = eleven_meter_penalty_keeper_idle;
    int16_t keeper_offset = EM_KEEPER_IDLE_Y_OFFSET;

    em_draw_hud(game);
    em_draw_pitch();

    if (game->keeper.dive == EM_ZONE_LEFT) {
        keeper_bitmap = eleven_meter_penalty_keeper_dive_left;
        keeper_offset = EM_KEEPER_DIVE_LEFT_Y_OFFSET;
    } else if (game->keeper.dive == EM_ZONE_RIGHT) {
        keeper_bitmap = eleven_meter_penalty_keeper_dive_right;
        keeper_offset = EM_KEEPER_DIVE_RIGHT_Y_OFFSET;
    }
    gfx_draw_bitmap_rows((int16_t)(game->keeper.x - EM_KEEPER_BITMAP_W / 2),
                         (int16_t)(EM_KEEPER_START_Y + keeper_offset), keeper_bitmap,
                         EM_KEEPER_BITMAP_W, EM_KEEPER_BITMAP_H, true);

    gfx_draw_bitmap_rows((int16_t)(game->shooter.x - EM_SHOOTER_BITMAP_W / 2),
                         EM_SHOOTER_START_Y - EM_SHOOTER_BITMAP_H + EM_SHOOTER_BOTTOM_PADDING,
                         eleven_meter_penalty_shooter_prepare, EM_SHOOTER_BITMAP_W,
                         EM_SHOOTER_BITMAP_H, true);

    gfx_draw_bitmap_rows((int16_t)(game->ball.x - EM_BALL_BITMAP_W / 2),
                         (int16_t)(game->ball.y - EM_BALL_BITMAP_H / 2), eleven_meter_penalty_ball,
                         EM_BALL_BITMAP_W, EM_BALL_BITMAP_H, true);
}

static void em_draw_full_time(void) {
    gfx_fill_rect(0u, 0u, 128u, 17u, true);
    em_draw_text(37, 5, "FULL TIME", false);

    gfx_draw_rect(33u, 22u, 62u, 23u, true);
    gfx_draw_line(33, 22, 43, 31, true);
    gfx_draw_line(95, 22, 85, 31, true);
    gfx_draw_line(43, 31, 85, 31, true);
    gfx_draw_line(43, 31, 33, 44, true);
    gfx_draw_line(85, 31, 95, 44, true);
    gfx_draw_circle(64, 38, 5, true);
    gfx_draw_line(61, 35, 67, 41, true);
    gfx_draw_line(67, 35, 61, 41, true);

    gfx_fill_rect(22u, 52u, 84u, 12u, true);
    gfx_fill_triangle(29, 54, 29, 61, 36, 57, false);
    em_draw_text(42, 54, "CONTINUE", false);
}

static void em_draw_game_over(const eleven_meter_game_t *game) {
    uint8_t ai_score = (uint8_t)(game->saves + game->misses);

    em_draw_text(37, 2, "GAME OVER", true);
    gfx_draw_line(18, 11, 110, 11, true);

    gfx_fill_rect(16u, 15u, 96u, 12u, true);
    if (game->winner == EM_WINNER_PLAYER) {
        em_draw_text(31, 17, "PLAYER WINS!", false);
    } else if (game->winner == EM_WINNER_AI) {
        em_draw_text(43, 17, "AI WINS!", false);
    } else {
        em_draw_text(46, 17, "NO WINNER", false);
    }

    em_draw_text(13, 32, "YOU", true);
    em_draw_text(97, 32, "CPU", true);
    gfx_draw_number_at(46, 28, game->goals, 2u, true);
    gfx_draw_text_at(46 + 2 * EM_CHAR_W, 28, "-", 2u, true);
    gfx_draw_number_at(46 + 4 * EM_CHAR_W, 28, ai_score, 2u, true);
    if (game->winner == EM_WINNER_PLAYER) {
        gfx_draw_line(13, 40, 30, 40, true);
    } else if (game->winner == EM_WINNER_AI) {
        gfx_draw_line(97, 40, 114, 40, true);
    }

    em_draw_trophy(42);
    em_draw_best(game, 43);

    gfx_draw_rect(1u, 52u, 75u, 12u, true);
    em_draw_text(7, 54, "MODE RETRY", true);
    gfx_fill_rect(78u, 52u, 49u, 12u, true);
    em_draw_text(84, 54, "UP HOME", false);
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
void eleven_meter_game_init(void *context, uint32_t seed) {
    eleven_meter_game_t *game = (eleven_meter_game_t *)context;

    if (game == NULL) {
        return;
    }
    memset(game, 0, sizeof(*game));
    audio_player_init(&game->audio);
    game->random_state = (seed == 0u) ? 0x6D2B79F5u : seed;
    game->difficulty = EM_DIFFICULTY_NORMAL;
    em_score_read(game);
    em_reset_objects(game);
    em_enter_menu(game);
}

void eleven_meter_game_deinit(void *context) {
    eleven_meter_game_t *game = (eleven_meter_game_t *)context;

    if (game != NULL) {
        audio_stop(&game->audio);
    }
}

void eleven_meter_game_update(void *context, uint8_t input_state, uint32_t elapsed_ms) {
    eleven_meter_game_t *game = (eleven_meter_game_t *)context;
    uint8_t pressed;
    uint8_t released;

    if (game == NULL) {
        return;
    }
    pressed = (uint8_t)(input_state & ~game->input_previous);
    released = (uint8_t)(game->input_previous & ~input_state);
    game->input_previous = input_state;
    audio_update(&game->audio, elapsed_ms);
    /* Keep stirring the generator so the keeper does not repeat the same dives. */
    game->random_state ^= elapsed_ms;

    switch (game->state) {
        case ELEVEN_METER_STATE_MENU:
            em_menu_input(game, input_state, pressed, released, elapsed_ms);
            return;
        case ELEVEN_METER_STATE_SHOOTER_WAIT:
            /* Front view of the kit: Down (left), Up (middle), Mode (right). */
            if ((pressed & GAME_INPUT_DOWN) != 0u) {
                em_kick(game, EM_KICK_LEFT);
            } else if ((pressed & GAME_INPUT_UP) != 0u) {
                em_kick(game, EM_KICK_CENTER);
            } else if ((pressed & GAME_INPUT_MODE) != 0u) {
                em_kick(game, EM_KICK_RIGHT);
            }
            break;
        case ELEVEN_METER_STATE_FULL_TIME:
            game->state_ms = (uint16_t)(game->state_ms + elapsed_ms);
            if (((pressed & GAME_INPUT_MODE) != 0u) || (game->state_ms >= EM_FULL_TIME_MS)) {
                em_show_game_over(game);
            }
            return;
        case ELEVEN_METER_STATE_GAME_OVER:
            if ((pressed & GAME_INPUT_MODE) != 0u) {
                em_start_match(game);
            } else if ((pressed & GAME_INPUT_UP) != 0u) {
                em_enter_menu(game);
            }
            return;
        case ELEVEN_METER_STATE_REVEAL:
        case ELEVEN_METER_STATE_ROUND_END:
        default:
            break;
    }

    game->tick_ms = (uint16_t)(game->tick_ms + elapsed_ms);
    while (game->tick_ms >= EM_TICK_MS) {
        game->tick_ms = (uint16_t)(game->tick_ms - EM_TICK_MS);
        em_tick(game);
        if (game->state == ELEVEN_METER_STATE_FULL_TIME) {
            game->tick_ms = 0u;
            break;
        }
    }
}

void eleven_meter_game_draw(const void *context) {
    const eleven_meter_game_t *game = (const eleven_meter_game_t *)context;

    gfx_clear();
    if (game == NULL) {
        return;
    }
    switch (game->state) {
        case ELEVEN_METER_STATE_MENU:
            em_draw_menu(game);
            break;
        case ELEVEN_METER_STATE_FULL_TIME:
            em_draw_full_time();
            break;
        case ELEVEN_METER_STATE_GAME_OVER:
            em_draw_game_over(game);
            break;
        case ELEVEN_METER_STATE_SHOOTER_WAIT:
        case ELEVEN_METER_STATE_REVEAL:
        case ELEVEN_METER_STATE_ROUND_END:
        default:
            em_draw_penalty(game);
            break;
    }
}

bool eleven_meter_game_wants_menu(const void *context) {
    const eleven_meter_game_t *game = (const eleven_meter_game_t *)context;

    return (game != NULL) && game->return_to_menu;
}
