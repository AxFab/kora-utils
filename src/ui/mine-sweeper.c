/*
 *      This file is part of the KoraOS project.
 *  Copyright (C) 2015  <Fabien Bavent>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU Affero General Public License as
 *  published by the Free Software Foundation, either version 3 of the
 *  License, or (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU Affero General Public License for more details.
 *
 *  You should have received a copy of the GNU Affero General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *   - - - - - - - - - - - - - - -
 */
#include "theme.h"
#include <gfx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>

#define MS_BOMB 1
#define MS_SHOW 2
#define MS_MARK 4

typedef struct cell cell_t;

struct cell {
    int bombs;
    int mark;
};

struct board {
    int rows, cols;
    int bombs, showns;
    int init_bomb;
    bool lock, dirty;
    cell_t *board;
    gfx_t *win;
    gfx_font_t* font;
    gfx_font_t* fontHead;
    int over; // Cell under the mouse, OVER_FACE or OVER_NONE
    int time;
    int score;
    int marked;
    time_t start;
};

struct board _;


#define OVER_NONE -1
#define OVER_FACE -2

#define HEAD_H 64
#define FACE_SZ 40
#define CELL_SZ 24 // At the start, it follows the size of the window

// How many bombs around, up to 8
static const uint32_t num_colors[] = {
    TH_TEXT, 0x6ea8ff, 0x55cf8c, 0xff7f78, 0xb99cff, 0xf5a65b, 0x4fd6d3, 0xf2d16b, TH_TEXT,
};

// -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=

/* The signs are on a grid of 24x24 */
static float dist2(float x, float y, float cx, float cy)
{
    return (x - cx) * (x - cx) + (y - cy) * (y - cy);
}

static bool sign_bomb(float x, float y, float size)
{
    float u = x - size / 2, v = y - size / 2;
    float d = u * u + v * v;
    if (d <= 36)
        return true;
    return d <= 90 && (u * u <= 1.2f || v * v <= 1.2f || (u - v) * (u - v) <= 2.4f || (u + v) * (u + v) <= 2.4f);
}

static bool sign_flag(float x, float y, float size)
{
    if (x >= 6 && x <= 8.2f)
        return y >= 3 && y <= size - 3;
    return x > 8.2f && x <= 19 && y >= 3 + (x - 8.2f) * .46f && y <= 13 - (x - 8.2f) * .46f;
}

static bool sign_face(float x, float y)
{
    float d = dist2(x, y, 12, 12);
    return (d <= 110 && d >= 72) || dist2(x, y, 8.6f, 9.8f) <= 2 || dist2(x, y, 15.4f, 9.8f) <= 2;
}

static bool sign_smile(float x, float y, float size)
{
    float d = dist2(x, y, size / 2, 11.5f);
    return sign_face(x, y) || (y >= 13.6f && d >= 17 && d <= 34);
}

static bool sign_laugh(float x, float y, float size)
{
    return sign_face(x, y) || (y >= 13 && dist2(x, y, size / 2, 13) <= 25);
}

static bool sign_sad(float x, float y, float size)
{
    float d = dist2(x, y, size / 2, 18.5f);
    return sign_face(x, y) || (y <= 16.4f && d >= 12 && d <= 26);
}

// -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=

/* Size of the cells, and position of the first one */
static int board_place(int *left, int *top)
{
    int cw = (_.win->width - TH_PAD * 2) / _.cols;
    int ch = (_.win->height - HEAD_H - TH_PAD) / _.rows;
    int sz = cw < ch ? cw : ch;
    *left = (_.win->width - sz * _.cols) / 2;
    *top = HEAD_H + (_.win->height - HEAD_H - TH_PAD - sz * _.rows) / 2;
    return sz;
}

static void face_place(gfx_clip_t *rc)
{
    gfx_clip_set(rc, (_.win->width - FACE_SZ) / 2, (HEAD_H - FACE_SZ) / 2, FACE_SZ, FACE_SZ);
}

/* What is under the mouse: a cell, OVER_FACE or OVER_NONE */
static int over()
{
    int left, top;
    int x = _.win->seat->mouse_x, y = _.win->seat->mouse_y;
    gfx_clip_t rc;
    face_place(&rc);
    if (x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom)
        return OVER_FACE;
    int sz = board_place(&left, &top);
    if (sz <= 0 || x < left || y < top || x >= left + sz * _.cols || y >= top + sz * _.rows)
        return OVER_NONE;
    return (y - top) / sz * _.cols + (x - left) / sz;
}

static void paint_head()
{
    char buf[32];
    gfx_clip_t rc;
    int time_ = _.showns != 0 ? _.time : 0;
    gfx_clip_set(&rc, TH_PAD + 4, 0, _.win->width / 2, HEAD_H);
    snprintf(buf, sizeof(buf), "%d:%02d", time_ / 60, time_ % 60);
    ui_text(_.win, _.fontHead, buf, TH_TEXT, &rc, UI_LEFT);

    gfx_text_metrics_t m;
    gfx_clip_set(&rc, _.win->width / 2, 0, _.win->width / 2 - TH_PAD - 4, HEAD_H);
    snprintf(buf, sizeof(buf), "%d / %d", _.marked, _.bombs);
    ui_text(_.win, _.fontHead, buf, TH_TEXT, &rc, UI_RIGHT);
    gfx_measure_text(_.fontHead, buf, &m);
    ui_shape(_.win, TH_ACCENT, rc.right - m.width - 28, HEAD_H / 2 - 10, 20, 24, sign_flag);

    // A new game
    bool on = _.over == OVER_FACE;
    face_place(&rc);
    if (_.score == 1) {
        ui_round(_.win, on ? TH_ACCENT_OVER : TH_ACCENT, &rc, TH_RADIUS_ITEM);
        ui_shape(_.win, TH_ON_ACCENT, rc.left + 8, rc.top + 8, FACE_SZ - 16, 24, sign_laugh);
    } else {
        ui_round(_.win, on ? TH_OVER : TH_BUTTON, &rc, TH_RADIUS_ITEM);
        ui_shape(_.win, TH_TEXT, rc.left + 8, rc.top + 8, FACE_SZ - 16, 24, _.score == 0 ? sign_smile : sign_sad);
    }
}

static void paint_cell(int k, const gfx_clip_t *rc)
{
    const cell_t *cell = &_.board[k];
    bool shown = cell->mark & MS_SHOW, bomb = cell->mark & MS_BOMB, flag = cell->mark & MS_MARK;
    int size = rc->right - rc->left;
    uint32_t color = _.over == k && _.score == 0 ? TH_OVER : TH_BUTTON;
    if (shown)
        color = bomb ? TH_ERROR : TH_FIELD;
    ui_round(_.win, color, rc, size / 5);

    int sign = size * 3 / 4;
    int x = rc->left + (size - sign) / 2, y = rc->top + (size - sign) / 2;
    if (shown && !bomb && cell->bombs != 0) {
        char tmp[2] = { '0' + cell->bombs, '\0' };
        ui_text(_.win, _.font, tmp, num_colors[cell->bombs], rc, UI_CENTER);
    } else if (flag) // At the end, a wrong one is red
        ui_shape(_.win, _.score != 0 && !bomb ? TH_ERROR : TH_ACCENT, x, y, sign, 24, sign_flag);
    else if (bomb && (shown || _.score != 0))
        ui_shape(_.win, shown ? TH_TEXT : TH_TEXT_DIM, x, y, sign, 24, sign_bomb);
}

void paint()
{
    if (!_.dirty || gfx_map(_.win) == NULL)
        return;
    gfx_fill(_.win, TH_WINDOW, GFX_NOBLEND, NULL);
    if (_.showns != 0 && _.score == 0)
        _.time = time(NULL) - _.start;
    paint_head();

    int left, top;
    int sz = board_place(&left, &top);
    for (int k = 0; k < _.rows * _.cols && sz > 2; ++k) {
        gfx_clip_t rc;
        gfx_clip_set(&rc, left + k % _.cols * sz + 1, top + k / _.cols * sz + 1, sz - 2, sz - 2);
        paint_cell(k, &rc);
    }

    gfx_flip(_.win, NULL);
    _.dirty = false;
}

void init()
{
    _.bombs = _.init_bomb;
    _.showns = 0;
    _.score = 0;
    _.marked = 0;
    _.dirty = true;
    if (_.board != NULL)
        free(_.board);
    _.board = calloc(_.rows * _.cols, sizeof(cell_t));
    int bombs = _.bombs;
    while (bombs > 0) {
        int y = rand() % _.rows;
        int x = rand() % _.cols;
        int k = y * _.cols + x;
        if (_.board[k].mark & MS_BOMB)
            continue;
        _.board[k].mark |= MS_BOMB;
        bombs--;
    }

    for (int i = 0, n = _.rows * _.cols; i < n; ++i) {
        int x = i / _.rows;
        int y = i % _.rows;
        int k = y * _.cols + x;
        if (_.board[k].mark & MS_BOMB)
            continue;
        if (x > 0) {
            if (y > 0)
                if (_.board[k - _.cols - 1].mark & MS_BOMB)
                    _.board[k].bombs++;
            if (_.board[k - 1].mark & MS_BOMB)
                _.board[k].bombs++;
            if (y < _.rows - 1)
                if (_.board[k + _.cols - 1].mark & MS_BOMB)
                    _.board[k].bombs++;
        }
        {
            if (y > 0)
                if (_.board[k - _.cols].mark & MS_BOMB)
                    _.board[k].bombs++;
            if (y < _.rows - 1)
                if (_.board[k + _.cols].mark & MS_BOMB)
                    _.board[k].bombs++;
        }
        if (x < _.cols - 1) {
            if (y > 0)
                if (_.board[k - _.cols + 1].mark & MS_BOMB)
                    _.board[k].bombs++;
            if (_.board[k + 1].mark & MS_BOMB)
                _.board[k].bombs++;
            if (y < _.rows - 1)
                if (_.board[k + _.cols + 1].mark & MS_BOMB)
                    _.board[k].bombs++;
        }
    }
}

void reveals(int x, int y)
{
    int k = y * _.cols + x;
    if (_.board[k].mark & MS_SHOW)
        return;
    if (_.board[k].bombs != 0) {
        _.board[k].mark |= MS_SHOW;
        _.showns++;
        return;
    }

    _.board[k].mark |= MS_SHOW;
    _.showns++;
    if (x > 0) {
        if (y > 0)
            reveals(x - 1, y - 1);
        reveals(x - 1, y);
        if (y < _.rows - 1)
            reveals(x - 1, y + 1);
    }
    {
        if (y > 0)
            reveals(x, y - 1);
        reveals(x, y);
        if (y < _.rows - 1)
            reveals(x, y + 1);
    }
    if (x < _.cols - 1) {
        if (y > 0)
            reveals(x + 1, y - 1);
        reveals(x + 1, y);
        if (y < _.rows - 1)
            reveals(x + 1, y + 1);
    }
}

void click()
{
    int k = over();
    if (k == OVER_FACE) {
        init();
        return;
    }
    if (_.score != 0 || k < 0)
        return;

    int x = k % _.cols;
    int y = k / _.cols;
    if (_.board[k].mark & (MS_SHOW | MS_MARK))
        return;

    _.dirty = true;
    _.board[k].mark |= MS_SHOW;
    if (_.showns == 0)
        _.start = time(NULL);
    _.showns++;
    if (_.board[k].mark & MS_BOMB) {
        _.score = -1;
        if (_.showns <= 1) {
            init();
            click();
        }
    } else if (_.board[k].bombs == 0) {
        _.board[k].mark &= ~MS_SHOW;
        _.showns--;
        reveals(x, y);
    } 
    
    if (_.score == 0 && _.showns + _.bombs >= _.rows * _.cols) {
        _.score = 1;
    }
}

void mark()
{
    int k = over();
    if (_.score != 0 || k < 0)
        return;
    if (_.board[k].mark & MS_SHOW)
        return;

    _.board[k].mark ^= MS_MARK;
    if (_.board[k].mark & MS_MARK)
        _.marked++;
    else
        _.marked--;
    _.dirty = true;
}

#define MINE_LEVEL 2

int main()
{
    srand((unsigned)time(NULL));
    _.font = ui_font(11.25f, GFXFT_SEMIBOLD);
    _.fontHead = ui_font(15, GFXFT_REGULAR);
    _.over = OVER_NONE;
    _.board = NULL;

#if MINE_LEVEL == 1
    _.rows = 10;
    _.cols = 10;
    _.init_bomb = 15;
#elif MINE_LEVEL == 2
    _.rows = 15;
    _.cols = 20;
    _.init_bomb = 50;
#elif MINE_LEVEL == 3
    _.rows = 25;
    _.cols = 35;
    _.init_bomb = 150;
#else
    _.rows = 25;
    _.cols = 25;
    _.init_bomb = 150;
#endif
    _.win = gfx_create_window(_.cols * CELL_SZ + TH_PAD * 2, _.rows * CELL_SZ + HEAD_H + TH_PAD);
    if (_.win == NULL) {
        fprintf(stderr, "mine-sweeper: unable to open a window\n");
        return 1;
    }
    gfx_set_caption(_.win, "Démineur", 0);
    printf("Board %dx%d (%d bombs - %.1f%%)\n", _.rows, _.cols, _.init_bomb, (float)_.init_bomb * 100 / (_.rows * _.cols));

    gfx_msg_t msg;
    init();
    gfx_timer(0, 50);
    int dl = 500 / 50;
    while (gfx_poll(&msg) == 0 && msg.message != GFX_EV_QUIT) {
        gfx_handle(&msg);
        switch (msg.message) {
        case GFX_EV_TIMER:
            if (--dl == 0) {
                _.dirty = _.dirty || (_.showns != 0 && _.score == 0); // The time
                dl = 500 / 50;
            }
            paint();
            break;
        case GFX_EV_RESIZE:
            _.dirty = true;
            break;
        case GFX_EV_MOUSEMOVE: {
            int k = over();
            _.dirty = _.dirty || k != _.over;
            _.over = k;
            break;
        }
        case GFX_EV_BTNUP:
            if (msg.param1 == 1)
                click();
            else if (msg.param1 == 2)
                mark();
            break;
        }
    }

    gfx_destroy(_.win);
    return 0;
}
