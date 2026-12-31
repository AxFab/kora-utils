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
#ifndef __NETUTILS_H
#define __NETUTILS_H 1

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#if defined __has_include
#  if __has_include(<netdb.h>)
#    include <netdb.h>
#    define HAS_NAMES 1
#  endif
#endif

/* Read a port, returns zero if it isn't one */
static inline int net_port(const char *text)
{
    char *end;
    long port = strtol(text, &end, 10);
    return end == text || *end != '\0' || port < 1 || port > 65535 ? 0 : (int)port;
}

/* Find the IPv4 address of a host. The C library of Kora can't look for a name yet,
 * so it only takes an address there. */
static inline int net_host(const char *host, struct in_addr *addr)
{
    if (inet_pton(AF_INET, host, addr) == 1)
        return 0;
    if (strcmp(host, "localhost") == 0) {
        addr->s_addr = htonl(INADDR_LOOPBACK);
        return 0;
    }
#ifdef HAS_NAMES
    struct hostent *entry = gethostbyname(host);
    if (entry != NULL && entry->h_addrtype == AF_INET) {
        memcpy(addr, entry->h_addr_list[0], sizeof(*addr));
        return 0;
    }
    fprintf(stderr, "%s: unknown host\n", host);
#else
    fprintf(stderr, "%s: not an IPv4 address, names are not supported yet\n", host);
#endif
    return -1;
}

/* Open a socket connected to a host, `type` is SOCK_STREAM or SOCK_DGRAM.
 * Returns a descriptor, or -1 after a message. */
static inline int net_open(const char *host, int port, int type)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (net_host(host, &addr.sin_addr) != 0)
        return -1;

    int fd = socket(AF_INET, type, 0);
    if (fd < 0) {
        fprintf(stderr, "socket(%s): %s\n", type == SOCK_STREAM ? "TCP" : "UDP", strerror(errno));
        return -1;
    }
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        fprintf(stderr, "%s port %d: %s\n", host, port, strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

/* Send everything, a socket may take only a part of it */
static inline int net_send(int fd, const void *data, size_t len)
{
    const char *buf = data;
    while (len > 0) {
        ssize_t ret = send(fd, buf, len, 0);
        if (ret < 0 && errno == EINTR)
            continue;
        if (ret <= 0)
            return -1;
        buf += ret;
        len -= ret;
    }
    return 0;
}

#endif /* __NETUTILS_H */
