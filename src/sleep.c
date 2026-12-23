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
#include <time.h>
#include <errno.h>
#if defined _WIN32
#  include <Windows.h>
#elif defined __kora__
#  include <threads.h>
#endif

opt_t options[] = {
    END_OPTION("Pause for a number of seconds. Adding a suffix allow to change the time unit (s, m, h or d).")
};

char *usages[] = {
    "NUMBER[SUFFIX]...",
    "OPTION",
    NULL,
};

static double total = 0;

/* Add one operand like `1.5`, `10s`, `2m`, `1h` or `1d` */
int sleep_operand(void *cfg, char *arg)
{
    char *p;
    double value = strtod(arg, &p);
    if (p == arg || value < 0) {
        fprintf(stderr, "Bad operand: %s\n", arg);
        return 1;
    }
    switch (*p) {
    case '\0':
    case 's':
        break;
    case 'm':
        value *= 60;
        break;
    case 'h':
        value *= 3600;
        break;
    case 'd':
        value *= 86400;
        break;
    default:
        fprintf(stderr, "Bad suffix: %s\n", arg);
        return 1;
    }
    if (*p != '\0' && p[1] != '\0') {
        fprintf(stderr, "Bad suffix: %s\n", arg);
        return 1;
    }
    total += value;
    return 0;
}

/* Portable sleep: Win32 API, C11 threads on Kora, POSIX elsewhere */
static void sleep_for(double seconds)
{
#if defined _WIN32
    Sleep((DWORD)(seconds * 1000));
#else
    struct timespec timeout;
    timeout.tv_sec = (time_t)seconds;
    timeout.tv_nsec = (long)((seconds - timeout.tv_sec) * 1000000000);
#  if defined __kora__
    thrd_sleep(&timeout, NULL);
#  else
    /* Interrupted by a signal: sleep the remaining time */
    while (nanosleep(&timeout, &timeout) != 0 && errno == EINTR)
        continue;
#  endif
#endif
}

int main(int argc, char **argv)
{
    int n = arg_parse(argc, argv, NULL, NULL, options, usages);
    if (n < 0)
        return 1;
    if (n == 0) {
        fprintf(stderr, "Missing operand\n");
        return 1;
    }
    if (arg_names(argc, argv, sleep_operand, NULL, options) != 0)
        return 1;
    sleep_for(total);
    return 0;
}
