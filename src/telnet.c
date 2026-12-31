/*
 *      This file is part of the KoraOS project.
 *  Copyright (C) 2015-2026  <Fabien Bavent>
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
#include "netutils.h"
#include <sys/time.h>
#if defined __kora__
#  include <threads.h>
#else
#  include <pthread.h>
#endif

opt_t options[] = {
    OPTION('u', "udp", "Use UDP instead of TCP: each line is a message"),
    END_OPTION("Talk to a server: send it the lines of the standard input, and display its answers. "
               "The default PORT is 23.")
};

char *usages[] = {
    "[-u] HOST [PORT]",
    "OPTION",
    NULL,
};

/* Commands of the protocol (RFC 854) */
#define SE 240
#define SB 250
#define WILL 251
#define WONT 252
#define DO 253
#define DONT 254
#define IAC 255

struct {
    int fd;
    int udp;
    volatile int input_end; /* Nothing more to send */
    volatile int half_open; /* The server knows it, and closes when it's done */
    volatile int closed;    /* Nothing more to receive */
    volatile int leaving;
    volatile int failed;
} _;

static void parse_options(void *cfg, int opt, char *arg)
{
    if (opt == 'u')
        _.udp = 1;
}

/* -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= */

/* Take out the commands of the server, and refuse each option it asks for. Returns the
 * length of the text. A command can be cut between two packets, so we keep the state. */
static int telnet_filter(unsigned char *buf, int len)
{
    static enum { TEXT, COMMAND, OPTION, SUB, SUB_IAC } state = TEXT;
    static unsigned char verb;
    int count = 0;
    for (int i = 0; i < len; ++i) {
        unsigned char c = buf[i];
        switch (state) {
        case TEXT:
            if (c == IAC)
                state = COMMAND;
            else if (c != '\0')
                buf[count++] = c;
            break;
        case COMMAND:
            state = TEXT;
            if (c == IAC)
                buf[count++] = c;
            else if (c == SB)
                state = SUB;
            else if (c >= WILL && c <= DONT) {
                verb = c;
                state = OPTION;
            }
            break;
        case OPTION:
            state = TEXT;
            if (verb == WILL || verb == DO) {
                unsigned char answer[] = { IAC, verb == WILL ? DONT : WONT, c };
                net_send(_.fd, answer, sizeof(answer));
            }
            break;
        case SUB:
            if (c == IAC)
                state = SUB_IAC;
            break;
        case SUB_IAC:
            state = c == SE ? TEXT : SUB;
            break;
        }
    }
    return count;
}

/* Send a line. The end of a line has two characters on the network. */
static int telnet_send(const char *buf, int len)
{
    if (_.udp)
        return send(_.fd, buf, len, 0) < 0 ? -1 : 0;

    char out[2 * BUFSIZ];
    int count = 0;
    for (int i = 0; i < len; ++i) {
        if (buf[i] == '\n')
            out[count++] = '\r';
        else if ((unsigned char)buf[i] == IAC)
            out[count++] = buf[i];
        out[count++] = buf[i];
    }
    return net_send(_.fd, out, count);
}

/* -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= */

/* Second thread: display what the server sends */
static void receive_all(void)
{
    static unsigned char buf[2048];
    while (!_.leaving) {
        int after_end = _.input_end;
        ssize_t len = recv(_.fd, buf, sizeof(buf), 0);
        if (len > 0 || (len == 0 && _.udp)) {
            if (!_.udp)
                len = telnet_filter(buf, len);
            fwrite(buf, 1, len, stdout);
            fflush(stdout);
        } else if (len == 0) {
            fprintf(stderr, "Connection closed\n");
            break;
        } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
            /* One second of silence. Without the end of the connection, that's how we
             * know there is no more answer. */
            if (after_end && !_.half_open)
                break;
        } else if (errno != EINTR) {
            fprintf(stderr, "receive: %s\n", strerror(errno));
            _.failed = 1;
            break;
        }
    }
    _.closed = 1;

    /* The main thread is waiting for a line nobody needs. The signal can come just before
     * its read(), so send it again until this thread is alone. */
    while (!_.leaving) {
        struct timespec delay = { 0, 50000000 };
        if (!_.input_end)
            kill(getpid(), SIGUSR1);
#if defined __kora__
        thrd_sleep(&delay, NULL);
#else
        nanosleep(&delay, NULL);
#endif
    }
}

#if defined __kora__
typedef thrd_t receiver_t;

static int receiver_run(void *arg)
{
    receive_all();
    return 1;
}

static int receiver_start(receiver_t *thread)
{
    return thrd_create(thread, receiver_run, NULL) == thrd_success ? 0 : -1;
}

static void receiver_join(receiver_t thread)
{
    thrd_join(thread, NULL);
}
#else
typedef pthread_t receiver_t;

static void *receiver_run(void *arg)
{
    receive_all();
    return NULL;
}

static int receiver_start(receiver_t *thread)
{
    return pthread_create(thread, NULL, receiver_run, NULL) == 0 ? 0 : -1;
}

static void receiver_join(receiver_t thread)
{
    pthread_join(thread, NULL);
}
#endif

static void wake_up(int signum)
{
}

/* Send the standard input. We use read() because it must stop with a signal. */
static void send_all(void)
{
    char buf[BUFSIZ];
    int len = 0;
    while (!_.closed) {
        ssize_t ret = read(STDIN_FILENO, &buf[len], sizeof(buf) - len);
        if (ret < 0 && errno == EINTR)
            continue;
        if (_.closed)
            return;
        if (ret > 0)
            len += ret;

        /* Line by line, except at the end or for a very long one */
        int start = 0;
        for (int i = 0; i < len; ++i) {
            if (buf[i] == '\n' || (i + 1 == len && (ret <= 0 || (start == 0 && len == sizeof(buf))))) {
                if (telnet_send(&buf[start], i + 1 - start) != 0) {
                    fprintf(stderr, "send: %s\n", strerror(errno));
                    _.failed = 1;
                    return;
                }
                start = i + 1;
            }
        }
        len -= start;
        memmove(buf, &buf[start], len);
        if (ret <= 0)
            return;
    }
}

int main(int argc, char **argv)
{
    int n = arg_parse(argc, argv, parse_options, NULL, options, usages);
    char *host = n > 0 ? arg_index(argc, argv, 1, options) : NULL;
    int port = n > 1 ? net_port(arg_index(argc, argv, 2, options)) : 23;
    if (n < 1 || n > 2 || port == 0) {
        fprintf(stderr, port == 0 ? "Bad port\n" : "Bad operands\n");
        fprintf(stderr, HELP, argv[0]);
        return 1;
    }

    _.fd = net_open(host, port, _.udp ? SOCK_DGRAM : SOCK_STREAM);
    if (_.fd < 0)
        return 1;
    fprintf(stderr, _.udp ? "Messages to %s port %d\n" : "Connected to %s port %d\n", host, port);

    struct timeval delay = { 1, 0 };
    setsockopt(_.fd, SOL_SOCKET, SO_RCVTIMEO, &delay, sizeof(delay));
    signal(SIGPIPE, SIG_IGN);

    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = wake_up; /* No SA_RESTART: it ends read() */
    sigaction(SIGUSR1, &action, NULL);

    /* Only the main thread takes this signal, the other one keeps it blocked */
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    sigprocmask(SIG_BLOCK, &set, NULL);
    receiver_t thread;
    if (receiver_start(&thread) != 0) {
        fprintf(stderr, "Unable to start a thread\n");
        return 1;
    }
    sigprocmask(SIG_UNBLOCK, &set, NULL);

    send_all();
    if (!_.closed && !_.udp && shutdown(_.fd, SHUT_WR) == 0)
        _.half_open = 1;
    _.input_end = 1;
    while (!_.closed) {
        struct timespec pause = { 0, 20000000 };
#if defined __kora__
        thrd_sleep(&pause, NULL);
#else
        nanosleep(&pause, NULL);
#endif
    }

    _.leaving = 1;
    receiver_join(thread);
    close(_.fd);
    return _.failed;
}
