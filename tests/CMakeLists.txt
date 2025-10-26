cmake_minimum_required(VERSION 3.18)

find_package(Qt6 REQUIRED COMPONENTS Test Core)

set(CMAKE_AUTOMOC ON)

add_executable(test_cpu_math
  test_cpu_math.cpp
)

target_link_libraries(test_cpu_math PRIVATE Qt6::Test Qt6::Core)

set_target_properties(test_cpu_math PROPERTIES
  MACOSX_BUNDLE FALSE
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests)

add_test(NAME cpu_math COMMAND test_cpu_math -platform offscreen)
