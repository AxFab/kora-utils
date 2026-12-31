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
#include <ctype.h>

opt_t options[] = {
    OPTION_A('O', "output=FILE", "Write to FILE, or to the standard output if FILE is -"),
    OPTION('S', "server-response", "Display the headers of the answer"),
    OPTION('q', "quiet", "Only display the errors"),
    END_OPTION("Download a file with HTTP. The name of the file is the last part of URL, or index.html.")
};

char *usages[] = {
    "[OPTION] [http://]HOST[:PORT][/PATH]",
    NULL,
};

#define HEADERS_MAX 8192

struct {
    const char *output;
    int show;
    int quiet;
} _;

static void parse_options(void *cfg, int opt, char *arg)
{
    switch (opt) {
    case 'O':
        _.output = arg;
        break;
    case 'S':
        _.show = 1;
        break;
    case 'q':
        _.quiet = 1;
        break;
    }
}

struct url {
    char host[256];
    int port;
    const char *path; /* Without its first slash */
};

static int parse_url(const char *text, struct url *url)
{
    if (strncmp(text, "http://", 7) == 0)
        text += 7;
    else if (strstr(text, "://") != NULL) {
        fprintf(stderr, "%s: only http:// is supported\n", text);
        return -1;
    }

    size_t len = strcspn(text, "/?#");
    if (len == 0 || len >= sizeof(url->host)) {
        fprintf(stderr, "Bad URL\n");
        return -1;
    }
    memcpy(url->host, text, len);
    url->host[len] = '\0';
    url->path = text[len] == '/' ? &text[len + 1] : &text[len];

    url->port = 80;
    char *port = strchr(url->host, ':');
    if (port != NULL) {
        *port = '\0';
        url->port = net_port(port + 1);
    }
    if (url->port == 0 || url->host[0] == '\0') {
        fprintf(stderr, "Bad URL\n");
        return -1;
    }
    return 0;
}

/* The part after # is never sent */
static int path_length(const char *path)
{
    return strcspn(path, "#");
}

static void output_name(const struct url *url, char *name, size_t size)
{
    int len = strcspn(url->path, "?#");
    int start = len;
    while (start > 0 && url->path[start - 1] != '/')
        --start;
    snprintf(name, size, "%.*s", len - start, &url->path[start]);
    if (name[0] == '\0' || strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
        snprintf(name, size, "index.html");
}

/* -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= */

static int send_request(int fd, const struct url *url)
{
    /* With HTTP/1.0 the server closes the connection at the end of the file, and never
     * sends it by pieces (chunked) */
    char host[300];
    snprintf(host, sizeof(host), url->port == 80 ? "%s" : "%s:%d", url->host, url->port);
    static const char format[] = "GET /%.*s HTTP/1.0\r\nHost: %s\r\nUser-Agent: wget-kora/" VERSION "\r\nConnection: close\r\n\r\n";
    int size = sizeof(format) + strlen(host) + strlen(url->path) + 1;
    char *request = malloc(size);
    if (request == NULL)
        return -1;
    int len = snprintf(request, size, format, path_length(url->path), url->path, host);
    int ret = net_send(fd, request, len);
    free(request);
    return ret;
}

static ssize_t receive(int fd, void *buf, size_t len)
{
    ssize_t ret;
    do {
        ret = recv(fd, buf, len, 0);
    } while (ret < 0 && errno == EINTR);
    return ret;
}

/* The end of the headers is an empty line, returns zero if it isn't there yet */
static int headers_length(const char *buf, int len)
{
    for (int i = 0; i < len; ++i) {
        if (buf[i] != '\n')
            continue;
        if (i + 1 < len && buf[i + 1] == '\n')
            return i + 2;
        if (i + 2 < len && buf[i + 1] == '\r' && buf[i + 2] == '\n')
            return i + 3;
    }
    return 0;
}

/* Value of a header, its name is given in lower case. The lines end by a zero. */
static const char *header_find(const char *headers, const char *end, const char *name)
{
    for (; headers < end; headers += strlen(headers) + 1) {
        size_t i = 0;
        while (name[i] != '\0' && tolower((unsigned char)headers[i]) == name[i])
            ++i;
        if (name[i] == '\0' && headers[i] == ':')
            return &headers[i + 1 + strspn(&headers[i + 1], " \t")];
    }
    return NULL;
}

/* Read a length, -1 if we don't know it */
static long long header_number(const char *text)
{
    long long value = 0;
    if (text == NULL || !isdigit((unsigned char)*text))
        return -1;
    for (; isdigit((unsigned char)*text); ++text) {
        if (value > 100000000000000000LL)
            return -1;
        value = value * 10 + *text - '0';
    }
    return value;
}

/* Read the answer and save the file */
static int download(int fd, const char *name)
{
    static char buf[HEADERS_MAX + 1];
    int len = 0, start = 0;
    while (start == 0) {
        ssize_t ret = len < HEADERS_MAX ? receive(fd, &buf[len], HEADERS_MAX - len) : 0;
        if (ret < 0) {
            fprintf(stderr, "receive: %s\n", strerror(errno));
            return 1;
        }
        if (ret == 0) {
            fprintf(stderr, len == HEADERS_MAX ? "The headers are too long\n" : "The server closed the connection before its answer\n");
            return 1;
        }
        len += ret;
        start = headers_length(buf, len);
    }

    /* "HTTP/1.1 200 OK", then the headers */
    buf[start - 1] = '\0';
    if (_.show)
        fprintf(stderr, "%s", buf);
    for (int i = 0; i < start; ++i) {
        if (buf[i] == '\r' || buf[i] == '\n')
            buf[i] = '\0';
    }
    const char *status = strchr(buf, ' ');
    if (strncmp(buf, "HTTP/", 5) != 0 || status == NULL) {
        fprintf(stderr, "This is not an HTTP server\n");
        return 1;
    }
    int code = atoi(status + 1);
    if (code != 200) {
        const char *location = header_find(buf, &buf[start], "location");
        fprintf(stderr, "The server answered:%s\n", status);
        if (code / 100 == 3 && location != NULL)
            fprintf(stderr, "The file is now at %s\n", location);
        return 1;
    }
    long long expected = header_number(header_find(buf, &buf[start], "content-length"));

    int to_stdout = strcmp(name, "-") == 0;
    FILE *file = to_stdout ? stdout : fopen(name, "wb");
    if (file == NULL) {
        fprintf(stderr, "%s: %s\n", name, strerror(errno));
        return 1;
    }

    long long total = 0;
    int failed = 0;
    char *data = &buf[start];
    ssize_t count = len - start;
    do {
        if (expected >= 0 && count > expected - total)
            count = expected - total;
        if (fwrite(data, 1, count, file) != (size_t)count) {
            fprintf(stderr, "%s: %s\n", name, strerror(errno));
            failed = 1;
            break;
        }
        total += count;
        if (total == expected)
            break;
        data = buf;
        count = receive(fd, buf, sizeof(buf));
        if (count < 0) {
            fprintf(stderr, "receive: %s\n", strerror(errno));
            failed = 1;
        }
    } while (count > 0);

    if ((to_stdout ? fflush(file) : fclose(file)) != 0 && !failed) {
        fprintf(stderr, "%s: %s\n", name, strerror(errno));
        failed = 1;
    }
    if (!failed && total < expected) {
        fprintf(stderr, "The file is not complete: %lld bytes of %lld\n", total, expected);
        failed = 1;
    }
    if (!failed && !_.quiet)
        fprintf(stderr, "%s: %lld bytes\n", to_stdout ? "standard output" : name, total);
    return failed;
}

int main(int argc, char **argv)
{
    int n = arg_parse(argc, argv, parse_options, NULL, options, usages);
    if (n != 1) {
        fprintf(stderr, "Expect one URL\n");
        fprintf(stderr, HELP, argv[0]);
        return 1;
    }

    struct url url;
    if (parse_url(arg_index(argc, argv, 1, options), &url) != 0)
        return 1;
    char name[256];
    if (_.output != NULL)
        snprintf(name, sizeof(name), "%s", _.output);
    else
        output_name(&url, name, sizeof(name));

    signal(SIGPIPE, SIG_IGN);
    int fd = net_open(url.host, url.port, SOCK_STREAM);
    if (fd < 0)
        return 1;
    if (!_.quiet)
        fprintf(stderr, "Connected to %s port %d\n", url.host, url.port);
    int ret = 1;
    if (send_request(fd, &url) != 0)
        fprintf(stderr, "send: %s\n", strerror(errno));
    else
        ret = download(fd, name);
    close(fd);
    return ret;
}
