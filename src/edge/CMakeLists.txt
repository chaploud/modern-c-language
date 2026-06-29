add_executable(quake-edge
  main.c
  net.c
)

# POSIX ソケット API を使うため GNU C23（gnu23）でビルドする。
set_target_properties(quake-edge PROPERTIES C_EXTENSIONS ON)

target_link_libraries(quake-edge
  PRIVATE
    quake::quake
    quake_warnings
    quake_sanitizers
)
