@echo off
setlocal

set "PLATFORM=Desktop"
if /i "%1"=="wii" set "PLATFORM=Wii"
if /i "%1"=="3ds" set "PLATFORM=3DS"

echo Target Platform: %PLATFORM%

if "%PLATFORM%"=="Wii" (
    cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE="C:/devkitPro/cmake/Wii.cmake" -DENGINE_PLATFORM=Wii
) else if "%PLATFORM%"=="3DS" (
    cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE="C:/devkitPro/cmake/3DS.cmake" -DENGINE_PLATFORM=3DS
) else (
    cmake -B build -G Ninja -DENGINE_PLATFORM=Desktop
)

if errorlevel 1 (
    echo [Error] CMake configuration failed!
    exit /b 1
)

cmake --build build --target dist
if errorlevel 1 (
    echo [Error] Build failed!
    exit /b 1
)

echo [Success] Build complete! Distribution bundle available in dist\%PLATFORM%
endlocal
