# hw's tests, against the headers in hw's root: each a program, on Unity
# (dependencies/unity), its fonts in assets/.
#   cmake -S tests -B build/tests && cmake --build build/tests && ctest --test-dir build/tests
cmake_minimum_required(VERSION 3.20)
project(hw_tests C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

enable_testing()

set(HW_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
add_library(hw_unity STATIC "${HW_DIR}/dependencies/unity/unity.c")
target_include_directories(hw_unity PUBLIC "${HW_DIR}/dependencies/unity")
target_compile_definitions(hw_unity PUBLIC UNITY_SUPPORT_64)

# a test (name.c); STRICT: warnings as errors (its library's own code only)
function(hw_test name)
  add_executable(${name} ${name}.c)
  target_include_directories(${name} PRIVATE "${HW_DIR}" "${HW_DIR}/dependencies/kb" "${HW_DIR}/dependencies/minicoro")
  target_link_libraries(${name} PRIVATE hw_unity)
  if (NOT WIN32)
    target_link_libraries(${name} PRIVATE m)
  endif()
  if ("STRICT" IN_LIST ARGN AND CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${name} PRIVATE -Wall -Wextra -pedantic -Wshadow -Werror)
  endif()
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endfunction()

hw_test(layz_tests STRICT)
hw_test(hw_ds_tests)
hw_test(scripz_tests)
hw_test(coroz_tests)
hw_test(animz_tests)
hw_test(animz_plain_tests)
hw_test(ropez_tests STRICT)
hw_test(ropez_engine_tests STRICT)
hw_test(hw_ds_btree_tests STRICT)
hw_test(spritez_tests)
