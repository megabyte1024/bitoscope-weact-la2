# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.30...4.4)

project(bitoscope_weact_la2 VERSION 0.6.0 LANGUAGES C CXX)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(cmake/BitoscopeBuildJobs.cmake)
include(cmake/BitoscopeOptimization.cmake)

add_subdirectory(sdk)

include(cmake/BitoscopeOwnTargetWarnings.cmake)
include(cmake/BitoscopeUtf8CodePage.cmake)

function(weact_la2_compile_settings target)
  target_compile_features(${target} PUBLIC cxx_std_23)
  if(MSVC)
    target_compile_options(${target} PRIVATE /utf-8)
    target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  endif()
endfunction()

add_library(weact_la2_logic STATIC
    src/open_firmware_link.cpp
    src/open_firmware_protocol.cpp
    src/weact_command_link.cpp
    src/weact_protocol.cpp
)
target_include_directories(weact_la2_logic PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
weact_la2_compile_settings(weact_la2_logic)

add_library(weact_la2_driver STATIC
    src/analyzer_session.cpp
    src/open_firmware_session.cpp
    src/usb_command_pipe.cpp
    src/weact_driver.cpp
    src/weact_session.cpp
)
target_link_libraries(weact_la2_driver PUBLIC weact_la2_logic bitoscope_driver_usb_sdk)
weact_la2_compile_settings(weact_la2_driver)

add_executable(weact_la2 src/main.cpp)
target_link_libraries(weact_la2 PRIVATE weact_la2_driver)
weact_la2_compile_settings(weact_la2)
set_target_properties(weact_la2 PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/drivers")

include(cmake/BitoscopeInstallPlugins.cmake)
bitoscope_install_plugins("$<TARGET_FILE_DIR:weact_la2>" drivers weact_la2)

if(EXISTS "${CMAKE_SOURCE_DIR}/private/CMakeLists.txt")
  # WHY: Here, not in the subdirectory: ctest looks for its test file in the top build directory.
  enable_testing()
  add_subdirectory(private)
endif()

# WHY: Last, after every add_subdirectory: a target added below this line would get no warnings or optimization.
bitoscope_enable_warnings_on_own_targets("${CMAKE_SOURCE_DIR}")
bitoscope_optimize_own_targets("${CMAKE_SOURCE_DIR}")
bitoscope_use_utf8_in_own_programs("${CMAKE_SOURCE_DIR}")
