cmake_minimum_required(VERSION 3.20)
project(plane_companion VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(COMPANION_WERROR "Treat warnings as errors" ON)
option(COMPANION_BUILD_TESTS "Build unit tests" ON)
option(COMPANION_BUILD_FUZZER "Build libFuzzer target" OFF)
option(COMPANION_BUILD_DAEMONS "Build companiond and otad" ON)

add_library(companion_warnings INTERFACE)
target_compile_options(companion_warnings INTERFACE
  -Wall
  -Wextra
  -Wpedantic
)
if(COMPANION_WERROR)
  target_compile_options(companion_warnings INTERFACE -Werror)
endif()

add_library(companion_cxx_hotpath INTERFACE)
target_compile_options(companion_cxx_hotpath INTERFACE
  -fno-exceptions
  -fno-rtti
)

add_library(c_parser STATIC
  src/c_parser/ring_buffer.c
  src/c_parser/frame_codec.c
)
target_include_directories(c_parser PUBLIC src/c_parser)
target_link_libraries(c_parser PUBLIC companion_warnings m)

add_library(companion_core STATIC
  src/daemon/state_machine.cpp
)
target_include_directories(companion_core PUBLIC src/daemon src/c_parser src/common)
target_link_libraries(companion_core PUBLIC companion_warnings companion_cxx_hotpath)

add_library(companion_runtime STATIC
  src/daemon/runtime.cpp
)
target_include_directories(companion_runtime PUBLIC src/daemon src/c_parser src/common)
target_link_libraries(companion_runtime PUBLIC companion_core companion_warnings)

add_library(companion_sensors STATIC
  src/buses/bus_codec.c
  src/sensors/icm42688.c
  src/sensors/bmp390.c
)
target_include_directories(companion_sensors PUBLIC src/buses src/sensors)
target_link_libraries(companion_sensors PUBLIC companion_warnings m)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_sources(companion_sensors PRIVATE
    src/buses/spi_bus.cpp
    src/buses/i2c_bus.cpp
    src/sensors/imu_spi.cpp
    src/sensors/baro_i2c.cpp
  )
  target_include_directories(companion_sensors PUBLIC src/common)
endif()

if(COMPANION_BUILD_DAEMONS AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/daemon/CMakeLists.txt")
    add_subdirectory(src/daemon)
  endif()
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/ota/CMakeLists.txt")
    add_subdirectory(src/ota)
  endif()
endif()

if(COMPANION_BUILD_TESTS)
  enable_testing()
  find_package(GTest QUIET)
  if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(
      googletest
      URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
    if(TARGET gtest)
      target_compile_options(gtest PRIVATE -Wno-character-conversion)
    endif()
    if(TARGET gtest_main)
      target_compile_options(gtest_main PRIVATE -Wno-character-conversion)
    endif()
  endif()
  add_executable(test_c_parser tests/unit/test_c_parser.cpp)
  target_link_libraries(test_c_parser PRIVATE c_parser GTest::gtest_main companion_warnings)
  add_test(NAME test_c_parser COMMAND test_c_parser)

  add_executable(test_state_machine tests/unit/test_state_machine.cpp)
  target_link_libraries(test_state_machine PRIVATE companion_core GTest::gtest_main companion_warnings)
  add_test(NAME test_state_machine COMMAND test_state_machine)

  add_library(companion_boot STATIC src/daemon/boot_slot.cpp)
  target_include_directories(companion_boot PUBLIC src/daemon)
  target_link_libraries(companion_boot PUBLIC companion_warnings)
  add_executable(test_sensors tests/unit/test_sensors.cpp)
  target_link_libraries(test_sensors PRIVATE companion_sensors companion_boot GTest::gtest_main
                        companion_warnings)
  add_test(NAME test_sensors COMMAND test_sensors)
endif()

if(COMPANION_BUILD_FUZZER)
  target_compile_options(c_parser PRIVATE -fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer)
  add_executable(fuzz_c_parser tests/unit/fuzz_c_parser.c)
  target_link_libraries(fuzz_c_parser PRIVATE c_parser)
  target_compile_options(fuzz_c_parser PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
  target_link_options(fuzz_c_parser PRIVATE -fsanitize=fuzzer,address,undefined)
endif()
