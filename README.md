# quakelink — モダン C23 リファレンスプロジェクト

**ISO C23** で書いた、小さいながら一通りそろった **地震早期検知パイプライン** です。
2026 年時点で「モダンな C のコードベースとエコシステム」がどういうものかを実証するために作りました。
厳格な C23、CMake + Ninja、vcpkg によるパッケージ管理、clang-format / clang-tidy /
GCC -fanalyzer、サニタイザ、cmocka による単体テスト、GCC 15 と Clang の両方を回す GitHub Actions の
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
├── flake.nix / flake.lock    Nix 開発環境（ツール・依存を固定）
├── vcpkg.json                依存パッケージの宣言（マニフェストモード）
├── cmake/                    共通の CMake ヘルパ（警告・サニタイザ）
├── src/
│   ├── libquake/             コアライブラリ —「モジュール」の実演
│   │   ├── include/quake/    公開ヘッダ（モジュールごとに 1 つ）
│   │   └── *.c               実装 + 内部ヘッダ
│   ├── edge/                 quake-edge 実行ファイル（POSIX ソケット）
│   └── server/               quake-server 実行ファイル（POSIX ソケット, poll()）
├── tests/                    cmocka 単体テスト + e2e/（CTest に登録）
├── scripts/lint.sh           format/clang-tidy/-fanalyzer 一括実行
├── docs/                     ツールチェーン / 規約 / アーキテクチャ / モジュール / セルフレビュー
└── .github/workflows/ci.yml  CI（Nix ベース）
```

## クイックスタート

### 方法 A: Nix（推奨・完全再現可能）

Nix さえあれば、コンパイラ・ツール・依存ライブラリまで `flake.nix` が固定して提供します
（ホスト環境を一切汚さず、CI と同一のツール群になります）。

```sh
nix develop                       # Clang 20 の開発シェルに入る（GCC は `nix develop .#gcc`）
cmake --preset nix                # 依存は Nix が提供（vcpkg 不要）
cmake --build --preset nix
ctest --preset nix                # 単体テスト + e2e スモークテスト

# パイプラインを試す
./build/nix/src/server/quake-server --port 9000 &
./build/nix/src/edge/quake-edge --host 127.0.0.1 --port 9000 --sensor-id SITE-01 --inject
```

### 方法 B: vcpkg + 各自のツール

Nix を使わない場合。macOS なら Homebrew（`cmake ninja llvm gcc vcpkg pkg-config`）。
依存は vcpkg マニフェストモードで解決します。

```sh
export VCPKG_ROOT="$HOME/vcpkg"
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
```

プリセット一覧は `cmake --list-presets`。vcpkg 系: `dev`（Clang）/ `gcc`（GCC 15）/
`asan`（ASan+UBSan）/ `release`（-Werror）。Nix 系: `nix` / `nix-asan`。
Linux を含む詳細は [docs/toolchain.md](docs/toolchain.md) を参照。

## このプロジェクトが実証していること

| 関心事             | 採用                                      | 場所 |
|--------------------|------------------------------------------|-------|
| 言語規格           | ISO C23（`-std=c23`）+ POSIX 用 GNU C23  | [docs/toolchain.md](docs/toolchain.md) |
| 再現可能な環境     | Nix flake devShell（Clang 20 / GCC 15）  | `flake.nix` |
| ビルドシステム     | CMake 4 + Ninja + プリセット             | `CMakePresets.json` |
| パッケージ管理     | vcpkg マニフェスト / Nix（2 経路）        | `vcpkg.json`, `flake.nix` |
| 「モジュール」     | ヘッダ/翻訳単位の分割 + 不透明型          | [docs/modules.md](docs/modules.md) |
| コードスタイル     | clang-format（LLVM ベース）              | `.clang-format` |
| 静的解析           | clang-tidy（clang analyzer）+ GCC -fanalyzer | `.clang-tidy`, `analyzer` preset |
| テスト             | cmocka 単体 + e2e スモーク（CTest）       | `tests/` |
| 実行時チェック     | ASan / UBSan プリセット                   | `cmake/Sanitizers.cmake` |
| CI                 | GitHub Actions（GCC + Clang マトリクス）  | `.github/workflows/ci.yml` |
| C23 機能           | `#embed`, `constexpr`, `nullptr`, …      | [docs/conventions.md](docs/conventions.md) |

## ドキュメント

* [docs/toolchain.md](docs/toolchain.md) — コンパイラ・ビルド・パッケージ・C23 採用理由
* [docs/architecture.md](docs/architecture.md) — パイプラインの全体構成
* [docs/modules.md](docs/modules.md) — このプロジェクトでの C「モジュール」の組み方
* [docs/conventions.md](docs/conventions.md) — コーディング規約と C23 のイディオム
* [docs/self-review.md](docs/self-review.md) — セルフレビュー（ワークアラウンドの是非と判断）

## ライセンス

MIT — [LICENSE](LICENSE) を参照。
