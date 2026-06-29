# quakelink プロジェクト方針

モダンな C23 のエコシステム・開発環境・ビルド/パッケージ/テスト/品質ツールを
実証するためのリファレンスプロジェクト（題材: 地震早期検知パイプライン）。

## 言語ポリシー（重要）

- **ドキュメント・コメントは日本語にできるものはすべて日本語で書く。**
  - README、`docs/*.md`、ソースコード中のコメントは日本語。
  - コミットメッセージも日本語で簡潔に。
- 例外として英語のままにするもの:
  - 識別子（関数名・型名・変数名・マクロ・JSON キーなど）。
  - 外部ツール名・規格名・API 名などの固有名詞。
- 識別子に日英混在のコメントを付けて読みにくくしない。日本語として自然な説明文にする。

## 技術スタック

- 言語規格: ISO C23（ライブラリは `-std=c23` 厳格、POSIX 実行ファイルは `gnu23`）
- コンパイラ: Apple Clang 21 / Homebrew GCC 15.2（CI で両方）
- ビルド: CMake 4 + Ninja + `CMakePresets.json`
- パッケージ管理: vcpkg マニフェストモード（`vcpkg.json`、`VCPKG_ROOT=$HOME/vcpkg`）
- 依存: cJSON（ワイヤプロトコル）, cmocka（テスト）
- 整形/静的解析: clang-format / clang-tidy（clang static analyzer）/ GCC -fanalyzer
  - cppcheck は C23 #embed 未対応のため廃止。コンパイラ基盤の 2 エンジンに統一（詳細 docs/self-review.md §2.3）
- テスト: cmocka + CTest、ASan/UBSan プリセット
- CI: GitHub Actions（GCC + Clang マトリクス）

## コメントの粒度（グローバル方針の再掲）

- 自明でない Why（隠れた制約・直感に反する挙動・特定バグの回避）のみ書く。
- セッション中の経緯をダラダラ書かない。簡潔に。
