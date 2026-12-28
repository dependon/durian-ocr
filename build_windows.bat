@echo off
chcp 65001 >nul
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"

REM ============================================================
REM Windows (MSVC + Qt6) one-click build for durian-ocr
REM Optional: set QT_DIR to your Qt MSVC 64-bit directory,
REM           e.g. C:\Qt\6.8.3\msvc2022_64
REM ============================================================

if not defined QT_DIR (
    if defined QT_ROOT_DIR set "QT_DIR=%QT_ROOT_DIR%"
)
if not defined QT_DIR (
    if exist "C:\Qt\6.8.3\msvc2022_64" (
        set "QT_DIR=C:\Qt\6.8.3\msvc2022_64"
    ) else (
        for /d %%D in ("C:\Qt\6.*\msvc*_64") do set "QT_DIR=%%~fD"
    )
)
if not defined QT_DIR (
    echo [ERROR] Qt 6 MSVC 64-bit not found. Please set QT_DIR, e.g.:
    echo         set QT_DIR=C:\Qt\6.8.3\msvc2022_64
    exit /b 1
)
echo Using Qt: %QT_DIR%

if exist "C:\Qt\Tools\CMake_64\bin\cmake.exe" (
    set "CMAKE=C:\Qt\Tools\CMake_64\bin\cmake.exe"
) else (
    set "CMAKE=cmake.exe"
)
echo Using CMake: %CMAKE%

set "GENERATOR=Visual Studio 17 2022"
where cl.exe >nul 2>nul
if errorlevel 1 (
    echo CMake will locate Visual Studio 2022 automatically.
)

REM ---------- 1. Build ncnn ----------
if not exist "3rdparty\ncnn\build_win\install\lib\ncnn.lib" (
    echo [1/4] Building ncnn...
    "%CMAKE%" -S 3rdparty\ncnn -B 3rdparty\ncnn\build_win -G "%GENERATOR%" -A x64 ^
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ^
        -DCMAKE_INSTALL_PREFIX="%~dp03rdparty\ncnn\build_win\install" ^
        -DNCNN_BUILD_TESTS=OFF -DNCNN_BUILD_BENCHMARK=OFF -DNCNN_BUILD_TOOLS=OFF ^
        -DNCNN_BUILD_EXAMPLES=OFF -DNCNN_VULKAN=OFF -DNCNN_C_API=OFF
    if errorlevel 1 exit /b 1
    "%CMAKE%" --build 3rdparty\ncnn\build_win --config Release --target install -j 8
    if errorlevel 1 exit /b 1
) else (
    echo [1/4] ncnn already built.
)

REM ---------- 2. Build opencv_world (opencv-mobile) ----------
if not exist "3rdparty\opencv-4.5.4\build_win\install\staticlib\opencv_world454.lib" if not exist "3rdparty\opencv-4.5.4\build_win\install\x64\vc17\staticlib\opencv_world454.lib" if not exist "3rdparty\opencv-4.5.4\build_win\install\x64\vc16\staticlib\opencv_world454.lib" (
    echo [2/4] Building opencv_world...
    set "OPTS="
    for /f "usebackq delims=" %%L in ("3rdparty\opencv-mobile\opencv4_cmake_options.txt") do (
        set "OPTS=!OPTS! %%L"
    )
    "%CMAKE%" -S 3rdparty\opencv-4.5.4 -B 3rdparty\opencv-4.5.4\build_win -G "%GENERATOR%" -A x64 ^
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ^
        -DCMAKE_INSTALL_PREFIX="%~dp03rdparty\opencv-4.5.4\build_win\install" ^
        -DBUILD_opencv_world=ON !OPTS!
    if errorlevel 1 exit /b 1
    "%CMAKE%" --build 3rdparty\opencv-4.5.4\build_win --config Release --target install -j 8
    if errorlevel 1 exit /b 1
) else (
    echo [2/4] opencv_world already built.
)

REM ---------- 3. Build durian-ocr ----------
echo [3/4] Building durian-ocr...
"%CMAKE%" -S . -B build_win -G "%GENERATOR%" -A x64 ^
    -DCMAKE_PREFIX_PATH="%QT_DIR%" ^
    -DCMAKE_INSTALL_PREFIX="%~dp0install_win"
if errorlevel 1 exit /b 1
"%CMAKE%" --build build_win --config Release -j 8
if errorlevel 1 exit /b 1

REM ---------- 4. Deploy Qt runtime ----------
echo [4/4] Deploying Qt runtime libraries...
if exist "%QT_DIR%\bin\windeployqt.exe" (
    "%QT_DIR%\bin\windeployqt.exe" --no-translations --no-system-d3d-compiler --no-opengl-sw ^
        "build_win\bin\durian-ocr.exe"
)

echo.
echo Build finished: build_win\bin\durian-ocr.exe
echo Models:         build_win\bin\assets\model
echo.
echo Run:  build_win\bin\durian-ocr.exe         ^(open control panel^)
echo    or build_win\bin\durian-ocr.exe image.png ^(recognize one image^)
endlocal
