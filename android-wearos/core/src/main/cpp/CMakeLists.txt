cmake_minimum_required(VERSION 3.22.1)
project(panchang_jni C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# The shared C99 engine lives at the repository root.
set(PANCHANG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../../core-c ${CMAKE_CURRENT_BINARY_DIR}/core-c)

add_library(panchang_jni SHARED panchang_jni.c)
target_compile_options(panchang_jni PRIVATE -Wall -Wextra -Werror)
target_link_libraries(panchang_jni PRIVATE panchang)
# 16 KB page-size compatibility (Android 15+).
target_link_options(panchang_jni PRIVATE "-Wl,-z,max-page-size=16384")
