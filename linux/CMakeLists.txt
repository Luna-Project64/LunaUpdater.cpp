cmake_minimum_required(VERSION 3.24)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_COMPILER "clang" CACHE STRING "C compiler" FORCE)
set(CMAKE_CXX_COMPILER "clang++" CACHE STRING "C++ compiler" FORCE)

project(LunaU LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(CMAKE_INSTALL_RPATH "$ORIGIN/rt")
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)

set(ROOT ${CMAKE_SOURCE_DIR}/..)
set(DOWS ${CMAKE_SOURCE_DIR}/dows-release)

add_compile_options(-ggdb)
add_compile_definitions(DOWS)

add_library(updater STATIC
    ${ROOT}/src/install.cpp
    ${ROOT}/src/package.cpp
    ${ROOT}/src/release.cpp
    ${ROOT}/src/sha256.cpp
    ${ROOT}/third_party/miniz/miniz.c)
target_include_directories(updater PUBLIC ${ROOT}/src)
target_include_directories(updater SYSTEM PRIVATE ${ROOT}/third_party ${ROOT}/third_party/miniz)
target_compile_definitions(updater PRIVATE MINIZ_NO_STDIO MINIZ_NO_ZLIB_COMPATIBLE_NAMES)
target_compile_options(updater PRIVATE -Wall -Wextra)

set(RES_FILE ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/LunaU.res)
add_custom_command(
    OUTPUT ${RES_FILE}
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${DOWS}/wrc
        -DDOWS
        -I${ROOT}/res
        -I${DOWS}/include
        -I${DOWS}/idl
        -o ${RES_FILE}
        ${ROOT}/res/app.rc
    DEPENDS ${ROOT}/res/app.rc ${ROOT}/res/resource.h
    COMMENT "Compiling app.rc with wrc"
    VERBATIM
)
add_custom_target(LunaU_res ALL DEPENDS ${RES_FILE})

add_executable(LunaU ${ROOT}/src/main.cpp ${ROOT}/src/luna_linux.cpp ${ROOT}/src/net.cpp)
add_dependencies(LunaU LunaU_res)
target_compile_options(LunaU PRIVATE
    -mssse3
    -fms-extensions
    -ivfsoverlay ${DOWS}/win.yaml
    -Wall -Wextra
)
target_compile_definitions(LunaU PRIVATE
    UNICODE _UNICODE NOMINMAX
    __WINESRC__ WINE_UNICODE_NATIVE WINE_UNIX_LIB _M_X64
    WINVER=0x0600 _WIN32_WINNT=0x0600 _WIN32_IE=0x0600
    _WCHAR_T_DEFINED _WCTYPE_T_DEFINED
)
target_include_directories(LunaU SYSTEM PRIVATE /dows ${DOWS}/include ${DOWS}/idl)
target_link_directories(LunaU PRIVATE ${DOWS}/lib)
target_link_libraries(LunaU PRIVATE updater
    dows user32 win32u gdi32 imm32 atlthunk idl ole32 oleaut32 combase coml2 comctl32 SDL3)

