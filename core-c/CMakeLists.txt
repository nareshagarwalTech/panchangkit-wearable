cmake_minimum_required(VERSION 3.16)
project(panchangkit_core VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(panchang STATIC
  src/astro_time.c
  src/solar.c
  src/lunar.c
  src/panchang.c
  src/serialize.c
  src/i18n_tables.c)

target_include_directories(panchang PUBLIC include PRIVATE src)

if(MSVC)
  target_compile_options(panchang PRIVATE /W4 /WX /utf-8)
else()
  target_compile_options(panchang PRIVATE -Wall -Wextra -Werror -pedantic)
endif()

# libm is the only link-time dependency (and is part of libc on Apple/Android).
include(CheckLibraryExists)
check_library_exists(m sin "" PANCHANG_HAVE_LIBM)
if(PANCHANG_HAVE_LIBM)
  target_link_libraries(panchang PUBLIC m)
endif()

option(PANCHANG_BUILD_TESTS "Build the accuracy and size test suite" ON)
if(PANCHANG_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/CMakeLists.txt")
  enable_testing()
  add_subdirectory(../tests ${CMAKE_CURRENT_BINARY_DIR}/tests)
endif()
