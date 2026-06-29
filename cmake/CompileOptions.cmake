# 共通のコンパイル警告を集めた INTERFACE ライブラリ。
# 各ターゲットが target_link_libraries(... PRIVATE quake_warnings) で取り込む。

add_library(quake_warnings INTERFACE)

set(_quake_gnuish "$<C_COMPILER_ID:GNU,Clang,AppleClang>")

target_compile_options(quake_warnings INTERFACE
  "$<${_quake_gnuish}:-Wall>"
  "$<${_quake_gnuish}:-Wextra>"
  "$<${_quake_gnuish}:-Wpedantic>"
  "$<${_quake_gnuish}:-Wshadow>"
  "$<${_quake_gnuish}:-Wconversion>"
  "$<${_quake_gnuish}:-Wsign-conversion>"
  "$<${_quake_gnuish}:-Wcast-qual>"
  "$<${_quake_gnuish}:-Wnull-dereference>"
  "$<${_quake_gnuish}:-Wdouble-promotion>"
  "$<${_quake_gnuish}:-Wformat=2>"
)

# CI では警告をエラー扱いにする（ローカルでは既定 OFF）。
option(QUAKE_WERROR "警告をエラーとして扱う" OFF)
target_compile_options(quake_warnings INTERFACE
  "$<$<AND:$<BOOL:${QUAKE_WERROR}>,${_quake_gnuish}>:-Werror>"
)

# GCC 内蔵の静的解析器 -fanalyzer（C23 #embed をネイティブに解釈する）。
# QUAKE_ANALYZER=ON かつ GCC のときだけ有効化する（analyzer プリセットで使用）。
option(QUAKE_ANALYZER "GCC -fanalyzer による静的解析を有効化する（GCC のみ）" OFF)
if(QUAKE_ANALYZER)
  if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_compile_options(quake_warnings INTERFACE -fanalyzer)
    message(STATUS "静的解析有効: GCC -fanalyzer")
  else()
    message(WARNING "-fanalyzer は GCC 専用です。現在のコンパイラでは無効: ${CMAKE_C_COMPILER_ID}")
  endif()
endif()
