# コアライブラリ libquake（純 ISO C23）。
find_package(cJSON CONFIG REQUIRED)

add_library(quake
  ring_buffer.c
  detector.c
  event.c
  sensor_sim.c
  correlator.c
  protocol.c
  version.c
)
add_library(quake::quake ALIAS quake)

# 公開ヘッダのパスだけを利用者へ伝播させる（実装ディレクトリは隠す）。
target_include_directories(quake
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

# cJSON は実装の詳細なので PRIVATE。利用者に依存を漏らさない。
target_link_libraries(quake
  PRIVATE
    cjson
    quake_warnings
    quake_sanitizers
)

# 数学ライブラリ（Linux では別ライブラリ、macOS では libSystem に含まれる）。
find_library(MATH_LIBRARY m)
if(MATH_LIBRARY)
  target_link_libraries(quake PRIVATE ${MATH_LIBRARY})
endif()

# version.c は #embed でこのファイルを取り込むので、変更時に再ビルドさせる。
set_source_files_properties(version.c
  PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/quake_version.txt"
)
