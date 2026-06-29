cmake_minimum_required(VERSION 3.28)

project(quakelink
  VERSION 1.0.0
  DESCRIPTION "ISO C23 地震早期検知パイプライン"
  LANGUAGES C
)

# ── C23 を全ターゲットの既定にする ──────────────────────────────
# ライブラリは厳格な ISO C23（拡張なし）。POSIX を使う実行ファイルだけ
# 個別に C_EXTENSIONS ON（= gnu23）へ切り替える。
set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# clangd / clang-tidy / cppcheck 用に常に出力する。
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 単体ビルド時の既定ビルドタイプ。
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "ビルドタイプ" FORCE)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompileOptions)
include(Sanitizers)

option(QUAKE_BUILD_TESTS "単体テストをビルドする" ON)

add_subdirectory(src)

if(QUAKE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
