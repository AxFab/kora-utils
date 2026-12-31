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
#ifndef _UI_THEME_H
#define _UI_THEME_H 1

#include <gfx.h>
#include <string.h>

/* The look of the graphical tools. The colors have the same names and values as
 * on the window manager: kora-desktop/winmgr/theme.h. Sizes are in pixels, and
 * those of the fonts in points for 96 dpi: 0.75 point is one pixel. */

#define TH_FIELD 0x1b1e23
#define TH_WINDOW 0x22252b
#define TH_TITLE 0x2b2f37
#define TH_BUTTON 0x343943
#define TH_SELECT 0x3a404b
#define TH_OVER 0x454c59 // A button under the mouse
#define TH_TEXT 0xeef0f4
#define TH_TEXT_DIM 0xa4abb9
#define TH_ACCENT 0x2cc0bd
#define TH_ON_ACCENT 0x06201f
#define TH_ACCENT_OVER 0x5ad6d3
#define TH_ERROR 0xc9434f

#define TH_RADIUS_ITEM 7
#define TH_PAD 12

enum { UI_LEFT, UI_CENTER, UI_RIGHT };

/* Is this point inside of a shape? */
typedef bool (*ui_shape_t)(float x, float y, float size);

/* Mix two colors, `part` goes from 0 to 256 */
static inline uint32_t ui_mix(uint32_t low, uint32_t upr, uint32_t part)
{
    uint32_t rb = ((low & 0xff00ff) * (256 - part) + (upr & 0xff00ff) * part) >> 8;
    uint32_t g = ((low & 0xff00) * (256 - part) + (upr & 0xff00) * part) >> 8;
    return 0xff000000 | (rb & 0xff00ff) | (g & 0xff00);
}

/* Draw a shape on a square, by looking at 4x4 points on each pixel. The points
 * go from 0 to `unit`. */
static inline void ui_shape(gfx_t *win, uint32_t color, int left, int top, int size, float unit, ui_shape_t shape)
{
    for (int y = 0; y < size; ++y) {
        if (top + y < 0 || top + y >= win->height)
            continue;
        uint32_t *row = (uint32_t *)&win->pixels[(top + y) * win->pitch];
        for (int x = 0; x < size; ++x) {
            int count = 0;
            if (left + x < 0 || left + x >= win->width)
                continue;
            for (int k = 0; k < 16; ++k)
                count += shape((x + (k % 4) * .25f + .125f) * unit / size, (y + (k / 4) * .25f + .125f) * unit / size, unit);
            if (count != 0)
                row[left + x] = ui_mix(row[left + x], color, count * 16);
        }
    }
}

static inline bool ui_in_top_left(float x, float y, float r)
{
    return (r - x) * (r - x) + (r - y) * (r - y) <= r * r;
}

static inline bool ui_in_top_right(float x, float y, float r)
{
    return x * x + (r - y) * (r - y) <= r * r;
}

static inline bool ui_in_bottom_left(float x, float y, float r)
{
    return (r - x) * (r - x) + y * y <= r * r;
}

static inline bool ui_in_bottom_right(float x, float y, float r)
{
    return x * x + y * y <= r * r;
}

/* Fill a rectangle with rounded corners */
static inline void ui_round(gfx_t *win, uint32_t color, const gfx_clip_t *rc, int radius)
{
    int width = rc->right - rc->left, height = rc->bottom - rc->top;
    if (width <= 0 || height <= 0)
        return;
    if (radius > width / 2)
        radius = width / 2;
    if (radius > height / 2)
        radius = height / 2;
    gfx_clip_t part;
    gfx_clip_set(&part, rc->left + radius, rc->top, width - radius * 2, radius);
    gfx_fill(win, color, GFX_NOBLEND, &part);
    gfx_clip_set(&part, rc->left, rc->top + radius, width, height - radius * 2);
    gfx_fill(win, color, GFX_NOBLEND, &part);
    gfx_clip_set(&part, rc->left + radius, rc->bottom - radius, width - radius * 2, radius);
    gfx_fill(win, color, GFX_NOBLEND, &part);
    ui_shape(win, color, rc->left, rc->top, radius, radius, ui_in_top_left);
    ui_shape(win, color, rc->right - radius, rc->top, radius, radius, ui_in_top_right);
    ui_shape(win, color, rc->left, rc->bottom - radius, radius, radius, ui_in_bottom_left);
    ui_shape(win, color, rc->right - radius, rc->bottom - radius, radius, radius, ui_in_bottom_right);
}

/* The font of the desktop, or the nearest one on another system */
static inline gfx_font_t *ui_font(float size, int style)
{
    static const char *names[] = { "Inter", "Helvetica Neue", "Arial" };
    for (int i = 0; i < 3; ++i) {
        gfx_font_t *font = gfx_font(names[i], size, style);
        if (font->mode == GFX_FT_BITFONT || strcmp(font->family, names[i]) == 0)
            return font;
        gfx_clear_font(font);
    }
    return gfx_font("Inter", size, style); // Any font
}

/* Write on one line, on the middle of the height of `rc` */
static inline void ui_text(gfx_t *win, const gfx_font_t *font, const char *text, uint32_t color, const gfx_clip_t *rc, int align)
{
    gfx_text_metrics_t line, m;
    gfx_measure_text(font, "0", &line); // All the texts are on the same line
    gfx_measure_text(font, text, &m);
    int x = rc->left;
    if (align == UI_CENTER)
        x += (rc->right - rc->left - m.width) / 2;
    else if (align == UI_RIGHT)
        x = rc->right - m.width;
    gfx_write(win, font, text, color, x, rc->top + (rc->bottom - rc->top + line.baseline) / 2, rc);
}

#endif  /* _UI_THEME_H */
