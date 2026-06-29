# quakelink — モダン C23 リファレンスプロジェクト

**ISO C23** で書いた、小さいながら一通りそろった **地震早期検知パイプライン** です。
2026 年時点で「モダンな C のコードベースとエコシステム」がどういうものかを実証するために作りました。
厳格な C23、CMake + Ninja、vcpkg によるパッケージ管理、clang-format / clang-tidy /
cppcheck、サニタイザ、cmocka による単体テスト、GCC 15 と Clang の両方を回す GitHub Actions の
CI マトリクス——といった要素を含みます。

> 地震処理のアルゴリズムは意図的に簡略化しています。このリポジトリの主眼は C コードそのものではなく、
> その周囲を固める **エンジニアリングの足回り（ツールチェーン・規約・テスト・CI）** です。

## 題材

```
  ┌──────────────┐    TCP 上の JSON フレーム    ┌───────────────────┐
  │  edge agent  │  ───────────────────────▶│  central server   │
  │  （各観測点）  │   長さ前置きのバイナリフレーム │  （相関判定）       │
  └──────────────┘                           └───────────────────┘
   加速度センサー →                            多数の観測点からイベントを
   STA/LTA 検知 →                              集約し、一定時間窓のうちに
   検知イベント                                 十分な数の観測点が発報したら
                                              広域アラートを上げる
```

* **エッジ** (`quake-edge`): （模擬）加速度センサーを読み、**STA/LTA** トリガーを走らせ、
  揺れを検知したら検知イベントを送出する。
* **通信**: イベントを JSON（cJSON）にシリアライズし、長さ前置きのバイナリフレームとして
  TCP で送る。
* **中央サーバー** (`quake-server`): 多数のエッジノードからイベントを受信し、
  スライディング時間窓で相関を取り、**広域アラート** を上げる。

再利用するロジックは **`libquake`** に集約しています。プラットフォーム依存のない純粋な ISO C23
ライブラリなので、単体で隔離してテストできます。

## ディレクトリ構成

```
.
├── CMakeLists.txt            最上位のビルド定義
├── CMakePresets.json         configure/build/test プリセット（ここが入口）
├── vcpkg.json                依存パッケージの宣言（マニフェストモード）
├── cmake/                    共通の CMake ヘルパ（警告・サニタイザ）
├── src/
│   ├── libquake/             コアライブラリ —「モジュール」の実演
│   │   ├── include/quake/    公開ヘッダ（モジュールごとに 1 つ）
│   │   └── *.c               実装 + 内部ヘッダ
│   ├── edge/                 quake-edge 実行ファイル（POSIX ソケット）
│   └── server/               quake-server 実行ファイル（POSIX ソケット, poll()）
├── tests/                    cmocka 単体テスト（CTest に登録）
├── docs/                     ツールチェーン / 規約 / アーキテクチャ / モジュール
└── .github/workflows/ci.yml  CI マトリクス
```

## クイックスタート

前提ツールは macOS なら Homebrew で導入済みです
（`cmake ninja llvm cppcheck vcpkg pkg-config`）。vcpkg のクローンは `$HOME/vcpkg` にあります。
Linux を含む詳細なセットアップは [docs/toolchain.md](docs/toolchain.md) を参照してください。

```sh
export VCPKG_ROOT="$HOME/vcpkg"

# 既定プリセット（Clang, Debug）で構成 + ビルド
cmake --preset dev
cmake --build --preset dev

# 単体テストを実行
ctest --preset dev

# パイプラインを試す: サーバーを起動してからエッジノードを動かす
./build/dev/src/server/quake-server --port 9000 &
./build/dev/src/edge/quake-edge --host 127.0.0.1 --port 9000 --sensor-id SITE-01 --inject
```

その他のプリセット: `gcc`（Homebrew GCC 15）, `asan`（Clang + Address/UB サニタイザ）,
`release`。一覧は `cmake --list-presets` で確認できます。

## このプロジェクトが実証していること

| 関心事             | 採用                                      | 場所 |
|--------------------|------------------------------------------|-------|
| 言語規格           | ISO C23（`-std=c23`）+ POSIX 用 GNU C23  | [docs/toolchain.md](docs/toolchain.md) |
| ビルドシステム     | CMake 4 + Ninja + プリセット             | `CMakePresets.json` |
| パッケージ管理     | vcpkg マニフェストモード                  | `vcpkg.json` |
| 「モジュール」     | ヘッダ/翻訳単位の分割 + 不透明型          | [docs/modules.md](docs/modules.md) |
| コードスタイル     | clang-format（LLVM ベース）              | `.clang-format` |
| 静的解析           | clang-tidy + cppcheck                    | `.clang-tidy` |
| テスト             | cmocka + CTest                           | `tests/` |
| 実行時チェック     | ASan / UBSan プリセット                   | `cmake/Sanitizers.cmake` |
| CI                 | GitHub Actions（GCC + Clang マトリクス）  | `.github/workflows/ci.yml` |
| C23 機能           | `#embed`, `constexpr`, `nullptr`, …      | [docs/conventions.md](docs/conventions.md) |

## ドキュメント

* [docs/toolchain.md](docs/toolchain.md) — コンパイラ・ビルド・パッケージ・C23 採用理由
* [docs/architecture.md](docs/architecture.md) — パイプラインの全体構成
* [docs/modules.md](docs/modules.md) — このプロジェクトでの C「モジュール」の組み方
* [docs/conventions.md](docs/conventions.md) — コーディング規約と C23 のイディオム

## ライセンス

MIT — [LICENSE](LICENSE) を参照。
