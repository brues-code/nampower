cmake_minimum_required(VERSION 3.15)

# CMake 3.15: the MSVC runtime is selected via CMAKE_MSVC_RUNTIME_LIBRARY
cmake_policy(SET CMP0091 NEW)

# Statically link the CRT so the produced binaries don't need the VC++ redist.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_DISABLE_SOURCE_CHANGES ON)
set(CMAKE_DISABLE_IN_SOURCE_BUILD ON)

project(nampower C CXX)

if (CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "64-bit unsupported.  nampower integrates with the 1.12.1 client which is only 32 bit")
endif()

if (NOT EXISTS "${CMAKE_SOURCE_DIR}/external/minhook/include/MinHook.h")
    message(FATAL_ERROR "MinHook not found.  Run 'git submodule update --init'")
endif()

add_definitions(-DUNICODE -D_UNICODE -D_SCL_SECURE_NO_WARNINGS -D_CRT_SECURE_NO_WARNINGS)
include_directories(
        "Include"
        "${CMAKE_CURRENT_SOURCE_DIR}"
)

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
