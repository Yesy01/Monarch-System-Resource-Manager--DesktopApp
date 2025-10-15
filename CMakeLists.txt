cmake_minimum_required(VERSION 3.21)
project(monarch VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Find Qt 6 modules
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Charts)

# Sources
set(SRC
  src/main.cpp
  src/main_window.h src/main_window.cpp
  src/process_model.h src/process_model.cpp
  src/platform_adapter.h src/platform_adapter.cpp
  src/collector.h src/collector.cpp
  src/logger.h src/logger.cpp
  src/perf_view.h src/perf_view.cpp
  src/cpu_view.cpp src/cpu_view.h
  src/mem_view.cpp src/mem_view.h
  src/disk_view.cpp src/disk_view.h
  src/net_view.cpp src/net_view.h
)

# add_executable(monarch ${SRC})
add_executable(monarch MACOSX_BUNDLE ${SRC})

target_link_libraries(monarch PRIVATE Qt6::Core Qt6::Widgets Qt6::Charts)
target_compile_definitions(monarch PRIVATE QT_NO_KEYWORDS)


set_target_properties(monarch PROPERTIES MACOSX_BUNDLE FALSE)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang|GNU")
  target_compile_options(monarch PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(ENABLE_TESTS "Build unit tests" ON)

if(ENABLE_TESTS AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  enable_testing()
  add_subdirectory(tests)
endif()
