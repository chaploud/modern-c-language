#include "quake/version.h"

// C23 の #embed でバージョンファイルの中身をそのまま配列へ埋め込む。
// 従来は xxd -i 等の外部ツールが必要だった処理を、標準機能だけで実現する。
// quake_version.txt はこのソースと同じディレクトリにあり、#include "" と
// 同様に相対解決される。
static const char k_version[] = {
#embed "quake_version.txt"
    ,
    '\0'  // 文字列として扱うため NUL 終端を付ける
};

const char *qk_version(void) {
    return k_version;
}
