# SPDX-FileCopyrightText: 2026 Ujudhammo
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
cmake_minimum_required(VERSION 3.16)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Sàn macOS")
project(Sampajanna VERSION 0.1.0 LANGUAGES CXX)
# macOS: gọi API mới hơn sàn 10.13 mà không kiểm phiên bản là lỗi biên dịch (đặc tả 06 mục 3.6, G-14).
if(APPLE)
  add_compile_options(-Werror=unguarded-availability-new)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Sàn hệ điều hành như DhammaKey: Windows 7, macOS 10.13 (Sư dặn 03/12/2026: phải chạy trên máy đời cũ).
if(WIN32)
  add_compile_definitions(_WIN32_WINNT=0x0601 WINVER=0x0601)
endif()

# Lõi: không phụ thuộc Qt, dùng chung cho ba hệ.
add_library(sj_core STATIC
  core/src/health.cpp core/src/top.cpp core/src/calibration.cpp core/src/hub.cpp core/src/history.cpp core/src/fsutil.cpp core/src/snapshot.cpp core/src/result.cpp core/src/logger.cpp
  core/src/clock.cpp core/src/kvfile.cpp core/src/config.cpp core/src/state.cpp core/src/paths.cpp core/src/migrate.cpp core/src/alerts.cpp)
target_include_directories(sj_core PUBLIC core/include)

if(WIN32)
  add_library(sj_reader STATIC platform/windows/reader_win.cpp)
  target_compile_definitions(sj_reader PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
  target_link_libraries(sj_reader PUBLIC sj_core setupapi pdh psapi)
elseif(APPLE)
  add_library(sj_reader STATIC platform/macos/reader_mac.cpp platform/macos/cpu_temp_mac.cpp platform/macos/gpu_mac.cpp)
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

# Thử Reading<T> và hợp đồng Reader (S3)
add_executable(sj_reading_tests tests/test_reading.cpp)
target_link_libraries(sj_reading_tests PRIVATE sj_reader)
if(MSVC)
  target_compile_options(sj_reading_tests PRIVATE /W4 /utf-8)
else()
  target_compile_options(sj_reading_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME reading COMMAND sj_reading_tests)

# Thử Result, Err, Logger (S4)
add_executable(sj_logger_tests tests/test_logger.cpp)
target_link_libraries(sj_logger_tests PRIVATE sj_core)
if(MSVC)
  target_compile_options(sj_logger_tests PRIVATE /W4 /utf-8)
else()
  target_compile_options(sj_logger_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME logger COMMAND sj_logger_tests)

# Thử KvFile, Config, StateStore, di cư QSettings (S5)
add_executable(sj_config_tests tests/test_config.cpp)
target_link_libraries(sj_config_tests PRIVATE sj_core)
if(MSVC)
  target_compile_options(sj_config_tests PRIVATE /W4 /utf-8)
else()
  target_compile_options(sj_config_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME config COMMAND sj_config_tests)

# Thử pin.csv bản 2 và canh-bao.csv (S6)
add_executable(sj_store_tests tests/test_store.cpp)
target_link_libraries(sj_store_tests PRIVATE sj_core)
if(MSVC)
  target_compile_options(sj_store_tests PRIVATE /W4 /utf-8)
else()
  target_compile_options(sj_store_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME store COMMAND sj_store_tests)

# Thử ghi tệp an toàn (S2): biên dịch riêng fsutil.cpp với SJ_TESTING để có móc thử lỗi.
# Bản phát hành (sj_core) không có móc này.
add_library(sj_fsx_t STATIC core/src/fsutil.cpp)
target_include_directories(sj_fsx_t PUBLIC core/include)
target_compile_definitions(sj_fsx_t PUBLIC SJ_TESTING)
add_executable(sj_fsx_tests tests/test_fsx.cpp)
target_link_libraries(sj_fsx_tests PRIVATE sj_fsx_t)
if(MSVC)
  target_compile_definitions(sj_fsx_t PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(sj_fsx_t PRIVATE /W4 /utf-8)
  target_compile_options(sj_fsx_tests PRIVATE /W4 /utf-8)
else()
  target_compile_options(sj_fsx_t PRIVATE -Wall -Wextra)
  target_compile_options(sj_fsx_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME fsx COMMAND sj_fsx_tests)

# Công cụ dòng lệnh để thử trên máy thật: in số liệu và Top 5.
add_executable(sj_probe tools/probe.cpp)
target_link_libraries(sj_probe PRIVATE sj_reader)
if(MSVC)
  target_compile_options(sj_probe PRIVATE /utf-8)
endif()

# Ứng dụng có giao diện. Bản phát hành dùng Qt 5.15 để chạy được trên Windows 7 và macOS 10.13
# (như DhammaKey); mã cũng dựng được với Qt 6. Máy không có Qt thì chỉ dựng lõi và công cụ thử.
option(SJ_QT5 "Dùng Qt 5.15 (bản phát hành)" OFF)
if(SJ_QT5)
  find_package(Qt5 5.15 QUIET COMPONENTS Widgets Network)
  set(SJ_HAVE_QT ${Qt5_FOUND})
else()
  find_package(Qt6 6.2 QUIET COMPONENTS Widgets Network)
  set(SJ_HAVE_QT ${Qt6_FOUND})
endif()
if(SJ_HAVE_QT)
  set(CMAKE_AUTOMOC ON)
  set(SJ_APP_SRC app/main.cpp app/mainwindow.cpp app/mainwindow.h app/i18n.cpp app/theme.cpp)
  if(WIN32)
    list(APPEND SJ_APP_SRC app/sampajanna.rc)
  elseif(APPLE)
    set(SJ_ICNS ${CMAKE_SOURCE_DIR}/res/logo/sampajanna.icns)
    set_source_files_properties(${SJ_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    list(APPEND SJ_APP_SRC ${SJ_ICNS})
  endif()
  add_executable(sampajanna WIN32 MACOSX_BUNDLE ${SJ_APP_SRC})
  target_link_libraries(sampajanna PRIVATE sj_reader Qt::Widgets Qt::Network)
  target_compile_definitions(sampajanna PRIVATE SJ_VERSION="${PROJECT_VERSION}")
  set_target_properties(sampajanna PROPERTIES
    OUTPUT_NAME Sampajanna
    MACOSX_BUNDLE_BUNDLE_NAME "Sampajañña"
    MACOSX_BUNDLE_GUI_IDENTIFIER org.dhammaware.sampajanna
    MACOSX_BUNDLE_ICON_FILE sampajanna.icns
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/installer/macos/Info.plist.in)
  if(MSVC)
    target_compile_options(sampajanna PRIVATE /utf-8)
  endif()
else()
  message(STATUS "Không thấy Qt: bỏ qua ứng dụng có giao diện")
endif()

# Windows: dịch vụ đọc nhiệt độ CPU qua PawnIO (chỉ cài khi người dùng chọn PawnIO).
if(WIN32)
  add_executable(sj_sensor platform/windows/sensor_service.cpp)
  target_compile_definitions(sj_sensor PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
  target_link_libraries(sj_sensor PRIVATE advapi32)
  if(MSVC)
    target_compile_options(sj_sensor PRIVATE /W4 /utf-8)
  endif()
endif()
