# 3.25 for the presets file (version 6, with its workflow presets)
cmake_minimum_required(VERSION 3.25)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_DISABLE_SOURCE_CHANGES ON)
set(CMAKE_DISABLE_IN_SOURCE_BUILD ON)

project(nampower C CXX RC)

if (CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "64-bit unsupported.  nampower integrates with the 1.12.1 client which is only 32 bit")
endif()

if (NOT EXISTS "${CMAKE_SOURCE_DIR}/external/minhook/include/MinHook.h")
    message(FATAL_ERROR "MinHook not found.  Run 'git submodule update --init'")
endif()

add_definitions(-DUNICODE -D_UNICODE -D_SCL_SECURE_NO_WARNINGS -D_CRT_SECURE_NO_WARNINGS)

# MinHook from the external/minhook submodule, built from its sources here so its own install rules
# stay out of the release
add_library(minhook STATIC
        external/minhook/src/buffer.c
        external/minhook/src/hook.c
        external/minhook/src/trampoline.c
        external/minhook/src/hde/hde32.c
)
target_include_directories(minhook PUBLIC external/minhook/include)

add_subdirectory(nampower)

install(FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
        DESTINATION "${CMAKE_INSTALL_PREFIX}")
