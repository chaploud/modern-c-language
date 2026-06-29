find_package(cmocka CONFIG REQUIRED)

find_library(MATH_LIBRARY m)

# テスト実行ファイルを 1 つ追加して CTest に登録する補助関数。
# テストには厳格な警告（quake_warnings）を適用しない: cmocka のマクロ展開が
# -Wconversion 等に引っかかるのを避けるため。サニタイザは適用する。
function(quake_add_test name)
  add_executable(${name} ${name}.c)
  target_link_libraries(${name} PRIVATE quake::quake cmocka::cmocka quake_sanitizers)
  if(MATH_LIBRARY)
    target_link_libraries(${name} PRIVATE ${MATH_LIBRARY})
  endif()
  add_test(NAME ${name} COMMAND ${name})
endfunction()

quake_add_test(test_ring_buffer)
quake_add_test(test_detector)
quake_add_test(test_event)
quake_add_test(test_protocol)
quake_add_test(test_correlator)
quake_add_test(test_sensor_sim)
