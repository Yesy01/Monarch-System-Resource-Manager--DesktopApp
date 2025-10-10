cmake_minimum_required(VERSION 3.21)
project(monarch VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Let Ninja be fast (optional)
if(NOT CMAKE_GENERATOR)
  set(CMAKE_GENERATOR "Ninja" CACHE INTERNAL "" FORCE)
endif()

# Find Qt6 (Widgets only for now)
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Sources
set(SRC
  src/main.cpp
  src/main_window.h src/main_window.cpp
  src/process_model.h src/process_model.cpp
  src/platform_adapter.h src/platform_adapter.cpp
  src/collector.h src/collector.cpp
  src/logger.h src/logger.cpp
)

add_executable(monarch ${SRC})
target_link_libraries(monarch PRIVATE Qt6::Core Qt6::Widgets)

# macOS app bundle off to keep it simple for Terminal runs
set_target_properties(monarch PROPERTIES MACOSX_BUNDLE FALSE)

# Helpful warnings
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang|GNU")
  target_compile_options(monarch PRIVATE -Wall -Wextra -Wpedantic)
endif()
