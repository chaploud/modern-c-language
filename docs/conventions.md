# コーディング規約と C23 イディオム

## 基本

- **規格**: ISO C23。ライブラリは `-std=c23 -pedantic`、実行ファイルは `-std=gnu23`。
- **整形**: `.clang-format` に従う（インデント 4、最大 100 桁）。手で迷わず `clang-format` に任せる。
- **警告**: `-Wall -Wextra -Wpedantic -Wconversion -Wshadow` などを有効化（`cmake/CompileOptions.cmake`）。
  CI では原則 `-Werror`。

## 命名

| 対象           | 規約                  | 例 |
|----------------|-----------------------|-----|
| 公開シンボル   | `qk_` プレフィックス  | `qk_detector_create` |
| 型             | `qk_<名詞>`           | `qk_event`, `qk_detector` |
| 関数           | `qk_<モジュール>_<動作>` | `qk_ring_buffer_push` |
| 定数・列挙子   | 大文字スネーク + `QK_` | `QK_SEVERITY_SEVERE` |
| 内部（static） | プレフィックス不要     | `static double mean_of(...)` |

## エラーハンドリング

- 失敗しうる関数は **状態コード `qk_status`**（0 が成功、負が失敗）を返す。
- 確保失敗・パース失敗・範囲外などを区別できる列挙にする。
- 戻り値を無視すると危険な関数には **`[[nodiscard]]`** を付ける。
- 「黙って失敗してフォールバック」を避ける。異常は呼び出し側に伝える。

## コメント

- 自明でない **Why**（隠れた制約・直感に反する挙動・特定バグの回避）だけを書く。
- 「何をしているか」はコードと識別子で表す。冗長な逐語コメントは書かない。
- 日本語で、自然な説明として書く（識別子の英語と混ぜて読みにくくしない）。

## このプロジェクトで使う C23 の機能

実際に使っている箇所と意図を挙げます。

### `#embed`（`version.c`）

ビルド時にファイルの中身をそのまま配列リテラルへ埋め込むプリプロセッサ指令。
バージョン文字列やバナーを外部ファイルから取り込むのに使用。
従来は `xxd -i` 等の外部ツールやビルドスクリプトが必要だった処理を、標準機能だけで実現します。

```c
static const char k_version[] = {
#embed "quake_version.txt"
    , '\0'   /* 末尾を NUL 終端にする */
};
```

### `constexpr`（各所の定数）

コンパイル時定数を型付きで宣言。`#define` のマクロと違い、型・スコープ・デバッガ可視性を持ちます。

```c
constexpr double k_gravity = 9.806'65;   /* 桁区切りも C23 */
```

### `nullptr`

`NULL`（実装依存で `0` や `(void*)0`）に代わる、型安全なヌルポインタ定数。

### 固定下地型を持つ列挙（`event.h`）

列挙の基底型を明示でき、サイズと表現が定まります。プロトコルでの 1 バイト表現が安定します。

```c
typedef enum qk_severity : uint8_t {
    QK_SEVERITY_INFO = 0,
    QK_SEVERITY_MINOR,
    QK_SEVERITY_MODERATE,
    QK_SEVERITY_SEVERE,
} qk_severity;
```

### `<stdckdint.h>` のチェック付き整数演算（`protocol.c`）

`ckd_add` / `ckd_mul` でオーバーフローを検出しながら計算。
フレーム長やバッファサイズの算出など、整数オーバーフローが脆弱性に直結する箇所で使います。

```c
size_t total;
if (ckd_add(&total, header_len, payload_len)) {
    return QK_ERR_RANGE;   /* オーバーフロー */
}
```

### `static_assert`（各所）

前提（型サイズなど）をコンパイル時に保証。プロトコルの固定長前提などを破ったらビルドが落ちます。

### 属性 `[[nodiscard]]` / `[[maybe_unused]]`

戻り値の無視を防いだり、未使用引数の警告を抑えたり。標準化された `[[...]]` 構文を使います。

## ヘッダの作法

- インクルードガードは `#ifndef QUAKE_<MODULE>_H` 形式（`#pragma once` ではなく標準で完結する形）。
- 公開ヘッダは自己完結させる（必要なヘッダを自分でインクルードする）。
- `extern "C"` ガードを付け、C++ からの利用も可能にする。
