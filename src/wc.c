/*
 *      This file is part of the KoraOS project.
 *  Copyright (C) 2015-2021  <Fabien Bavent>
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
#include "utils.h"
#include <ctype.h>
#include <errno.h>

opt_t options[] = {
    OPTION('l', NULL, "Print the number of lines"),
    OPTION('c', NULL, "Print the count of bytes"),
    OPTION('m', NULL, "Print the count of characters"),
    OPTION('w', NULL, "Print the count of words"),
    OPTION('L', NULL, "Print the size of the longuest line"),
    OPTION('x', NULL, "Use punctuation as word separators."),
    END_OPTION("Count newline, words and bytes count of each FILEs.")
};

char *usages[] = {
    "[OPTION] [FILE...]",
    NULL,
};

#define WC_LINES  1
#define WC_WORDS  2
#define WC_BYTES  4
#define WC_CHARS  8
#define WC_MAXLG  16

struct {
    int show;
    int num_width;
    int word_meth;
} _;

int is_word(int c)
{
    if (_.word_meth == 1)
        return isalpha(c) || isdigit(c);
    return !isspace(c);
}

void do_wc(FILE *fp, const char *name, int *stats)
{
    char buf[4096];
    int ln = 0, by = 0, ch = 0, wd = 0, mx = 0;
    int in = 0, lc = 0;
    size_t i, lg;
    /* A binary file might hold any byte: read blocks, there are no lines */
    while ((lg = fread(buf, 1, sizeof(buf), fp)) > 0) {
        by += lg;
        ch += lg;
        for (i = 0; i < lg; ++i) {
            lc++;
            if (is_word((unsigned char)buf[i]))
                in = 1;
            else if (in) {
                in = 0;
                wd++;
            }
            if (buf[i] == '\n') {
                ln++;
                mx = lc > mx ? lc : mx;
                lc = 0;
            }
        }
    }
    /* The last line might have no end */
    wd += in;
    mx = lc > mx ? lc : mx;

    const char *fmt_int = " %*d";
    const char *fmt = fmt_int + 1;
    if (_.show & WC_LINES) {
        printf(fmt, _.num_width, ln);
        fmt = fmt_int;
    }
    if (_.show & WC_WORDS) {
        printf(fmt, _.num_width, wd);
        fmt = fmt_int;
    }
    if (_.show & WC_BYTES) {
        printf(fmt, _.num_width, by);
        fmt = fmt_int;
    }
    if (_.show & WC_CHARS) {
        printf(fmt, _.num_width, ch);
        fmt = fmt_int;
    }
    if (_.show & WC_MAXLG)
        printf(fmt, _.num_width, mx);
    printf(name == NULL ? "\n" : " %s\n", name);
    if (stats) {
        stats[0] += ln;
        stats[1] += wd;
        stats[2] += by;
        stats[3] += ch;
    }
}

void wc_parse(void *cfg, int opt, char *arg)
{
    switch (opt) {
    case 'l':
        _.show |= WC_LINES;
        break;
    case 'w':
        _.show |= WC_WORDS;
        break;
    case 'c':
        _.show |= WC_BYTES;
        break;
    case 'm':
        _.show |= WC_CHARS;
        break;
    case 'L':
        _.show |= WC_MAXLG;
        break;
    case 'x':
        _.word_meth = 1;
        break;
    }
}

static int failed = 0;

int wc_main(void *stats, char *arg)
{
    FILE *fp = (arg == NULL) ? stdin : fopen(arg, "rb");
    if (fp == NULL) {
        fprintf(stderr, "wc: %s: %s\n", arg, strerror(errno));
        failed = 1;
        return 0; /* Go on with the next files */
    }
    do_wc(fp, arg, (int*)stats);
    if (ferror(fp)) {
        fprintf(stderr, "wc: %s: %s\n", arg == NULL ? "-" : arg, strerror(errno));
        failed = 1;
    }
    if (fp != stdin)
        fclose(fp);
    return 0;
}

int main(int argc, char **argv)
{
    memset(&_, 0, sizeof(_));
    _.num_width = 4;

    int n = arg_parse(argc, argv, wc_parse, NULL, options, usages);

    if (_.show == 0)
        _.show = WC_LINES | WC_WORDS | WC_BYTES;

    int stats[5] = { 0 };
    if (n == 0) {
        _.num_width = 8;
        wc_main(stats, NULL);
        return failed;
    }

    int ret = arg_names(argc, argv, wc_main, stats, options);
    return ret != 0 ? ret : failed;
}
