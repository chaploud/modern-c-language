#ifndef QUAKE_EDGE_NET_H
#define QUAKE_EDGE_NET_H

#include <stddef.h>
#include <stdint.h>

// host:port へ TCP 接続する。成功でソケット記述子、失敗で -1 を返す。
int net_connect(const char *host, uint16_t port);

// buf の len バイトをすべて送る。成功で 0、失敗で -1。
int net_send_all(int fd, const uint8_t *buf, size_t len);

void net_close(int fd);

#endif  // QUAKE_EDGE_NET_H
