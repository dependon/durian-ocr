cmake_minimum_required(VERSION 3.10)
project(durian-ocr)

#for Qt
set(CMAKE_INCLUDE_CURRENT_DIR ON)
# SentencePiece 0.2.x uses std::string_view, so C++17 is required on all Qt versions.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(QtModule Core Gui Widgets)
if(DURIAN_ENABLE_TRANSLATIONS)
    list(APPEND QtModule LinguistTools)
endif()
if(UNIX)
    list(APPEND QtModule DBus)
endif()

if(DOTEST)
    list(APPEND QtModule Test)
    if(NOT MSVC)
        if(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "mips64")
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -fprofile-arcs -ftest-coverage")
        else()
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=undefined,address,leak -fno-omit-frame-pointer -g -fprofile-arcs -ftest-coverage -lgcov -fno-rtti")
        endif()
    endif()
endif()

find_package(Qt${QT_VERSION_MAJOR} REQUIRED ${QtModule})

include_directories(
    ${Qt${QT_VERSION_MAJOR}Core_INCLUDE_DIRS}
)
if(UNIX)
    include_directories(${Qt${QT_VERSION_MAJOR}DBus_INCLUDE_DIRS})
endif()
add_definitions(${QT_DEFINITIONS})

include(CMakePackageConfigHelpers)

#for OpenCV (opencv-mobile / opencv_world)
find_library(DURIAN_OPENCV_LIB
    NAMES opencv_world454 opencv_world452 opencv_world
    PATHS "${DURIAN_OPENCV_ROOT}/lib"
          "${DURIAN_OPENCV_ROOT}/staticlib"
          "${DURIAN_OPENCV_ROOT}/x64/vc17/staticlib"
          "${DURIAN_OPENCV_ROOT}/x64/vc16/staticlib"
          "${DURIAN_OPENCV_ROOT}/x64/vc15/staticlib"
    NO_DEFAULT_PATH)
if(NOT DURIAN_OPENCV_LIB)
    message(FATAL_ERROR "Cannot find opencv_world library under ${DURIAN_OPENCV_ROOT}. "
                        "On Windows run build_windows.bat first, or set -DDURIAN_OPENCV_ROOT / -DDURIAN_OPENCV_LIB.")
endif()
include_directories("${DURIAN_OPENCV_ROOT}/include" "${DURIAN_OPENCV_ROOT}/include/opencv4")
add_library(opencv_world STATIC IMPORTED)
set_property(TARGET opencv_world PROPERTY IMPORTED_LOCATION "${DURIAN_OPENCV_LIB}")

#for ncnn
find_library(DURIAN_NCNN_LIB
    NAMES ncnn
    PATHS "${DURIAN_NCNN_ROOT}/lib" NO_DEFAULT_PATH)
if(NOT DURIAN_NCNN_LIB)
    message(FATAL_ERROR "Cannot find ncnn library under ${DURIAN_NCNN_ROOT}/lib. "
                        "On Windows run build_windows.bat first, or set -DDURIAN_NCNN_ROOT / -DDURIAN_NCNN_LIB.")
endif()
include_directories("${DURIAN_NCNN_ROOT}/include/ncnn")
include_directories(../3rdparty/ncnn/src)
add_library(ncnn STATIC IMPORTED)
set_property(TARGET ncnn PROPERTY IMPORTED_LOCATION "${DURIAN_NCNN_LIB}")

#for clipper
include_directories(../3rdparty/clipper)
aux_source_directory(../3rdparty/clipper allSource)

#for OpenMP
find_package(OpenMP)
if(OpenMP_CXX_FOUND)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${OpenMP_CXX_FLAGS}")
endif()

#for project files
include_directories(.)
include_directories(view)
include_directories(service)
include_directories(paddleocr-ncnn)

aux_source_directory(. allSource)
aux_source_directory(./view allSource)
aux_source_directory(./service allSource)
aux_source_directory(./paddleocr-ncnn allSource)
if(DURIAN_TRANSLATE_ENABLED)
    aux_source_directory(./translate allSource)
endif()

# Windows 没有 D-Bus，排除 D-Bus 适配层与代理
if(WIN32)
    list(FILTER allSource EXCLUDE REGEX "service/(dbusocr_adaptor|ocrinterface)\\.cpp")
endif()

#translation
file(GLOB TargetTsFiles LIST_DIRECTORIES false ../translations/${PROJECT_NAME}*.ts)
set_directory_properties(PROPERTIES CLEAN_NO_CUSTOM 1)
if(DURIAN_ENABLE_TRANSLATIONS)
    if (UNIX AND NOT (${CMAKE_BUILD_TYPE} MATCHES "Debug"))
        if(QT_VERSION_MAJOR GREATER_EQUAL 6)
            qt6_create_translation(LangSrcs ${allSource} ${TargetTsFiles} OPTIONS)
        else()
            qt5_create_translation(LangSrcs ${allSource} ${TargetTsFiles} OPTIONS)
        endif()
    endif()
    if(QT_VERSION_MAJOR GREATER_EQUAL 6)
        qt6_add_translation(${TargetTsFiles})
    else()
        qt5_add_translation(${TargetTsFiles})
    endif()
    set_source_files_properties(${qmfiles} PROPERTIES OUTPUT_LOCATION "translations")
endif()

# Windows 下把可执行文件与模型放在同一输出目录，双击运行即可找到模型
if(WIN32)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} "${CMAKE_BINARY_DIR}/bin")
    endforeach()
endif()

# 复制模型文件到编译目录
file(COPY "${CMAKE_SOURCE_DIR}/assets/model" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/assets")
if(WIN32)
    file(COPY "${CMAKE_SOURCE_DIR}/assets/model" DESTINATION "${CMAKE_BINARY_DIR}/bin/assets")
endif()
if(EXISTS "${CMAKE_SOURCE_DIR}/assets/translate")
    file(COPY "${CMAKE_SOURCE_DIR}/assets/translate" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/assets")
    if(WIN32)
        file(COPY "${CMAKE_SOURCE_DIR}/assets/translate" DESTINATION "${CMAKE_BINARY_DIR}/bin/assets")
    endif()
endif()

#QRC file
set(AllQRC ../resource.qrc)

add_executable(${PROJECT_NAME} ${allSource} ${LangSrcs} ${AllQRC})

#for test
if(DOTEST AND UNIX)
    SET(PROJECT_NAME_TEST ${PROJECT_NAME}_test)

    include_directories(./../tests/)
    include_directories(./../3rdparty/stub_linux/)

    aux_source_directory(./../tests/ allTestSource)
    aux_source_directory(./view allTestSource)
    aux_source_directory(./service allTestSource)
    aux_source_directory(./paddleocr-ncnn allTestSource)
    aux_source_directory(../3rdparty/clipper allTestSource)

    FILE(GLOB allTestSource1
        "./frame.cpp"
        "./loadingwidget.cpp"
        "./ocrapplication.cpp"
        "./mainwidget.cpp"
        "./mainwindow.cpp"
        "./resulttextview.cpp"
        "./textloadwidget.cpp"
        "./controlwidget.cpp"
        )

    add_executable(${PROJECT_NAME_TEST} ${allHeaders} ${allTestSource} ${allTestSource1} ${AllQRC})
    target_link_libraries(${PROJECT_NAME_TEST} gmock gtest pthread)

    add_test(${PROJECT_NAME_TEST} COMMAND ${PROJECT_NAME_TEST})

#------------------------------ 创建'make test'指令---------------------------------------
    add_custom_target(test
        COMMAND mkdir -p coverageResult
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_custom_command(TARGET test
        COMMAND echo " =================== CREAT LCOV REPROT BEGIN ==================== "

        COMMAND lcov --directory ./CMakeFiles/${PROJECT_NAME_TEST}.dir --zerocounters
        COMMAND lcov --directory ./CMakeFiles/${PROJECT_NAME}.dir --zerocounters
        COMMAND ./${PROJECT_NAME}/${PROJECT_NAME_TEST}

        COMMAND lcov --directory . --capture --output-file ./coverageResult/${PROJECT_NAME}_Coverage.info

        COMMAND echo " =================== do filter begin ==================== "
        COMMAND lcov --remove ./coverageResult/${PROJECT_NAME}_Coverage.info
        '*/${PROJECT_NAME_TEST}_autogen/*' '*/${PROJECT_NAME}_autogen/*' '*/usr/include/*' '*/tests/*' '*/googletest/*'
        -o ./coverageResult/${PROJECT_NAME}_Coverage.info
        COMMAND echo " =================== do filter end ==================== "

        COMMAND genhtml -o ./coverageResult/report ./coverageResult/${PROJECT_NAME}_Coverage.info
        COMMAND echo " =================== CREAT LCOV REPROT END ==================== "

        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    )
    add_dependencies(test ${PROJECT_NAME_TEST})
endif()

#for dtk
if(UNIX)
    find_package(PkgConfig REQUIRED)
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE
    opencv_world
    ncnn
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
)
if(DURIAN_TRANSLATE_ENABLED)
    target_link_libraries(${PROJECT_NAME} PRIVATE ${DURIAN_CT2_TARGET} ${DURIAN_SPM_TARGET})
    if(OPENBLAS_LIBRARY)
        target_link_libraries(${PROJECT_NAME} PRIVATE ${OPENBLAS_LIBRARY})
    endif()
    if(WIN32)
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:${DURIAN_CT2_TARGET}>"
                "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
            COMMENT "Copying CTranslate2 DLL next to durian-ocr.exe")
        if(WIN32)
            set(_ob_search_roots "${DURIAN_OB_ROOT}")
            if(DEFINED ENV{DURIAN_OPENBLAS_ROOT})
                list(APPEND _ob_search_roots "$ENV{DURIAN_OPENBLAS_ROOT}")
            endif()
            foreach(_ob_root IN LISTS _ob_search_roots)
                if(_ob_root)
                    file(GLOB_RECURSE _ob_dlls "${_ob_root}/libopenblas.dll")
                    foreach(_ob_dll IN LISTS _ob_dlls)
                        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                                "${_ob_dll}" "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
                            COMMENT "Copying OpenBLAS DLL next to durian-ocr.exe")
                        break()
                    endforeach()
                endif()
            endforeach()
        endif()
    endif()
endif()
if(UNIX)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        Qt${QT_VERSION_MAJOR}::DBus
        pthread dl
    )
endif()
if(OpenMP_CXX_FOUND)
    target_link_libraries(${PROJECT_NAME} PRIVATE OpenMP::OpenMP_CXX)
endif()

if(DOTEST AND UNIX)
    target_link_libraries(${PROJECT_NAME_TEST} PRIVATE
        opencv_world ncnn
        Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Gui Qt${QT_VERSION_MAJOR}::Widgets
        ${dtk_lib_LIBRARIES} pthread dl
    )
    if(OpenMP_CXX_FOUND)
        target_link_libraries(${PROJECT_NAME_TEST} PRIVATE OpenMP::OpenMP_CXX)
    endif()
endif()

# install
if(WIN32)
    set(PREFIX ".")
    set(TranslationDir share/${PROJECT_NAME}/translations)
    set(ModelDir share/${PROJECT_NAME})
else()
    set(PREFIX /usr)
    set(TranslationDir ${PREFIX}/share/${PROJECT_NAME}/translations)
    set(DesktopDir ${PREFIX}/share/applications/)
    set(AppIconDir ${PREFIX}/share/icons/hicolor/scalable/apps)
    set(DBusServiceDir ${PREFIX}/share/dbus-1/services)
    set(ModelDir ${PREFIX}/share/${PROJECT_NAME})
endif()

install(TARGETS ${PROJECT_NAME}
        EXPORT ${PROJECT_NAME}Targets
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib
        RUNTIME DESTINATION bin)

if(DURIAN_TRANSLATE_ENABLED AND NOT DURIAN_CT2_ROOT)
    install(TARGETS ${DURIAN_CT2_TARGET}
            LIBRARY DESTINATION lib
            ARCHIVE DESTINATION lib
            RUNTIME DESTINATION bin)
endif()

if(LangSrcs)
    install(FILES ${LangSrcs} DESTINATION ${TranslationDir})
endif()
if(UNIX)
    install(FILES ../durian-ocr.desktop DESTINATION ${DesktopDir})
    install(FILES ../assets/durian-ocr.svg DESTINATION ${AppIconDir})
    install(FILES ../com.durian.Ocr.service DESTINATION ${DBusServiceDir})
endif()
install(DIRECTORY ../assets/model DESTINATION ${ModelDir})
if(EXISTS ../assets/translate)
    install(DIRECTORY ../assets/translate DESTINATION ${ModelDir})
endif()
