# ツールチェーン

このプロジェクトが採用したツールと、その選定理由をまとめます。
（2026 年 6 月時点の調査に基づく）

## 言語規格: C23

最新の C 規格は **C23（ISO/IEC 9899:2024）** で、2024 年後半に発行されました。
2026 年時点で主要コンパイラの追従状況は以下のとおりです。

| コンパイラ        | C23 対応状況 |
|-------------------|-------------|
| GCC 15.x          | **既定が C23**（`gnu23`）。`#embed` を含めほぼ全機能を実装 |
| Clang 18+ / Apple Clang 21 | `-std=c23` で利用可。`#embed` は Clang 19+ で対応。中核機能はほぼ網羅 |

本プロジェクトは **C23 を前提** とし、検証環境は次の 2 つです。

- **Apple Clang 21.0.0**（macOS の標準 `clang`）
- **Homebrew GCC 15.2**（`gcc-15`）

両方で `#embed` / `constexpr` / `nullptr` / `[[maybe_unused]]` /
`<stdckdint.h>` / 桁区切り（`1'000`）/ `static_assert` のコンパイルを確認済みです。

### `-std=c23` と `-std=gnu23` の使い分け

- **`libquake`（コアライブラリ）は `-std=c23` 厳格 + `-pedantic`**。
  プラットフォーム非依存・純粋な ISO C23 として保つことで、移植性とテスト容易性を確保します。
- **`quake-edge` / `quake-server`（実行ファイル）は `-std=gnu23`**。
  これらは POSIX ソケット（`socket()` / `poll()` など）を使う本質的にプラットフォーム依存の層です。
  macOS の `<sys/socket.h>` などは厳格 ANSI モード（`__STRICT_ANSI__`）下では一部宣言が隠れるため、
  機能テストマクロの手当てを避けて `gnu23` を使う方が実務的に堅実です。

この分離自体が「純粋なロジック層」と「プラットフォーム層」を明確に切り分けるという設計判断の表れです。

## ビルド: CMake + Ninja + プリセット

- **CMake 4.x** を使用。C/C++ のデファクト標準で、IDE/CI/パッケージマネージャとの統合が最も厚い。
- **Ninja** を生成系に使う（Make より高速・並列性が高い）。
- **`CMakePresets.json`** で構成・ビルド・テストの組み合わせを宣言。
  `cmake --preset dev` のように、長い `-D` 列を覚えなくてよくなります。CI とローカルで同じ設定を共有できます。
- **`compile_commands.json`** を常に出力（`CMAKE_EXPORT_COMPILE_COMMANDS`）。
  clangd / clang-tidy がこれを読みます。

## 再現可能な開発環境: Nix（推奨）

`flake.nix` が、コンパイラ・ビルドツール・解析ツール・依存ライブラリまでを
`flake.lock` で固定して提供します。Nix さえあれば誰の環境でも、CI でも、まったく同じツール群になります。

- `nix develop`（既定）: **Clang 20** の開発シェル。
- `nix develop .#gcc`: **GCC 15** の開発シェル。
- 含まれるもの: cmake / ninja / pkg-config / git /
  clang-format・clang-tidy（`llvmPackages_20.clang-tools`）/ 依存ライブラリ cJSON・cmocka。
  GCC -fanalyzer は `.#gcc` シェルの GCC 15 で実行する。

Nix パスでは **vcpkg を使いません**。依存は Nix が提供し、CMake の
`find_package(cJSON / cmocka CONFIG)` が `CMAKE_PREFIX_PATH` 経由で解決します。
専用プリセット `nix` / `nix-asan` を使います（vcpkg ツールチェーンを参照しない）。

```sh
nix develop
cmake --preset nix && cmake --build --preset nix && ctest --preset nix
```

> なぜ Nix を併設するか: 後述のとおり Homebrew + 手動 vcpkg クローンの構成には
> 「macOS で clang-tidy が SDK を見つけられず sysroot を手で渡す」等のワークアラウンドが要る。
> Nix のラップされた clang はこれらを構成済みで持つため、ワークアラウンドが不要になる
> （[self-review.md](self-review.md) 参照）。vcpkg パスも引き続き有効で、CI で両方を検証している。

## パッケージ管理: vcpkg（マニフェストモード）

C には言語標準のパッケージマネージャがありません。2026 年時点の有力な選択肢は **vcpkg** と **Conan 2** です。
本プロジェクトは **vcpkg のマニフェストモード** を採用しました。

- `vcpkg.json` に依存を宣言（**宣言的**・再現性が高い）。
- CMake ツールチェーンファイル経由で透過的に統合され、`CMakePresets.json` から参照するだけで効きます。
- **ベースライン**（`builtin-baseline`）でバージョンを固定し、再現性を担保します。

依存パッケージ:

| パッケージ | 用途 |
|-----------|------|
| `cjson`   | ワイヤプロトコルの JSON シリアライズ（純 C・軽量） |
| `cmocka`  | 単体テストフレームワーク（モック対応・CTest 連携） |

> Unity（ThrowTheSwitch）も著名ですが、現状 vcpkg のポートが無いため、
> vcpkg で完結する **cmocka** を選びました。

### セットアップ

```sh
# macOS（Homebrew）。gcc は -fanalyzer（gcc-15）用。
brew install cmake ninja llvm gcc vcpkg pkg-config
git clone https://github.com/microsoft/vcpkg "$HOME/vcpkg"
export VCPKG_ROOT="$HOME/vcpkg"

# Linux（例: Ubuntu）
sudo apt-get install -y cmake ninja-build gcc-15 clang-format clang-tidy
git clone https://github.com/microsoft/vcpkg "$HOME/vcpkg"
"$HOME/vcpkg/bootstrap-vcpkg.sh"
export VCPKG_ROOT="$HOME/vcpkg"
```

`VCPKG_ROOT` が設定されていれば、`CMakePresets.json` がツールチェーンを自動で読み込みます。

## コード整形・静的解析

- **clang-format**（`.clang-format`）: 整形。LLVM ベースに 100 桁幅などを調整。
- **clang-tidy**（`.clang-tidy`）: 意味解析を伴うリンタ。bugprone/ 可読性/ パフォーマンス系に加え、
  **clang static analyzer**（`clang-analyzer-*`）も実行。`compile_commands.json` を入力に使う。
- **GCC `-fanalyzer`**: GCC 内蔵の静的解析器。`analyzer` / `nix-analyzer` プリセットで有効化し、
  `-Werror` で検出をビルド失敗にする。
- **include-what-you-use (IWYU)**（オンデマンド・CI ゲートには未組込）: ヘッダ衛生の専用ツール。
  評価のうえ未使用 include を実際に修正した。macOS では libc 内部ヘッダを誤提案するためマッピング
  ファイルが要る等の理由で常設はしない。詳細は [oneshot/04](oneshot/2026-06-30-04-linter-survey-iwyu.md)。

> 静的解析は **コンパイラ基盤の 2 エンジン**（clang static analyzer と GCC -fanalyzer）で行う。
> どちらも実際のコンパイラなので **C23 `#embed` をネイティブに解釈** でき、抑制などの回避策が要らない。
> 以前使っていた cppcheck は独自パーサが `#embed` 未対応で構文エラーになり抑制が必要だったため置き換えた
> （[self-review.md](self-review.md) §2.3）。

## テストと実行時チェック

- **cmocka + CTest**: `tests/` 配下を CTest に登録。`ctest --preset dev` で実行。
- **サニタイザ**: `asan` プリセットで AddressSanitizer / UndefinedBehaviorSanitizer を有効化
  （`cmake/Sanitizers.cmake`）。メモリ破壊・未定義動作を実行時に検出します。

## CI

`.github/workflows/ci.yml` は **Nix ベース** で、`curl | bash` 形式のインストーラや
apt PPA を使わず、`nix develop` 内で再現可能に実行します。サードパーティ Action は
コミット SHA で固定し、`permissions: contents: read` の最小権限で動かします。

1. **build & test マトリクス**: `nix develop`（Clang 20）/ `nix develop .#gcc`（GCC 15）で
   構成・ビルド・CTest（単体 + e2e）。
2. **sanitizers**: `nix-asan` プリセットで ASan/UBSan を通して CTest。
3. **lint**: `scripts/lint.sh`（clang-format / clang-tidy）。
4. **analyzer**: `.#gcc` シェルで `nix-analyzer` プリセット（GCC -fanalyzer、警告=エラー）。
5. **werror**: Release + `-Werror` ビルド。
6. **vcpkg パス**: vcpkg マニフェストでの構成・ビルド・テスト（代替経路の回帰確認）。
