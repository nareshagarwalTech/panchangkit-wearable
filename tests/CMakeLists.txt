# Built from core-c/CMakeLists.txt (add_subdirectory) when PANCHANG_BUILD_TESTS=ON.
add_executable(test_panchang test_panchang.c)
target_include_directories(test_panchang PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../core-c/src
  ${CMAKE_CURRENT_SOURCE_DIR}/../ble-spec)
target_link_libraries(test_panchang PRIVATE panchang)
if(NOT MSVC)
  target_compile_options(test_panchang PRIVATE -Wall -Wextra -Werror)
endif()
add_test(NAME panchang_accuracy_and_size COMMAND test_panchang)
