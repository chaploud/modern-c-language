add_executable(quake-server
  main.c
  net.c
)

# POSIX ソケット / poll を使うため GNU C23（gnu23）でビルドする。
set_target_properties(quake-server PROPERTIES C_EXTENSIONS ON)

target_link_libraries(quake-server
  PRIVATE
    quake::quake
    quake_warnings
    quake_sanitizers
)
