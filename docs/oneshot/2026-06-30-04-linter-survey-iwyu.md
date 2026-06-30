# 04. C 静的解析・linter サーベイと IWYU 実験

*2026-06-30 / 一部はコードへ反映済み（後述）*

「より良い C(C23) コードを書くための、支持されている linter は何か」を調べ、
現状スタック（clang-format / clang-tidy / GCC -fanalyzer / ASan・UBSan）に足すと
価値があるものを 1 つ実際に導入・実験した記録。

## サーベイ: 2026 年時点の主な C 静的解析

| ツール | 種別 | C23 対応 | 位置づけ |
|--------|------|---------|---------|
| **clang-tidy**（導入済み） | lint + clang static analyzer | ◎（clang 基盤） | 事実上の標準。bugprone/可読性/解析を一括 |
| **GCC -fanalyzer**（導入済み） | コンパイラ内蔵解析 | ◎（GCC 基盤） | clang SA と独立した第2エンジン。`#embed` もネイティブ |
| **include-what-you-use (IWYU)** | ヘッダ衛生 | ○（clang 基盤） | 「使うものだけ include」。下で実験 |
| **Frama-C** | 健全な値解析・形式手法 | △ | 強力だが ACSL 注釈前提・重い。C23 新機能は弱い |
| **CodeChecker** | 上記の集約 + Web UI + 抑制管理 | ◎ | clang SA/tidy/cppcheck をまとめCI/レビュー向け |
| **cppcheck** | 独自パーサ解析 | ✗（#embed 未対応） | 本プロジェクトでは廃止済み（§toolchain / self-review §2.3） |
| **PVS-Studio** | 商用（FOSS は条件付き無料） | ◎ | 高機能だが商用。本プロジェクトは OSS/ライセンス不要方針のため不採用 |

要点: コンパイラ基盤（clang-tidy / -fanalyzer）が C23 では最も確実。`#embed` 等の新機能を
正しく解釈できるのは「実際のコンパイラをフロントエンドに持つ」ものに限られる。
現状スタックに対する**明確な隙間はヘッダ衛生**で、その専用ツールが IWYU。

## 実験: include-what-you-use (IWYU)

nixpkgs の `include-what-you-use` 0.26（clang 22 基盤）を `nix shell` で取得し、全 C ソースに実行。

```sh
SDK=$(xcrun --show-sdk-path)
nix shell nixpkgs#include-what-you-use --command \
  include-what-you-use -std=gnu23 -isysroot "$SDK" -Isrc/libquake/include -x c <file>
```

### 判明したこと

1. **【macOS の落とし穴】IWYU は libc の内部ヘッダを提案する。**
   `<stdio.h>` の代わりに `<_stdio.h>`、`<string.h>` の代わりに `<_string.h>` …のように、
   Darwin のモジュール内部ヘッダを「正しい include」として勧めてくる。これはマッピングファイル
   （`.imp`）無しの IWYU + macOS で既知の挙動で、**そのまま適用すると壊れる**。
   実運用するなら Darwin 用マッピング `.imp` を用意するか、Linux/CI 上で回す必要がある。
2. **【設計と衝突】傘ヘッダ `quake/quake.h` を分解せよと提案する。**
   IWYU 哲学では実行ファイルは使う個別ヘッダ（`quake/detector.h` 等）を直接 include すべき、となる。
   だが本プロジェクトの傘ヘッダは**意図的な利便 API**。ライブラリ自身の実行ファイルが傘を使うのは妥当と判断し、不採用。
3. **【真の指摘＝採用】未使用 include を発見。**
   `src/edge/net.c` と `src/server/net.c` が `<string.h>` を include しているが、`str*`/`mem*` を
   一切使っていなかった（コンパイラは未使用 include を警告しないので素通りしていた）。
   → **両ファイルから `<string.h>` を削除した**（このレポートと同じコミット）。
4. **libquake 本体の `.c` は IWYU 的に「正しい include」**と判定された（ヘッダ衛生は良好）。

### 判断

- **IWYU は CI の常設ゲートにはしない**。macOS では内部ヘッダ誤提案のためマッピング整備が要り、
  傘ヘッダ方針とも衝突するため、ノイズが大きい。**オンデマンドで回し、正しい指摘だけ取り込む**運用とする。
- 今回の実験で見つかった**未使用 include は実際に修正**した。
- ヘッダ衛生を CI で軽く担保したい場合は、clang-tidy の `misc-include-cleaner` を限定的に有効化する
  選択肢もあるが、こちらも傘ヘッダ／システムヘッダで誤検出が多いため、現状は見送り。

## 出典

- [Clang-Tidy — Extra Clang Tools docs](https://clang.llvm.org/extra/clang-tidy/)
- [Clang Static Analyzer](https://clang-analyzer.llvm.org/)
- [include-what-you-use (GitHub)](https://github.com/include-what-you-use/include-what-you-use) ／ [WhyIWYU](https://github.com/include-what-you-use/include-what-you-use/blob/master/docs/WhyIWYU.md) ／ [IWYUFAQ（マッピングファイル）](https://github.com/include-what-you-use/include-what-you-use/blob/master/docs/IWYUFAQ.md)
- [Frama-C](https://frama-c.com/) ／ [CodeChecker](https://github.com/Ericsson/codechecker)
- [120 C Static Analysis Tools — analysis-tools.dev](https://www.analysis-tools.dev/tag/c)
