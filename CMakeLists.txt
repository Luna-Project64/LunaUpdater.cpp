cmake_minimum_required(VERSION 3.20)
project(LunaU LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(updater STATIC
    src/install.cpp
    src/luna_windows.cpp
    src/net.cpp
    src/package.cpp
    src/release.cpp
    src/sha256.cpp
    third_party/miniz/miniz.c)
target_include_directories(updater PUBLIC src)
target_include_directories(updater SYSTEM PRIVATE third_party third_party/miniz)
target_compile_definitions(updater PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0601 PRIVATE MINIZ_NO_STDIO MINIZ_NO_ZLIB_COMPATIBLE_NAMES)
target_link_libraries(updater PUBLIC winhttp shell32 ole32 advapi32 user32)

if(MSVC)
    target_compile_options(updater PUBLIC /W4 /utf-8)
else()
    target_compile_options(updater PUBLIC -Wall -Wextra)
    target_link_options(updater PUBLIC -static)
endif()

add_executable(LunaU WIN32 src/main.cpp res/app.rc)
target_link_libraries(LunaU PRIVATE updater comctl32)
if(MSVC)
    target_link_options(LunaU PRIVATE /MANIFEST:NO)
else()
    target_link_options(LunaU PRIVATE -s -municode)
endif()

