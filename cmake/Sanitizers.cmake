# AddressSanitizer / UndefinedBehaviorSanitizer をまとめた INTERFACE ライブラリ。
# QUAKE_ENABLE_SANITIZERS=ON のときだけフラグを付ける（asan プリセットで有効化）。

add_library(quake_sanitizers INTERFACE)

option(QUAKE_ENABLE_SANITIZERS "ASan/UBSan を有効化する" OFF)

if(QUAKE_ENABLE_SANITIZERS)
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    set(_quake_san_flags -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_compile_options(quake_sanitizers INTERFACE ${_quake_san_flags})
    target_link_options(quake_sanitizers INTERFACE -fsanitize=address,undefined)
    message(STATUS "サニタイザ有効: Address + UndefinedBehavior")
  else()
    message(WARNING "このコンパイラではサニタイザ設定をスキップします: ${CMAKE_C_COMPILER_ID}")
  endif()
endif()
