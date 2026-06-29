#include "net.h"

#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int net_listen(uint16_t port, int backlog) {
    char port_str[6];
    (void)snprintf(port_str, sizeof port_str, "%u", (unsigned)port);

    struct addrinfo hints = {
        .ai_family = AF_INET,  // デモは IPv4 で待ち受ける
        .ai_socktype = SOCK_STREAM,
        .ai_flags = AI_PASSIVE,
    };
    struct addrinfo *result = nullptr;
    int rc = getaddrinfo(nullptr, port_str, &hints, &result);
    if (rc != 0) {
        (void)fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rc));
        return -1;
    }

    int fd = -1;
    for (struct addrinfo *ai = result; ai != nullptr; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            continue;
        }
        // 再起動直後でも同じポートを使えるようにする。
        const int one = 1;
        (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
        if (bind(fd, ai->ai_addr, ai->ai_addrlen) == 0 && listen(fd, backlog) == 0) {
            break;
        }
        (void)close(fd);
        fd = -1;
    }
    freeaddrinfo(result);
    return fd;
}
