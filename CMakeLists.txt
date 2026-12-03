# SPDX-FileCopyrightText: 2026 Ujudhammo
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
cmake_minimum_required(VERSION 3.16)
project(Sampajanna VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Lõi: không phụ thuộc Qt, dùng chung cho ba hệ.
add_library(sj_core STATIC
  core/src/health.cpp core/src/top.cpp core/src/calibration.cpp core/src/hub.cpp core/src/history.cpp)
target_include_directories(sj_core PUBLIC core/include)

if(WIN32)
  add_library(sj_reader STATIC platform/windows/reader_win.cpp)
  target_compile_definitions(sj_reader PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
  target_link_libraries(sj_reader PUBLIC sj_core setupapi pdh psapi)
elseif(APPLE)
  add_library(sj_reader STATIC platform/macos/reader_mac.cpp)
  target_link_libraries(sj_reader PUBLIC sj_core "-framework CoreFoundation" "-framework IOKit")
else()
  add_library(sj_reader STATIC platform/linux/reader_linux.cpp)
  target_link_libraries(sj_reader PUBLIC sj_core)
endif()

if(MSVC)
  target_compile_definitions(sj_core PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(sj_core PRIVATE /W4 /utf-8)
  target_compile_options(sj_reader PRIVATE /W4 /utf-8)
else()
  target_compile_options(sj_core PRIVATE -Wall -Wextra)
  target_compile_options(sj_reader PRIVATE -Wall -Wextra)
endif()

enable_testing()
add_executable(sj_tests tests/test_core.cpp)
target_link_libraries(sj_tests PRIVATE sj_reader)
if(MSVC)
  target_compile_options(sj_tests PRIVATE /utf-8)
endif()
add_test(NAME core COMMAND sj_tests)

# Công cụ dòng lệnh để thử trên máy thật: in số liệu và Top 5.
add_executable(sj_probe tools/probe.cpp)
target_link_libraries(sj_probe PRIVATE sj_reader)
if(MSVC)
  target_compile_options(sj_probe PRIVATE /utf-8)
endif()
