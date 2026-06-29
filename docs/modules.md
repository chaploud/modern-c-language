# C における「モジュール」の組み方

## 前提: C にはまだ言語レベルのモジュールが無い

C++20 には `import`/`module` という言語機能がありますが、**C23 には言語レベルのモジュール機能はありません**
（提案はありますが標準化されていません）。
したがって C で「モジュール」と言うときは、慣習的な **翻訳単位（.c）+ 公開ヘッダ（.h）** の分割を指します。
本プロジェクトはこの慣習を、現代的に整理された形で実演します。

## 1 モジュール = 公開ヘッダ + 実装（+ 必要なら内部ヘッダ）

`libquake` の各モジュールは次の形を取ります。

```
src/libquake/
├── include/quake/        ← 公開 API（ライブラリ利用者が見る唯一の場所）
│   ├── ring_buffer.h
│   ├── detector.h
│   ├── event.h
│   ├── protocol.h
│   ├── sensor_sim.h
│   ├── correlator.h
│   ├── version.h
│   └── quake.h           ← まとめてインクルードするための傘ヘッダ
├── ring_buffer.c         ← 実装
├── detector.c
└── ...
```

利用者は `#include <quake/detector.h>` のように **公開ヘッダだけ** をインクルードします。
`.c` の中身（内部構造体・補助関数）は外から見えません。

## 不透明型（opaque type）によるカプセル化

状態を持つモジュールは、ヘッダで **前方宣言だけ** を公開し、構造体の定義は `.c` に隠します。
これにより内部表現を変えても利用者の再コンパイルだけで済み、ABI の独立性も高まります。

```c
/* ring_buffer.h（公開） */
typedef struct qk_ring_buffer qk_ring_buffer;   /* 定義は見せない */

qk_ring_buffer *qk_ring_buffer_create(size_t capacity);
void            qk_ring_buffer_destroy(qk_ring_buffer *rb);
void            qk_ring_buffer_push(qk_ring_buffer *rb, double value);
```

```c
/* ring_buffer.c（実装） */
struct qk_ring_buffer {     /* ここで初めて中身が決まる */
    double *data;
    size_t  capacity;
    ...
};
```

一方、`qk_event` のような **純粋な値型（POD）** はヘッダで構造体を完全公開します。
状態を持たず、コピーして使うのが自然だからです。「隠すべきものは隠し、見せるべきものは見せる」を型ごとに判断します。

## 命名規約による名前空間

C にはネームスペースが無いため、**共通プレフィックス `qk_`** で擬似的な名前空間を作ります。
公開シンボルはすべて `qk_<モジュール>_<動作>` の形（例: `qk_detector_process`）。
これによりリンク時の衝突を避け、grep でモジュール境界を追えるようにします。

## 依存方向

```
        ┌──────────────────────────────────────┐
        │            libquake（純 ISO C23）       │
        │  ring_buffer ← detector                │
        │  event ← protocol(cJSON), correlator   │
        │  sensor_sim, version(#embed)           │
        └──────────────────────────────────────┘
                  ▲                    ▲
                  │                    │
        ┌─────────┴───────┐   ┌────────┴────────┐
        │  quake-edge     │   │  quake-server   │
        │ （POSIX, gnu23）│   │ （POSIX, gnu23）│
        └─────────────────┘   └─────────────────┘
```

- **`libquake` は下位**：プラットフォームに依存しない純粋なロジック。テストはここに集約。
- **実行ファイルは上位**：ソケット I/O・コマンドライン引数・プロセス制御という薄い層。

この一方向の依存により、地震検知ロジック（`detector` / `correlator`）を
ネットワークやプロセスを立ち上げずに単体テストできます（`tests/` 参照）。

## CMake 上の表現

各実行ファイルとライブラリは独立した `CMakeLists.txt` を持ち、`add_subdirectory` でつなぎます。
`libquake` は `target_include_directories(... PUBLIC include)` で公開ヘッダのパスだけを伝播させ、
内部実装ファイルのあるディレクトリは伝播させません。これがビルド上の「公開/非公開」の境界になります。
