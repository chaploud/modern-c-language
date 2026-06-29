#!/usr/bin/env bash
# 整形チェック・clang-tidy・cppcheck をまとめて実行する。
# 事前に `cmake --preset dev` で build/dev/compile_commands.json を生成しておくこと。
#
# 使い方:
#   scripts/lint.sh            # 既定プリセット dev の compile_commands を使う
#   BUILD_DIR=build/gcc scripts/lint.sh
set -euo pipefail

cd "$(dirname "$0")/.."
BUILD_DIR="${BUILD_DIR:-build/dev}"

# ツールの場所。CLANG_FORMAT / CLANG_TIDY を環境変数で上書き可能（CI で版指定する）。
# 未指定なら macOS は Homebrew LLVM を優先（Apple 標準には clang-tidy 等が無い）。
CLANG_FORMAT="${CLANG_FORMAT:-$(command -v clang-format || echo /opt/homebrew/opt/llvm/bin/clang-format)}"
CLANG_TIDY="${CLANG_TIDY:-$(command -v clang-tidy || echo /opt/homebrew/opt/llvm/bin/clang-tidy)}"
if [ -z "${CLANG_FORMAT:-}" ] || [ ! -x "$CLANG_FORMAT" ]; then
  if [ -x /opt/homebrew/opt/llvm/bin/clang-format ]; then
    CLANG_FORMAT=/opt/homebrew/opt/llvm/bin/clang-format
    CLANG_TIDY=/opt/homebrew/opt/llvm/bin/clang-tidy
  fi
fi

# macOS の Homebrew clang-tidy は SDK を見つけられないため sysroot を渡す。
# Nix シェル内では clang ラッパーが正しい sysroot を持つので不要（むしろ渡すと衝突）。
TIDY_EXTRA=()
if [ "$(uname)" = "Darwin" ] && [ -z "${IN_NIX_SHELL:-}" ]; then
  TIDY_EXTRA=(--extra-arg=-isysroot "--extra-arg=$(xcrun --show-sdk-path)")
fi

mapfile -t C_FILES < <(git ls-files '*.c' '*.h')
mapfile -t SRC_FILES < <(git ls-files 'src/libquake/*.c' 'src/edge/*.c' 'src/server/*.c')

echo "==> clang-format（差分チェック）"
"$CLANG_FORMAT" --dry-run --Werror "${C_FILES[@]}"

echo "==> clang-tidy"
for f in "${SRC_FILES[@]}"; do
  "$CLANG_TIDY" -p "$BUILD_DIR" "${TIDY_EXTRA[@]}" "$f"
done

echo "==> cppcheck"
cppcheck --enable=warning,style,performance,portability \
  --std=c23 --language=c --inline-suppr \
  --suppressions-list=.cppcheck-suppressions \
  --error-exitcode=1 \
  -I src/libquake/include \
  src/libquake src/edge src/server

echo "==> すべて通過"
