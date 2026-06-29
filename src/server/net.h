#ifndef QUAKE_SERVER_NET_H
#define QUAKE_SERVER_NET_H

#include <stdint.h>

// 指定ポートで TCP の待ち受けソケットを開く。
// 成功で待ち受け記述子、失敗で -1 を返す。
int net_listen(uint16_t port, int backlog);

#endif  // QUAKE_SERVER_NET_H
