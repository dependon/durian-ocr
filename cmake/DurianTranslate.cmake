# Offline translation dependencies: CTranslate2 + SentencePiece.
# Disable with -DDURIAN_ENABLE_TRANSLATE=OFF.
# Point at a prebuilt CTranslate2 with -DDURIAN_CT2_ROOT=<dir> to skip building it.

option(DURIAN_ENABLE_TRANSLATE "Build offline neural translation support" ON)
if(NOT DURIAN_ENABLE_TRANSLATE)
    return()
endif()

set(DURIAN_TRANSLATE_ENABLED TRUE)
add_definitions(-DDURIAN_ENABLE_TRANSLATE)

set(DURIAN_DEPS_CACHE "${CMAKE_BINARY_DIR}/_deps")
set(DURIAN_GH_PROXY "" CACHE STRING "Optional GitHub proxy prefix, e.g. https://ghproxy.net/")
if(DEFINED ENV{DURIAN_OPENBLAS_ROOT} AND NOT DEFINED DURIAN_OPENBLAS_ROOT)
    set(DURIAN_OPENBLAS_ROOT "$ENV{DURIAN_OPENBLAS_ROOT}")
endif()
if(DEFINED DURIAN_OPENBLAS_ROOT)
    find_library(DURIAN_DETECTED_OPENBLAS
        NAMES libopenblas.dll.a libopenblas openblas libopenblas64_
        PATHS "${DURIAN_OPENBLAS_ROOT}/lib" "${DURIAN_OPENBLAS_ROOT}" NO_DEFAULT_PATH)
    if(DURIAN_DETECTED_OPENBLAS)
        set(OPENBLAS_INCLUDE_DIR "${DURIAN_OPENBLAS_ROOT}/include" CACHE PATH "" FORCE)
        set(OPENBLAS_LIBRARY "${DURIAN_DETECTED_OPENBLAS}" CACHE FILEPATH "" FORCE)
        message(STATUS "durian-ocr: OpenBLAS = ${DURIAN_DETECTED_OPENBLAS}")
    endif()
endif()

function(durian_download_archive URL DEST NAME STRIP)
    if(NOT EXISTS "${DEST}")
        file(MAKE_DIRECTORY "${DEST}")
    endif()
    set(ARCHIVE "${DURIAN_DEPS_CACHE}/${NAME}.tar.gz")
    if(NOT EXISTS "${ARCHIVE}")
        set(DL_OK FALSE)
        foreach(_attempt IN ITEMS 1 2 3)
            message(STATUS "Downloading ${NAME} (attempt ${_attempt}) ...")
            file(DOWNLOAD "${URL}" "${ARCHIVE}" STATUS DL_STATUS)
            list(GET DL_STATUS 0 DL_CODE)
            if(DL_CODE EQUAL 0)
                execute_process(COMMAND "${CMAKE_COMMAND}" -E tar tzf "${ARCHIVE}"
                    OUTPUT_QUIET ERROR_QUIET RESULT_VARIABLE TAR_CHECK)
                if(TAR_CHECK EQUAL 0)
                    set(DL_OK TRUE)
                    break()
                endif()
            endif()
            file(REMOVE "${ARCHIVE}")
        endforeach()
        if(NOT DL_OK)
            message(FATAL_ERROR "Failed to download ${NAME}: ${DL_STATUS}")
        endif()
    endif()
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E tar xzf "${ARCHIVE}"
        WORKING_DIRECTORY "${DEST}"
        RESULT_VARIABLE EXTRACT_RES)
    if(NOT EXTRACT_RES EQUAL 0)
        message(FATAL_ERROR "Failed to extract ${NAME}")
    endif()
    if(STRIP)
        file(GLOB _children "${DEST}/*")
        foreach(_child IN LISTS _children)
            if(IS_DIRECTORY "${_child}")
                file(GLOB _inner "${_child}/*")
                file(COPY ${_inner} DESTINATION "${DEST}")
                file(REMOVE_RECURSE "${_child}")
                break()
            endif()
        endforeach()
    endif()
endfunction()

# ---------- SentencePiece ----------
find_path(DURIAN_SPM_INCLUDE_DIR sentencepiece_processor.h)
find_library(DURIAN_SPM_LIB NAMES sentencepiece)
if(DURIAN_SPM_INCLUDE_DIR AND DURIAN_SPM_LIB)
    add_library(durian_spm SHARED IMPORTED)
    set_target_properties(durian_spm PROPERTIES
        IMPORTED_LOCATION "${DURIAN_SPM_LIB}"
        INTERFACE_INCLUDE_DIRECTORIES "${DURIAN_SPM_INCLUDE_DIR}")
    set(DURIAN_SPM_TARGET durian_spm)
    message(STATUS "durian-ocr: SentencePiece = ${DURIAN_SPM_LIB}")
else()
    set(DURIAN_SPM_SRC "${DURIAN_DEPS_CACHE}/sentencepiece-0.2.0")
    if(NOT EXISTS "${DURIAN_SPM_SRC}/src/sentencepiece_processor.h")
        durian_download_archive(
            "${DURIAN_GH_PROXY}https://github.com/google/sentencepiece/archive/refs/tags/v0.2.0.tar.gz"
            "${DURIAN_SPM_SRC}" "sentencepiece-0.2.0" TRUE)
    endif()
    set(SPM_BUILD_TEST OFF CACHE BOOL "" FORCE)
    set(SPM_ENABLE_SHARED OFF CACHE BOOL "" FORCE)
    set(SPM_ENABLE_TCMALLOC OFF CACHE BOOL "" FORCE)
    set(SPM_ENABLE_NFKC_COMPILE OFF CACHE BOOL "" FORCE)
    set(SPM_ENABLE_TENSORFLOW OFF CACHE BOOL "" FORCE)
    add_subdirectory("${DURIAN_SPM_SRC}" "${DURIAN_DEPS_CACHE}/sp_build" EXCLUDE_FROM_ALL)
    # Upstream target does not reliably export its generated headers directory.
    target_include_directories(sentencepiece-static PUBLIC
        "${DURIAN_SPM_SRC}"
        "${DURIAN_SPM_SRC}/src")
    set(DURIAN_SPM_TARGET sentencepiece-static)
endif()

# ---------- OpenBLAS (required for CTranslate2 CPU SGEMM) ----------
# Prefer a system OpenBLAS; otherwise download/build a local copy so CI needs
# no extra OS packages.
find_path(DURIAN_SYS_OB_INCLUDE cblas.h
    HINTS /usr/include/openblas /usr/local/include/openblas)
find_library(DURIAN_SYS_OB_LIB NAMES openblas libopenblas libopenblas.dll.a libopenblas64_
    HINTS /usr/lib64 /usr/lib /usr/local/lib64 /usr/local/lib)
option(DURIAN_FORCE_BUILD_OPENBLAS "Build OpenBLAS locally even if a system one exists" OFF)
if(NOT DURIAN_FORCE_BUILD_OPENBLAS AND DURIAN_SYS_OB_INCLUDE AND DURIAN_SYS_OB_LIB)
    set(OPENBLAS_INCLUDE_DIR "${DURIAN_SYS_OB_INCLUDE}" CACHE PATH "" FORCE)
    set(OPENBLAS_LIBRARY "${DURIAN_SYS_OB_LIB}" CACHE FILEPATH "" FORCE)
    message(STATUS "durian-ocr: using system OpenBLAS = ${DURIAN_SYS_OB_LIB}")
else()
    set(DURIAN_OB_VERSION "0.3.34")
    set(DURIAN_OB_ROOT "${DURIAN_DEPS_CACHE}/openblas-${DURIAN_OB_VERSION}")
    if(WIN32)
        if(NOT EXISTS "${DURIAN_OB_ROOT}/include/cblas.h")
            durian_download_archive(
                "${DURIAN_GH_PROXY}https://github.com/OpenMathLib/OpenBLAS/releases/download/v${DURIAN_OB_VERSION}/OpenBLAS-${DURIAN_OB_VERSION}-x64.zip"
                "${DURIAN_OB_ROOT}" "openblas_win_${DURIAN_OB_VERSION}" FALSE)
        endif()
        file(GLOB_RECURSE _ob_h "${DURIAN_OB_ROOT}/cblas.h")
        file(GLOB_RECURSE _ob_lib "${DURIAN_OB_ROOT}/*openblas*.dll.a" "${DURIAN_OB_ROOT}/*openblas*.lib")
        if(_ob_h AND _ob_lib)
            list(GET _ob_h 0 _ob_h_first)
            list(GET _ob_lib 0 _ob_lib_first)
            get_filename_component(OPENBLAS_INCLUDE_DIR "${_ob_h_first}" DIRECTORY)
            set(OPENBLAS_LIBRARY "${_ob_lib_first}" CACHE FILEPATH "" FORCE)
            message(STATUS "durian-ocr: local Windows OpenBLAS = ${OPENBLAS_LIBRARY}")
        endif()
    else()
        set(DURIAN_OB_STATIC "${DURIAN_OB_ROOT}/libopenblas.a")
        if(NOT EXISTS "${DURIAN_OB_STATIC}")
            if(NOT EXISTS "${DURIAN_OB_ROOT}/Makefile")
                durian_download_archive(
                    "${DURIAN_GH_PROXY}https://github.com/OpenMathLib/OpenBLAS/releases/download/v${DURIAN_OB_VERSION}/OpenBLAS-${DURIAN_OB_VERSION}.tar.gz"
                    "${DURIAN_OB_ROOT}" "openblas_src_${DURIAN_OB_VERSION}" TRUE)
            endif()
            message(STATUS "Building local OpenBLAS (this takes a few minutes) ...")
            execute_process(
                COMMAND make -j2 NO_FORTRAN=1 USE_THREAD=0 NO_SHARED=1 STATIC=1 CFLAGS="-O2 -fPIC"
                WORKING_DIRECTORY "${DURIAN_OB_ROOT}"
                RESULT_VARIABLE OB_BUILD_RES)
            if(NOT OB_BUILD_RES EQUAL 0)
                message(FATAL_ERROR "Failed to build local OpenBLAS")
            endif()
        endif()
        set(OPENBLAS_INCLUDE_DIR "${DURIAN_OB_ROOT}" CACHE PATH "" FORCE)
        set(OPENBLAS_LIBRARY "${DURIAN_OB_STATIC}" CACHE FILEPATH "" FORCE)
        message(STATUS "durian-ocr: local OpenBLAS = ${OPENBLAS_LIBRARY}")
    endif()
endif()

# ---------- CTranslate2 ----------
if(DEFINED DURIAN_CT2_ROOT AND EXISTS "${DURIAN_CT2_ROOT}/include/ctranslate2/translator.h")
    find_library(DURIAN_CT2_LIB
        NAMES ctranslate2
        PATHS "${DURIAN_CT2_ROOT}/lib" "${DURIAN_CT2_ROOT}/build" NO_DEFAULT_PATH)
    if(NOT DURIAN_CT2_LIB)
        message(FATAL_ERROR "Cannot find CTranslate2 library under ${DURIAN_CT2_ROOT}")
    endif()
    add_library(durian_ct2 SHARED IMPORTED)
    set_target_properties(durian_ct2 PROPERTIES
        IMPORTED_LOCATION "${DURIAN_CT2_LIB}"
        INTERFACE_INCLUDE_DIRECTORIES "${DURIAN_CT2_ROOT}/include")
    if(WIN32)
        get_filename_component(DURIAN_CT2_DLL "${DURIAN_CT2_LIB}" DIRECTORY)
        set_target_properties(durian_ct2 PROPERTIES IMPORTED_IMPLIB "${DURIAN_CT2_LIB}")
    endif()
    message(STATUS "durian-ocr: CTranslate2 = ${DURIAN_CT2_LIB}")
else()
    set(DURIAN_CT2_SRC "${DURIAN_DEPS_CACHE}/CTranslate2-4.9.5")
    if(NOT EXISTS "${DURIAN_CT2_SRC}/include/ctranslate2/translator.h")
        durian_download_archive(
            "${DURIAN_GH_PROXY}https://github.com/OpenNMT/CTranslate2/archive/refs/tags/v4.9.5.tar.gz"
            "${DURIAN_DEPS_CACHE}" "CTranslate2-4.9.5" FALSE)
        # CPU-only build needs these three submodules (avoid cloning CUDA/CLI deps).
        durian_download_archive(
            "${DURIAN_GH_PROXY}https://github.com/google/cpu_features/archive/8a494eb1e158ec2050e5f699a504fbc9b896a43b.tar.gz"
            "${DURIAN_CT2_SRC}/third_party/cpu_features" "ct2_cpu_features" TRUE)
        durian_download_archive(
            "${DURIAN_GH_PROXY}https://github.com/google/ruy/archive/922de128296c181e812eba5a1038898e04b51253.tar.gz"
            "${DURIAN_CT2_SRC}/third_party/ruy" "ct2_ruy" TRUE)
        durian_download_archive(
            "${DURIAN_GH_PROXY}https://github.com/gabime/spdlog/archive/27cb4c76708608465c413f6d0e6b8d99a4d84302.tar.gz"
            "${DURIAN_CT2_SRC}/third_party/spdlog" "ct2_spdlog" TRUE)
    endif()
    set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_CLI OFF CACHE BOOL "" FORCE)
    set(WITH_CUDA OFF CACHE BOOL "" FORCE)
    set(WITH_MKL OFF CACHE BOOL "" FORCE)
    set(WITH_OPENBLAS ON CACHE BOOL "" FORCE)
    set(WITH_DNNL OFF CACHE BOOL "" FORCE)
    # All platforms use native OpenMP runtime (MSVC /openmp, GCC libgomp)
    set(OPENMP_RUNTIME "COMP" CACHE STRING "" FORCE)
    add_subdirectory("${DURIAN_CT2_SRC}" "${DURIAN_DEPS_CACHE}/ct2_build" EXCLUDE_FROM_ALL)
    set(DURIAN_CT2_TARGET ctranslate2)
endif()

if(NOT DEFINED DURIAN_CT2_TARGET)
    set(DURIAN_CT2_TARGET durian_ct2)
endif()
