cmake_minimum_required(VERSION 3.10)
project(durian-ocr LANGUAGES C CXX)

# 自动使用本机可用的 Qt6 或 Qt5（可通过 -DQT_DEFAULT_MAJOR_VERSION=5/6 强制指定）
if(DEFINED QT_DEFAULT_MAJOR_VERSION AND NOT "${QT_DEFAULT_MAJOR_VERSION}" STREQUAL "")
    set(QT_VERSION_MAJOR ${QT_DEFAULT_MAJOR_VERSION})
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core)
else()
    find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core)
endif()
message(STATUS "durian-ocr: building with Qt ${QT_VERSION_MAJOR} (${Qt${QT_VERSION_MAJOR}Core_VERSION})")

option(DOTEST "option for test" OFF)
option(DURIAN_ENABLE_TRANSLATIONS "Generate Qt translations at build time" ON)

if(DOTEST)
    add_definitions(-DIN_TEST)
endif()

# 第三方库路径。Windows 下用 build_windows.bat / build_3rdparty_windows.ps1 预先编译到 3rdparty/*/build_win/install
if(WIN32)
    set(DURIAN_NCNN_ROOT "${CMAKE_CURRENT_LIST_DIR}/3rdparty/ncnn/build_win/install" CACHE PATH "ncnn install prefix")
    set(DURIAN_OPENCV_ROOT "${CMAKE_CURRENT_LIST_DIR}/3rdparty/opencv-4.5.4/build_win/install" CACHE PATH "opencv install prefix")
    option(DURIAN_BUILD_3RDPARTY "Build bundled 3rdparty on this platform" OFF)
else()
    set(DURIAN_NCNN_ROOT "${CMAKE_CURRENT_LIST_DIR}/3rdparty/ncnn/build/install" CACHE PATH "ncnn install prefix")
    set(DURIAN_OPENCV_ROOT "${CMAKE_CURRENT_LIST_DIR}/3rdparty/opencv-4.5.4/build/install" CACHE PATH "opencv install prefix")
    option(DURIAN_BUILD_3RDPARTY "Build bundled 3rdparty on this platform" ON)
endif()

if(UNIX AND DURIAN_BUILD_3RDPARTY)
    execute_process(COMMAND sh ${CMAKE_CURRENT_LIST_DIR}/build3rdparty.sh WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR})
endif()

# 离线翻译依赖（ONNX Runtime + SentencePiece）
include(${CMAKE_CURRENT_LIST_DIR}/cmake/DurianTranslate.cmake)

#durian-ocr
add_subdirectory(src)

# 跨平台单元测试（Qt Test）
option(DURIAN_BUILD_TESTS "Build cross-platform Qt unit tests" ON)
if(DURIAN_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/unit)
endif()
