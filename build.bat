@echo off
setlocal

rem One os.bin holds both kernels. "build.bat" starts it on a 64-bit
rem processor (64-bit kernel), "build.bat 32" on a 32-bit one.
set BUILD=build-cmake
set QEMU=qemu-system-x86_64
set SCRATCH=%BUILD%\scratch.img
if "%1"=="32" (
    set QEMU=qemu-system-i386
    set SCRATCH=%BUILD%\i386\scratch.img
)

echo Building MyOS...
echo.

if exist %BUILD% (
    echo Cleaning previous CMake build...
    rmdir /s /q %BUILD%
    if errorlevel 1 goto failed
)

echo.
echo Configuring CMake...
echo.

cmake ^
    -S . ^
    -B %BUILD% ^
    -G Ninja ^
    -DCMAKE_TOOLCHAIN_FILE=cmake/x86_64-elf-toolchain.cmake

if errorlevel 1 goto failed

echo.
echo Building MyOS...
echo.

cmake --build %BUILD%
if errorlevel 1 goto failed

echo.
echo ========================================
echo Build successful.
echo ========================================
echo.
echo Starting QEMU...
echo.

%QEMU% ^
    -drive format=raw,file=%BUILD%\os.bin ^
    -drive format=raw,file=%SCRATCH% ^
    -serial stdio ^
    -rtc base=localtime ^
    -d int,cpu_reset,guest_errors,in_asm ^
    -D qemu-cmake.log ^
    -no-shutdown

goto end


:failed
echo.
echo ========================================
echo Build failed.
echo ========================================
echo.

pause
exit /b 1


:end
endlocal