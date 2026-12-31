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
#include <keycodes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MT_NONE,
    MT_DEL,
    MT_RESET,
    MT_RESETALL,
    MT_NUM,
    MT_DOT,
    MT_ADD,
    MT_SUB,
    MT_MUL,
    MT_DIV,
    MT_EQ,
    MT_NEG,
    MT_INV,
    MT_SQR,
    MT_SQRT,
    MT_PERCENT,
};
typedef struct btn btn_t;
struct btn {
    int x, y, w, h;
    char txt[8];
    int math;
    int clr;
};

typedef struct panel panel_t;
struct panel {
    int cols, rows, cells;
    btn_t *btns;
};

// -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=

// Text, then the button: normal, under the mouse, down
static const uint32_t colors[][4] = {
    { TH_ON_ACCENT, TH_ACCENT, TH_ACCENT_OVER, TH_TEXT }, // The result
    { TH_TEXT, TH_TITLE, TH_SELECT, TH_OVER }, // Operations
    { TH_TEXT, TH_BUTTON, TH_OVER, TH_SELECT }, // Digits
};

#define SHOW_H 76 // Height of the result
#define BTN_GAP 7

btn_t btnStandard[] = {
    { 0, 5, 1, 1, "+/-", MT_NEG, 2 },
    { 1, 5, 1, 1, "0", MT_NUM, 2 },
    { 2, 5, 1, 1, ",", MT_DOT, 2 },
    { 3, 5, 1, 1, "=", MT_EQ, 0 },

    { 0, 4, 1, 1, "1", MT_NUM, 2 },
    { 1, 4, 1, 1, "2", MT_NUM, 2 },
    { 2, 4, 1, 1, "3", MT_NUM, 2 },
    { 3, 4, 1, 1, "+", MT_ADD, 1 },

    { 0, 3, 1, 1, "4", MT_NUM, 2 },
    { 1, 3, 1, 1, "5", MT_NUM, 2 },
    { 2, 3, 1, 1, "6", MT_NUM, 2 },
    { 3, 3, 1, 1, "\xe2\x88\x92", MT_SUB, 1 },

    { 0, 2, 1, 1, "7", MT_NUM, 2 },
    { 1, 2, 1, 1, "8", MT_NUM, 2 },
    { 2, 2, 1, 1, "9", MT_NUM, 2 },
    { 3, 2, 1, 1, "\xc3\x97", MT_MUL, 1 },

    { 0, 1, 1, 1, "1/x", MT_INV, 1 },
    { 1, 1, 1, 1, "x\xc2\xb2", MT_SQR, 1 },
    { 2, 1, 1, 1, "\xe2\x88\x9ax", MT_SQRT, 1 },
    { 3, 1, 1, 1, "\xc3\xb7", MT_DIV, 1 },

    { 0, 0, 1, 1, "%", MT_PERCENT, 1 },
    { 1, 0, 1, 1, "CE", MT_RESET, 1 },
    { 2, 0, 1, 1, "C", MT_RESETALL, 1 },
    { 3, 0, 1, 1, "\xe2\x8c\xab", MT_DEL, 1 },
};

btn_t btnScientific[] = {

    { 0, 7, 1, 1, "ln", 0, 1 },
    { 1, 7, 1, 1, "+/-", MT_NEG, 2 },
    { 2, 7, 1, 1, "0", MT_NUM, 2 },
    { 3, 7, 1, 1, ",", 0, 2 },
    { 4, 7, 1, 1, "=", 0, 0 },

    { 0, 6, 1, 1, "log", 0, 1 },
    { 1, 6, 1, 1, "1", MT_NUM, 2 },
    { 2, 6, 1, 1, "2", MT_NUM, 2 },
    { 3, 6, 1, 1, "3", MT_NUM, 2 },
    { 4, 6, 1, 1, "+", 0, 1 },

    { 0, 5, 1, 1, "10^x", 0, 1 },
    { 1, 5, 1, 1, "4", MT_NUM, 2 },
    { 2, 5, 1, 1, "5", MT_NUM, 2 },
    { 3, 5, 1, 1, "6", MT_NUM, 2 },
    { 4, 5, 1, 1, "-", 0, 1 },

    { 0, 4, 1, 1, "x^y", 0, 1 },
    { 1, 4, 1, 1, "7", MT_NUM, 2 },
    { 2, 4, 1, 1, "8", MT_NUM, 2 },
    { 3, 4, 1, 1, "9", MT_NUM, 2 },
    { 4, 4, 1, 1, "\xc3\x97", 0, 1 },

    { 0, 3, 1, 1, "\xe2\x88\x9ax", 0, 1 },
    { 1, 3, 1, 1, "(", 0, 1 },
    { 2, 3, 1, 1, ")", 0, 1 },
    { 3, 3, 1, 1, "x!", 0, 1 },
    { 4, 3, 1, 1, "\xc3\xb7", 0, 1 },

    { 0, 2, 1, 1, "x\xc2\xb2", 0, 1 },
    { 1, 2, 1, 1, "1/x", 0, 1 },
    { 2, 2, 1, 1, "|x|", 0, 1 },
    { 3, 2, 1, 1, "exp", 0, 1 },
    { 4, 2, 1, 1, "mod", 0, 1 },

    { 0, 1, 1, 1, "2nd", 0, 1 },
    { 1, 1, 1, 1, "PI", 0, 1 },
    { 2, 1, 1, 1, "E", 0, 1 },
    { 3, 1, 1, 1, "CE", MT_RESET, 1 },
    { 4, 1, 1, 1, "C", MT_RESETALL, 1 },

    { 0, 0, 2, 1, "Trigo", 0, 1 },
    { 2, 0, 2, 1, "Func", 0, 1 },
    { 4, 0, 1, 1, "\xe2\x8c\xab", MT_DEL, 1 },
};

panel_t pnlStandard = {
    4, 6, 24, btnStandard,
};

panel_t pnlScientific = {
    5, 8, 38, btnScientific,
};

#define DGT_BUF_SZ 64
#define DGT_MAX 18 // What the user can type
char result[DGT_BUF_SZ];
bool viewDirty;
btn_t *overBtn = NULL;
btn_t *downBtn = NULL;
panel_t *_panel = &pnlStandard;
gfx_font_t *fonts[16];

enum {
    FO_BTN,
    FO_H1, // For the result, the largest which fits
    FO_H2,
    FO_H3,
    FO_H4,
    FO_H5,
    FO_H6,
};

// -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=

bool btnSize(gfx_t *win, btn_t *btn, gfx_clip_t *rc)
{
    int sw = win->width - 2 * TH_PAD + BTN_GAP, sh = win->height - SHOW_H - TH_PAD + BTN_GAP;
    int pw = _panel->cols, ph = _panel->rows;
    rc->left = TH_PAD + btn->x * sw / pw;
    rc->right = TH_PAD + (btn->x + btn->w) * sw / pw - BTN_GAP;
    rc->top = SHOW_H + btn->y * sh / ph;
    rc->bottom = SHOW_H + (btn->y + btn->h) * sh / ph - BTN_GAP;
    bool over = win->seat->mouse_x >= rc->left &&
                win->seat->mouse_x < rc->right &&
                win->seat->mouse_y >= rc->top &&
                win->seat->mouse_y < rc->bottom;
    return over;
}

btn_t *hitBtn(gfx_t *win)
{
    for (int i = 0; i < _panel->cells; ++i) {
        btn_t *btn = &_panel->btns[i];
        gfx_clip_t rc;
        bool over = btnSize(win, btn, &rc);
        if (over)
            return btn;
    }
    return NULL;
}

void mouseMove(gfx_t *win)
{
    btn_t *btn = hitBtn(win);
    if (btn != overBtn) {
        overBtn = btn;
        viewDirty = true;
    }
}

void mouseDown(gfx_t *win)
{
    downBtn = overBtn;
    viewDirty = true;
}

// -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=

double total = 0; // Left side of the pending operation
int pending = MT_NONE; // Operation waiting for its right side
bool isFresh = true; // The next digit starts a new number
bool hasValue = false; // There is a number since the last operation
bool isError = false;

// Avoid the need of the math library
double squareRoot(double val)
{
    if (val <= 0)
        return 0;
    double root = val > 1 ? val : 1;
    for (int i = 0; i < 1100; ++i) {
        double next = (root + val / root) / 2;
        if (next >= root)
            break;
        root = next;
    }
    return root;
}

void setResult(double val)
{
    // Neither infinite or invalid
    if (val - val != 0)
        isError = true;
    if (isError)
        strcpy(result, "Error");
    else
        snprintf(result, DGT_BUF_SZ, "%.12g", val == 0 ? 0 : val);
    isFresh = true;
    hasValue = !isError;
}

double compute(double val)
{
    switch (pending) {
    case MT_ADD:
        return total + val;
    case MT_SUB:
        return total - val;
    case MT_MUL:
        return total * val;
    case MT_DIV:
        if (val == 0)
            isError = true;
        return isError ? 0 : total / val;
    default:
        return val;
    }
}

void resetAll()
{
    total = 0;
    pending = MT_NONE;
    isFresh = true;
    hasValue = false;
    isError = false;
    strcpy(result, "0");
}

void typeDigit(const char *txt)
{
    if (isFresh)
        strcpy(result, "0");
    isFresh = false;
    hasValue = true;
    if (strcmp(result, "0") == 0)
        strcpy(result, txt);
    else if (strcmp(result, "-0") == 0)
        strcpy(&result[1], txt);
    else if (strlen(result) < DGT_MAX)
        strcat(result, txt);
}

void doMath(int math, const char *txt)
{
    if (isError)
        resetAll();
    double val = strtod(result, NULL);
    viewDirty = true;

    switch (math) {
    case MT_NUM:
        typeDigit(txt);
        break;
    case MT_DOT:
        if (isFresh)
            typeDigit("0");
        if (strchr(result, '.') == NULL && strlen(result) < DGT_MAX)
            strcat(result, ".");
        break;
    case MT_DEL:
        if (isFresh)
            break;
        result[strlen(result) - 1] = '\0';
        if (strcmp(result, "") == 0 || strcmp(result, "-") == 0)
            strcpy(result, "0");
        break;
    case MT_RESET:
        strcpy(result, "0");
        isFresh = true;
        break;
    case MT_RESETALL:
        resetAll();
        break;
    case MT_NEG:
        hasValue = true;
        if (strcmp(result, "0") == 0)
            break;
        if (result[0] == '-')
            memmove(result, &result[1], strlen(result));
        else {
            memmove(&result[1], result, strlen(result) + 1);
            result[0] = '-';
        }
        break;

    case MT_ADD:
    case MT_SUB:
    case MT_MUL:
    case MT_DIV:
        if (hasValue || pending == MT_NONE)
            setResult(compute(val));
        total = strtod(result, NULL);
        pending = isError ? MT_NONE : math;
        hasValue = false;
        break;
    case MT_EQ:
        setResult(compute(val));
        pending = MT_NONE;
        break;
    case MT_PERCENT:
        // 200 + 10 % is 220
        if (pending == MT_ADD || pending == MT_SUB)
            val *= total;
        setResult(val / 100);
        break;
    case MT_INV:
        isError = val == 0;
        setResult(isError ? 0 : 1 / val);
        break;
    case MT_SQR:
        setResult(val * val);
        break;
    case MT_SQRT:
        isError = val < 0;
        setResult(squareRoot(val));
        break;
    default:
        break;
    }
}

void mouseUp(gfx_t *win)
{
    if (overBtn == downBtn && overBtn != NULL)
        doMath(downBtn->math, downBtn->txt);
    downBtn = NULL;
    viewDirty = true;
}

void keyPress(unsigned key, int mode)
{
    static const struct {
        unsigned key;
        int math;
    } keys[] = {
        { '.', MT_DOT }, { ',', MT_DOT }, { '+', MT_ADD }, { '-', MT_SUB }, { '*', MT_MUL }, { '/', MT_DIV },
        { '=', MT_EQ }, { '\n', MT_EQ }, { '%', MT_PERCENT }, { KEY_BACKSPACE, MT_DEL }, { KEY_ESCAPE, MT_RESETALL },
        { KEY_DELETE, MT_RESET },
    };
    if (mode != 0)
        return;
    if (key >= '0' && key <= '9') {
        char txt[2] = { key, '\0' };
        doMath(MT_NUM, txt);
        return;
    }
    for (size_t i = 0; i < sizeof(keys) / sizeof(*keys); ++i)
        if (keys[i].key == key)
            doMath(keys[i].math, "");
}


// -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=


/* The result as we write it: 1234.5 is shown as 1 234,5 */
static void showResult(char *buf, size_t len)
{
    const char *ptr = result;
    size_t i = 0;
    if (isError) {
        snprintf(buf, len, "Erreur");
        return;
    }
    if (*ptr == '-') {
        i = snprintf(buf, len, "\xe2\x88\x92");
        ptr++;
    }
    for (int digits = strspn(ptr, "0123456789"); *ptr != '\0' && i + 2 < len; ++ptr) {
        buf[i++] = *ptr == '.' ? ',' : *ptr;
        if (--digits > 0 && digits % 3 == 0)
            buf[i++] = ' ';
    }
    buf[i] = '\0';
}

void paint(gfx_t *win)
{
    if (viewDirty == false || gfx_map(win) == NULL)
        return;
    gfx_fill(win, TH_WINDOW, GFX_NOBLEND, NULL);

    char buf[DGT_BUF_SZ * 2];
    gfx_clip_t rc;
    gfx_text_metrics_t m;
    int fh = FO_H1;
    showResult(buf, sizeof(buf));
    gfx_clip_set(&rc, TH_PAD, 0, win->width - 2 * TH_PAD - 8, SHOW_H);
    while (fh < FO_H6 && gfx_measure_text(fonts[fh], buf, &m) == 0 && m.width > rc.right - rc.left)
        ++fh;
    ui_text(win, fonts[fh], buf, TH_TEXT, &rc, UI_RIGHT);

    for (int i = 0; i < _panel->cells; ++i) {
        btn_t *btn = &_panel->btns[i];
        const uint32_t *clr = colors[btn->clr];
        btnSize(win, btn, &rc);
        int state = btn != overBtn ? 1 : (btn == downBtn ? 3 : 2);
        ui_round(win, clr[state], &rc, TH_RADIUS_ITEM);
        ui_text(win, fonts[FO_BTN], btn->txt, clr[0], &rc, UI_CENTER);
    }

    gfx_flip(win, NULL);
    viewDirty = false;
}

int main()
{
    gfx_t *win = gfx_create_window(272, 424);
    if (win == NULL) {
        fprintf(stderr, "calc: unable to open a window\n");
        return 1;
    }
    gfx_set_caption(win, "Calculatrice", 0);
    static const float sizes[] = { 14.25f, 25.5f, 21, 17, 14, 11, 9 };
    for (int i = FO_BTN; i <= FO_H6; ++i)
        fonts[i] = ui_font(sizes[i], GFXFT_REGULAR);


    strcpy(result, "0");
    viewDirty = true;

    gfx_msg_t msg;
    gfx_timer(0, 50);
    while (gfx_poll(&msg) == 0) {
        gfx_handle(&msg);
        if (msg.message == GFX_EV_TIMER)
            paint(win);
        else if (msg.message == GFX_EV_QUIT)
            break;
        else if (msg.message == GFX_EV_BTNDOWN)
            mouseDown(win);
        else if (msg.message == GFX_EV_BTNUP)
            mouseUp(win);
        else if (msg.message == GFX_EV_MOUSEMOVE)
            mouseMove(win);
        else if (msg.message == GFX_EV_KEYPRESS)
            keyPress(msg.param1, msg.param2);
        else if (msg.message == GFX_EV_RESIZE)
            viewDirty = true;
    }

    gfx_destroy(win);
    return 0;
}
