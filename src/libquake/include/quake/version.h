#ifndef QUAKE_VERSION_H
#define QUAKE_VERSION_H

#ifdef __cplusplus
extern "C" {
#endif

// libquake のバージョン文字列を返す。
// 実体は #embed でビルド時にファイルから埋め込まれる（version.c 参照）。
const char *qk_version(void);

#ifdef __cplusplus
}
#endif

#endif  // QUAKE_VERSION_H
