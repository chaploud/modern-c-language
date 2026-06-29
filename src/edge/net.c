#include "net.h"

#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int net_connect(const char *host, uint16_t port) {
    char port_str[6];
    (void)snprintf(port_str, sizeof port_str, "%u", (unsigned)port);

    struct addrinfo hints = {
        .ai_family = AF_UNSPEC,  // IPv4/IPv6 どちらでも
        .ai_socktype = SOCK_STREAM,
    };
    struct addrinfo *result = nullptr;
    int rc = getaddrinfo(host, port_str, &hints, &result);
    if (rc != 0) {
        (void)fprintf(stderr, "getaddrinfo(%s): %s\n", host, gai_strerror(rc));
        return -1;
    }

    int fd = -1;
    for (struct addrinfo *ai = result; ai != nullptr; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            continue;
        }
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0) {
            break;  // 接続成功
        }
        (void)close(fd);
        fd = -1;
    }
    freeaddrinfo(result);
    return fd;
}

int net_send_all(int fd, const uint8_t *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, buf + sent, len - sent, 0);
        if (n <= 0) {
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

void net_close(int fd) {
    if (fd >= 0) {
        (void)close(fd);
    }
}
