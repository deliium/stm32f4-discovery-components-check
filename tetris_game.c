#include "tetris_game.h"

#include <stddef.h>

/**
 * Два модуля 8×8 друг над другом: стакан 8 столбцов × 16 рядов (вся высота столбца).
 * В одной транзакции SPI у обоих чипов общий номер строки SCAN (DIG0..DIG7); байты — два «этажа».
 */
#define BOARD_W          8U
#define BOARD_H          (8U * (uint32_t)APP_MAX7219_NUM_DEVICES)
#define X_OFF            0U

#ifndef TETRIS_STACK_INVERT_SEGMENT
/** 1 — логические ряды 0..7 рисуем на «другом» чипе в цепочке (если верх по SPI ≠ верх по корпусу). */
#define TETRIS_STACK_INVERT_SEGMENT 1
#endif

#define GRAVITY_MS       520U
#define SOFT_DROP_MS     58U

#define GLYPH_T_ROWS     8U

static const uint8_t GLYPH_T[GLYPH_T_ROWS] = {
    0xFFU, 0xFFU, 0x18U, 0x18U, 0x18U, 0x18U, 0x18U, 0x24U,
};

static const uint8_t GLYPH_G[GLYPH_T_ROWS] = {
    0x7EU, 0xC3U, 0xC0U, 0xCEU, 0xC3U, 0xC3U, 0x7EU, 0x00U,
};

static const uint8_t GLYPH_O[GLYPH_T_ROWS] = {
    0x7EU, 0xC3U, 0xC3U, 0xC3U, 0xC3U, 0xC3U, 0x7EU, 0x00U,
};

/** Единственная ориентация на фигуру: смещения клеток от опорной точки (верх-лево bbox). */
static const int8_t CELLS[7][4][2] = {
    { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 } },
    { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } },
    { { 0, 1 }, { 1, 0 }, { 1, 1 }, { 1, 2 } },
    { { 0, 1 }, { 0, 2 }, { 1, 0 }, { 1, 1 } },
    { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 2 } },
    { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 1, 2 } },
    { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 1, 0 } },
};

typedef enum {
    TR_TITLE     = 0,
    TR_PLAY      = 1,
    TR_GAME_OVER = 2,
} tetris_mode_t;

static tetris_mode_t s_mode;
static uint32_t s_rng;
static uint8_t s_board[BOARD_H][BOARD_W];
static uint8_t s_type;
static uint8_t s_rot;
static int8_t s_pr;
static int8_t s_pc;
static uint32_t s_next_gravity;
static uint32_t s_next_soft;
/** Запрет двух одинаковых фигур подряд: после спавна при следующем выборе избегаем этого типа. */
static bool s_have_prev_spawn;
static uint8_t s_prev_spawn_type;

static uint32_t rnd_u32(void)
{
    s_rng ^= s_rng << 13U;
    s_rng ^= s_rng >> 17U;
    s_rng ^= s_rng << 5U;
    return s_rng;
}

static void board_clear(void)
{
    uint32_t r;
    uint32_t c;

    for (r = 0U; r < BOARD_H; r++) {
        for (c = 0U; c < BOARD_W; c++) {
            s_board[r][c] = 0U;
        }
    }
}

static bool cell_blocks(int8_t rr, int8_t cc)
{
    if (cc < 0 || cc >= (int8_t)BOARD_W) {
        return true;
    }
    if (rr >= (int8_t)BOARD_H) {
        return true;
    }
    if (rr < 0) {
        return false;
    }
    return s_board[(uint32_t)rr][(uint32_t)cc] != 0U;
}

static void piece_normalize(int8_t w[4][2])
{
    int8_t minr;
    int8_t minc;
    uint32_t k;

    minr = w[0][0];
    minc = w[0][1];
    for (k = 1U; k < 4U; k++) {
        if (w[k][0] < minr) {
            minr = w[k][0];
        }
        if (w[k][1] < minc) {
            minc = w[k][1];
        }
    }
    for (k = 0U; k < 4U; k++) {
        w[k][0] = (int8_t)(w[k][0] - minr);
        w[k][1] = (int8_t)(w[k][1] - minc);
    }
}

/** Смещения клеток [row][col] для типа и поворота 0..3 (90° по часовой за шаг). */
static void piece_offsets(uint8_t type, uint8_t rot, int8_t out[4][2])
{
    uint32_t k;
    uint32_t step;
    int8_t w[4][2];

    if (type >= 7U) {
        return;
    }
    for (k = 0U; k < 4U; k++) {
        w[k][0] = CELLS[type][k][0];
        w[k][1] = CELLS[type][k][1];
    }
    for (step = 0U; step < (uint32_t)(rot % 4U); step++) {
        for (k = 0U; k < 4U; k++) {
            int8_t r = w[k][0];
            int8_t c = w[k][1];

            w[k][0] = c;
            w[k][1] = (int8_t)(-r);
        }
        piece_normalize(w);
    }
    for (k = 0U; k < 4U; k++) {
        out[k][0] = w[k][0];
        out[k][1] = w[k][1];
    }
}

static bool piece_fits_at(uint8_t type, uint8_t rot, int8_t br, int8_t bc)
{
    int8_t ofs[4][2];
    uint32_t k;

    if (type >= 7U) {
        return false;
    }
    piece_offsets(type, rot, ofs);
    for (k = 0U; k < 4U; k++) {
        int8_t rr = (int8_t)(br + ofs[k][0]);
        int8_t cc = (int8_t)(bc + ofs[k][1]);

        if (cell_blocks(rr, cc)) {
            return false;
        }
    }
    return true;
}

static bool try_rotate(void)
{
    uint8_t new_r = (uint8_t)((s_rot + 1U) % 4U);
    int8_t dd;

    if (piece_fits_at(s_type, new_r, s_pr, s_pc)) {
        s_rot = new_r;
        return true;
    }
    for (dd = -2; dd <= 2; dd++) {
        if (piece_fits_at(s_type, new_r, s_pr, (int8_t)(s_pc + dd))) {
            s_pc = (int8_t)(s_pc + dd);
            s_rot = new_r;
            return true;
        }
    }
    return false;
}

static void lock_piece(void)
{
    int8_t ofs[4][2];
    uint32_t k;

    piece_offsets(s_type, s_rot, ofs);
    for (k = 0U; k < 4U; k++) {
        int8_t rr = (int8_t)(s_pr + ofs[k][0]);
        int8_t cc = (int8_t)(s_pc + ofs[k][1]);

        if (rr >= 0 && rr < (int8_t)BOARD_H && cc >= 0 && cc < (int8_t)BOARD_W) {
            s_board[(uint32_t)rr][(uint32_t)cc] = 1U;
        }
    }
}

static bool row_is_full(int8_t r)
{
    uint32_t c;

    for (c = 0U; c < BOARD_W; c++) {
        if (s_board[(uint32_t)r][c] == 0U) {
            return false;
        }
    }
    return true;
}

static void crush_lines(void)
{
    int8_t dst;
    int8_t src;

    dst = (int8_t)BOARD_H - 1;
    for (src = (int8_t)BOARD_H - 1; src >= 0; src--) {
        if (row_is_full(src)) {
            continue;
        }
        if (src != dst) {
            uint32_t c;

            for (c = 0U; c < BOARD_W; c++) {
                s_board[(uint32_t)dst][c] = s_board[(uint32_t)src][c];
            }
        }
        dst--;
    }
    for (; dst >= 0; dst--) {
        uint32_t c;

        for (c = 0U; c < BOARD_W; c++) {
            s_board[(uint32_t)dst][c] = 0U;
        }
    }
}

/**
 * Спавн только с верхом bbox на строке 0. Иначе фигура «протискивается» отрицательными
 * строками (выше поля они не блокируются), и верх стакана никогда не означает конец игры.
 */
static uint8_t random_piece_type(void)
{
    uint8_t t;

    if (s_have_prev_spawn) {
        uint8_t avoid = s_prev_spawn_type;

        t = (uint8_t)(rnd_u32() % 7U);
        if (t == avoid) {
            t = (uint8_t)((avoid + 1U + (rnd_u32() % 6U)) % 7U);
        }
    } else {
        t = (uint8_t)(rnd_u32() % 7U);
    }
    return t;
}

static bool spawn_piece(uint32_t now_ms)
{
    s_type = random_piece_type();
    s_rot = 0U;
    /* Опорная колонка bbox 4×4 по центру ширины стакана. */
    s_pc = (int8_t)(((int)BOARD_W - 4) / 2);
    if (!piece_fits_at(s_type, s_rot, 0, s_pc)) {
        return false;
    }
    s_pr = 0;
    s_next_gravity = now_ms + GRAVITY_MS;
    s_next_soft = now_ms + SOFT_DROP_MS;
    s_have_prev_spawn = true;
    s_prev_spawn_type = s_type;
    return true;
}

static void frame_clear(uint8_t (*fb)[APP_MAX7219_NUM_DEVICES])
{
    uint32_t r;
    uint32_t d;

    for (r = 0U; r < 8U; r++) {
        for (d = 0U; d < (uint32_t)APP_MAX7219_NUM_DEVICES; d++) {
            fb[r][d] = 0U;
        }
    }
}

static uint32_t stack_digit_row_from_game_y(uint32_t game_y)
{
    return game_y % 8U;
}

/** Сегмент 0 = ряды 0..7, 1 = 8..15, … сверху вниз в логике игры. */
static uint32_t stack_seg_from_game_y(uint32_t game_y)
{
    return game_y / 8U;
}

static uint32_t stack_chip_index(uint32_t seg)
{
#if TETRIS_STACK_INVERT_SEGMENT
    return ((uint32_t)APP_MAX7219_NUM_DEVICES - 1U) - seg;
#else
    return seg;
#endif
}

static void draw_pixel(uint8_t (*fb)[APP_MAX7219_NUM_DEVICES], uint32_t x, uint32_t y, bool on)
{
    uint32_t digit_row;
    uint32_t chip;
    uint32_t seg;
    uint8_t bit;

    if (x >= BOARD_W || y >= BOARD_H) {
        return;
    }

    digit_row = stack_digit_row_from_game_y(y);
    seg = stack_seg_from_game_y(y);

    if (seg >= (uint32_t)APP_MAX7219_NUM_DEVICES) {
        return;
    }

    chip = stack_chip_index(seg);
    bit = (uint8_t)(1U << (7U - x));
    if (on) {
        fb[digit_row][chip] |= bit;
    } else {
        fb[digit_row][chip] = (uint8_t)(fb[digit_row][chip] & (uint8_t)~bit);
    }
}

static void draw_title(uint8_t (*fb)[APP_MAX7219_NUM_DEVICES])
{
    uint32_t r;
    uint32_t d;

    frame_clear(fb);
    for (d = 0U; d < (uint32_t)APP_MAX7219_NUM_DEVICES; d++) {
        for (r = 0U; r < GLYPH_T_ROWS; r++) {
            fb[r][d] = GLYPH_T[r];
        }
    }
}

/** Горизонтальное отражение строки 8×1: бит 7 — колонка 0 (лево на матрице). */
static uint8_t glyph_row_mirror_h(uint8_t row)
{
    uint8_t v = row;
    uint8_t r = 0U;
    uint32_t i;

    for (i = 0U; i < 8U; i++) {
        r = (uint8_t)((r << 1) | (v & 1U));
        v >>= 1;
    }
    return r;
}

/** Верхний матричный модуль — сегмент 0 поля, нижний — сегмент 1 (с учётом stack_chip_index). */
static void draw_game_over(uint8_t (*fb)[APP_MAX7219_NUM_DEVICES])
{
    uint32_t r;
    uint32_t chip_top;
    uint32_t chip_bot;

    frame_clear(fb);
    chip_top = stack_chip_index(0U);
    chip_bot = stack_chip_index(1U);
    for (r = 0U; r < GLYPH_T_ROWS; r++) {
        fb[r][chip_top] = glyph_row_mirror_h(GLYPH_G[r]);
        fb[r][chip_bot] = glyph_row_mirror_h(GLYPH_O[r]);
    }
}

static bool any_button_press(Buttons const *btn)
{
    if (btn == NULL) {
        return false;
    }
    return btn->pa0_press_edge || btn->pa2_press_edge || btn->pa1_move_tick ||
           btn->pa3_move_tick;
}

static void draw_playfield(uint8_t (*fb)[APP_MAX7219_NUM_DEVICES])
{
    uint32_t r;
    uint32_t c;
    uint32_t k;

    frame_clear(fb);
    for (r = 0U; r < BOARD_H; r++) {
        for (c = 0U; c < BOARD_W; c++) {
            if (s_board[r][c] != 0U) {
                draw_pixel(fb, c + X_OFF, r, true);
            }
        }
    }
    {
        int8_t ofs[4][2];

        piece_offsets(s_type, s_rot, ofs);
        for (k = 0U; k < 4U; k++) {
            int8_t rr = (int8_t)(s_pr + ofs[k][0]);
            int8_t cc = (int8_t)(s_pc + ofs[k][1]);

            if (rr >= 0 && rr < (int8_t)BOARD_H && cc >= 0 && cc < (int8_t)BOARD_W) {
                draw_pixel(fb, (uint32_t)cc + X_OFF, (uint32_t)rr, true);
            }
        }
    }
}

static bool try_move_down(uint32_t now_ms)
{
    if (piece_fits_at(s_type, s_rot, (int8_t)(s_pr + 1), s_pc)) {
        s_pr++;
        s_next_gravity = now_ms + GRAVITY_MS;
        s_next_soft = now_ms + SOFT_DROP_MS;
        return true;
    }
    return false;
}

void tetris_init(uint32_t now_ms)
{
    s_rng = 0xC0FFEEU ^ (now_ms * 2654435761U);
    s_mode = TR_TITLE;
    board_clear();
    s_have_prev_spawn = false;
}

void tetris_step(uint32_t now_ms, Buttons const *btn, uint8_t (*frame)[APP_MAX7219_NUM_DEVICES])
{
    if (frame == NULL) {
        return;
    }

    if (s_mode == TR_TITLE) {
        draw_title(frame);
        if ((btn != NULL) && (btn->pa0_press_edge || btn->pa2_press_edge)) {
            s_mode = TR_PLAY;
            board_clear();
            s_have_prev_spawn = false;
            if (!spawn_piece(now_ms)) {
                s_mode = TR_TITLE;
            }
        }
        return;
    }

    if (s_mode == TR_GAME_OVER) {
        draw_game_over(frame);
        if (any_button_press(btn)) {
            s_mode = TR_TITLE;
            board_clear();
            s_have_prev_spawn = false;
        }
        return;
    }

    if (btn != NULL) {
        if (btn->pa0_press_edge) {
            (void)try_rotate();
        }
        if (btn->pa1_move_tick && piece_fits_at(s_type, s_rot, s_pr, (int8_t)(s_pc - 1))) {
            s_pc--;
        }
        if (btn->pa3_move_tick && piece_fits_at(s_type, s_rot, s_pr, (int8_t)(s_pc + 1))) {
            s_pc++;
        }
    }

    if (btn != NULL && btn->pa2_held) {
        if ((int32_t)(now_ms - s_next_soft) >= 0) {
            if (!try_move_down(now_ms)) {
                lock_piece();
                crush_lines();
                if (!spawn_piece(now_ms)) {
                    board_clear();
                    s_mode = TR_GAME_OVER;
                }
            }
        }
    } else if ((int32_t)(now_ms - s_next_gravity) >= 0) {
        if (!try_move_down(now_ms)) {
            lock_piece();
            crush_lines();
            if (!spawn_piece(now_ms)) {
                board_clear();
                s_mode = TR_GAME_OVER;
            }
        }
    }

    if (s_mode == TR_GAME_OVER) {
        draw_game_over(frame);
        return;
    }
    draw_playfield(frame);
}
