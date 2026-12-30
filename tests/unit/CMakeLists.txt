cmake_minimum_required(VERSION 3.10)
project(durian-ocr-tests LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
# SentencePiece 0.2.x uses std::string_view, so C++17 is required on all Qt versions.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui Widgets Test)

find_library(DURIAN_TEST_OPENCV_LIB
    NAMES opencv_world454 opencv_world452 opencv_world
    PATHS "${DURIAN_OPENCV_ROOT}/lib"
          "${DURIAN_OPENCV_ROOT}/staticlib"
          "${DURIAN_OPENCV_ROOT}/x64/vc17/staticlib"
          "${DURIAN_OPENCV_ROOT}/x64/vc16/staticlib"
          "${DURIAN_OPENCV_ROOT}/x64/vc15/staticlib"
    NO_DEFAULT_PATH)
if(NOT DURIAN_TEST_OPENCV_LIB)
    message(FATAL_ERROR "Cannot find opencv_world library under ${DURIAN_OPENCV_ROOT}")
endif()

find_library(DURIAN_TEST_NCNN_LIB
    NAMES ncnn
    PATHS "${DURIAN_NCNN_ROOT}/lib" NO_DEFAULT_PATH)
if(NOT DURIAN_TEST_NCNN_LIB)
    message(FATAL_ERROR "Cannot find ncnn library under ${DURIAN_NCNN_ROOT}/lib")
endif()

file(GLOB CLIPPER_SOURCES "${CMAKE_SOURCE_DIR}/3rdparty/clipper/*.cpp")

set(TEST_SOURCES
    test_durian_ocr.cpp
    "${CMAKE_SOURCE_DIR}/src/paddleocr-ncnn/paddleocr.cpp"
    "${CMAKE_SOURCE_DIR}/src/paddleocr-ncnn/details.cpp"
    "${CMAKE_SOURCE_DIR}/src/paddleocr-ncnn/postprocess_op.cpp"
    "${CMAKE_SOURCE_DIR}/src/paddleocr-ncnn/utility.cpp"
    "${CMAKE_SOURCE_DIR}/src/view/imageview.cpp"
    "${CMAKE_SOURCE_DIR}/src/mainwidget.cpp"
    "${CMAKE_SOURCE_DIR}/src/titlebar.cpp"
    "${CMAKE_SOURCE_DIR}/src/widgets.cpp"
    "${CMAKE_SOURCE_DIR}/src/theme.cpp"
    "${CMAKE_SOURCE_DIR}/src/icons.cpp"
    "${CMAKE_SOURCE_DIR}/src/frame.cpp"
    "${CMAKE_SOURCE_DIR}/src/loadingwidget.cpp"
    "${CMAKE_SOURCE_DIR}/src/textloadwidget.cpp"
    "${CMAKE_SOURCE_DIR}/src/resulttextview.cpp"
    "${CMAKE_SOURCE_DIR}/src/translate/translator.cpp"
    ${CLIPPER_SOURCES}
    "${CMAKE_SOURCE_DIR}/resource.qrc"
)

add_executable(durian-ocr-tests ${TEST_SOURCES})

target_include_directories(durian-ocr-tests PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/src/view"
    "${CMAKE_SOURCE_DIR}/src/paddleocr-ncnn"
    "${CMAKE_SOURCE_DIR}/3rdparty/clipper"
    "${DURIAN_OPENCV_ROOT}/include"
    "${DURIAN_OPENCV_ROOT}/include/opencv4"
    "${DURIAN_NCNN_ROOT}/include/ncnn"
    "${CMAKE_SOURCE_DIR}/3rdparty/ncnn/src"
)
target_compile_definitions(durian-ocr-tests PRIVATE
    DURIAN_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(durian-ocr-tests PRIVATE
    "${DURIAN_TEST_OPENCV_LIB}"
    "${DURIAN_TEST_NCNN_LIB}"
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Test
)

if(DURIAN_TRANSLATE_ENABLED)
    target_link_libraries(durian-ocr-tests PRIVATE ${DURIAN_CT2_TARGET} ${DURIAN_SPM_TARGET})
    if(OPENBLAS_LIBRARY)
        target_link_libraries(durian-ocr-tests PRIVATE ${OPENBLAS_LIBRARY})
    endif()
    if(WIN32)
        add_custom_command(TARGET durian-ocr-tests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:${DURIAN_CT2_TARGET}>" "$<TARGET_FILE_DIR:durian-ocr-tests>"
            COMMENT "Copying CTranslate2 DLL next to test executable")
        if(DURIAN_OB_ROOT)
            file(GLOB_RECURSE _test_ob_dlls "${DURIAN_OB_ROOT}/*.dll")
            foreach(_dll IN LISTS _test_ob_dlls)
                add_custom_command(TARGET durian-ocr-tests POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${_dll}" "$<TARGET_FILE_DIR:durian-ocr-tests>")
            endforeach()
        endif()
    endif()
endif()

if(UNIX)
    target_link_libraries(durian-ocr-tests PRIVATE pthread dl)
endif()

find_package(OpenMP)
if(OpenMP_CXX_FOUND)
    target_link_libraries(durian-ocr-tests PRIVATE OpenMP::OpenMP_CXX)
endif()

# 测试运行时从当前目录的 assets/model 与 assets/translate 加载模型
file(COPY "${CMAKE_SOURCE_DIR}/assets/model" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/assets")
if(EXISTS "${CMAKE_SOURCE_DIR}/assets/translate")
    file(COPY "${CMAKE_SOURCE_DIR}/assets/translate" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/assets")
endif()

add_test(NAME durian-ocr-unit-tests COMMAND durian-ocr-tests)
set_tests_properties(durian-ocr-unit-tests PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    TIMEOUT 180
)
