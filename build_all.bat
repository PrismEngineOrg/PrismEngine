@echo off
setlocal enabledelayedexpansion

set "ROOT_DIR=%~dp0"
if "%ROOT_DIR:~-1%"=="\" set "ROOT_DIR=%ROOT_DIR:~0,-1%"

set "WIN_CMAKE=cmake"
if exist "C:\Users\OmgRod\scoop\shims\cmake.exe" set "WIN_CMAKE=C:\Users\OmgRod\scoop\shims\cmake.exe"

set "MSYS_BASH=C:\devkitPro\msys2\usr\bin\bash.exe"

echo ========================================
echo [1/3] Building Desktop...
echo ========================================
"%WIN_CMAKE%" -B "%ROOT_DIR%\build_desktop" -G Ninja -DENGINE_PLATFORM=Desktop
if errorlevel 1 (
    echo [Error] Desktop CMake configuration failed!
    exit /b 1
)
"%WIN_CMAKE%" --build "%ROOT_DIR%\build_desktop" --target dist
if errorlevel 1 (
    echo [Error] Desktop build failed!
    exit /b 1
)

if not exist "%MSYS_BASH%" (
    echo [Error] devkitPro MSYS2 bash not found at %MSYS_BASH%
    exit /b 1
)

cd /d "%ROOT_DIR%"

echo ========================================
echo [2/3] Building Wii...
echo ========================================
"%MSYS_BASH%" -c "export DEVKITPRO=/opt/devkitpro DEVKITPPC=/opt/devkitpro/devkitPPC PATH=/opt/devkitpro/devkitPPC/bin:/opt/devkitpro/tools/bin:/usr/bin:\$PATH && cmake -B build_wii -G 'Unix Makefiles' -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Wii.cmake -DENGINE_PLATFORM=Wii && cmake --build build_wii --target dist"
if errorlevel 1 (
    echo [Error] Wii build failed!
    exit /b 1
)

echo ========================================
echo [3/3] Building 3DS...
echo ========================================
"%MSYS_BASH%" -c "export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM PATH=/opt/devkitpro/devkitARM/bin:/opt/devkitpro/tools/bin:/usr/bin:\$PATH && cmake -B build_3ds -G 'Unix Makefiles' -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/3DS.cmake -DENGINE_PLATFORM=3DS && cmake --build build_3ds"
if errorlevel 1 (
    echo [Error] 3DS build failed!
    exit /b 1
)

echo ========================================
echo [Success] All platforms built into dist\
echo ========================================
endlocal
