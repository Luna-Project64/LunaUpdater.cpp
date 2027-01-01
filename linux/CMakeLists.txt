cmake_minimum_required(VERSION 3.24)

set(CMAKE_C_COMPILER "clang" CACHE STRING "C compiler" FORCE)
set(CMAKE_CXX_COMPILER "clang++" CACHE STRING "C++ compiler" FORCE)
project(LunaU LANGUAGES C CXX)

set(DOWS "${CMAKE_SOURCE_DIR}/dows-release" CACHE PATH "SDK of dows")
include(${DOWS}/cmake/dows.cmake)

add_library(miniz STATIC ../third_party/miniz/miniz.c)
target_include_directories(miniz SYSTEM PUBLIC ../third_party/miniz)
target_compile_definitions(miniz PUBLIC MINIZ_NO_STDIO MINIZ_NO_ZLIB_COMPATIBLE_NAMES)

add_executable(LunaU
    ../src/install.cpp
    ../src/luna_linux.cpp
    ../src/main.cpp
    ../src/net.cpp
    ../src/package.cpp
    ../src/release.cpp
    ../src/sha256.cpp
)
target_include_directories(LunaU SYSTEM PRIVATE ../third_party)
target_compile_options(LunaU PRIVATE -Wall -Wextra)
target_compile_definitions(LunaU PRIVATE UNICODE _UNICODE NOMINMAX)
target_link_libraries(LunaU PRIVATE miniz
    dows::dows dows::user32 dows::win32u dows::gdi32 dows::imm32 dows::atlthunk dows::idl
    dows::ole32 dows::oleaut32 dows::combase dows::coml2 dows::comctl32 dows::SDL3
)
dows_target(LunaU RPATH /rt RC ../res/app.rc RC_OPTIONS -DDOWS)
