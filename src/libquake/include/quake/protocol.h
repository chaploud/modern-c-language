#ifndef QUAKE_PROTOCOL_H
#define QUAKE_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#include "quake/event.h"

#ifdef __cplusplus
extern "C" {
#endif

// イベントのシリアライズ（JSON）とフレーミング（長さ前置き）。
//
// ワイヤ形式:
//   ┌───────────────┬───────────────────────────┐
//   │ 4 バイト長(BE) │  JSON ペイロード（cJSON）  │
//   └───────────────┴───────────────────────────┘
// TCP はメッセージ境界を持たないため、4 バイトのビッグエンディアン長を
// 前置きして 1 イベント = 1 フレームとして区切る。

// フレームヘッダ長（バイト）。
#define QK_FRAME_HEADER_LEN 4u

// ペイロードの上限。過大な長さ前置きに対する防御。
// size_t で計算させ、int 同士の乗算が暗黙に拡張される事態を避ける。
#define QK_FRAME_MAX_PAYLOAD ((size_t)64 * 1024)

typedef enum qk_status : int {
    QK_OK = 0,
    QK_ERR_ALLOC = -1,      // メモリ確保失敗
    QK_ERR_PARSE = -2,      // JSON として不正、または必須フィールド欠落
    QK_ERR_RANGE = -3,      // 長さ・サイズが範囲外（オーバーフロー含む）
    QK_ERR_INCOMPLETE = -4, // ストリームにまだ 1 フレーム分そろっていない
} qk_status;

// イベントを JSON テキスト（NUL 終端）へ変換する。
// 成功時 *out に malloc したバッファ、*out_len にその文字列長を返す。
// 呼び出し側が free() する。
[[nodiscard]] qk_status qk_event_to_json(const qk_event *event, char **out, size_t *out_len);

// JSON テキスト（長さ len）からイベントを復元する。
[[nodiscard]] qk_status qk_event_from_json(const char *json, size_t len, qk_event *out);

// イベントを 1 フレーム（長さ前置き + JSON）へエンコードする。
// 成功時 *out に malloc したバッファ、*out_len にその総バイト数を返す。
// 呼び出し側が free() する。
[[nodiscard]] qk_status qk_frame_encode(const qk_event *event, uint8_t **out, size_t *out_len);

// 受信ストリーム buf（長さ len）の先頭から 1 フレームの復号を試みる。
// 戻り値と出力引数の契約:
//   - QK_OK: *out にイベント、*consumed にフレーム長。
//   - QK_ERR_INCOMPLETE: まだ 1 フレーム分そろっていない。*out/*consumed は未設定。
//     呼び出し側はさらに読み足して再試行する。
//   - QK_ERR_PARSE: フレーム境界は確定しているがペイロードが不正。*out は無効だが
//     *consumed にフレーム長を書くので、その 1 フレームだけ捨てて次へ進める。
//   - QK_ERR_RANGE: 長さ前置きが過大などで境界を復元できない。*consumed は未設定。
[[nodiscard]] qk_status qk_frame_decode(const uint8_t *buf, size_t len, qk_event *out,
                                        size_t *consumed);

#ifdef __cplusplus
}
#endif

#endif // QUAKE_PROTOCOL_H
