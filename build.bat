@echo off
setlocal

rem "build.bat 64" builds and starts the 64-bit kernel.
set BUILD=build-cmake
set ARCH=i686
set QEMU=qemu-system-i386
set SCRATCH=-drive format=raw,file=build-cmake\scratch.img
if "%1"=="64" (
    set BUILD=build-cmake64
    set ARCH=x86_64
    set QEMU=qemu-system-x86_64
    set SCRATCH=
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
    -DCMAKE_TOOLCHAIN_FILE=cmake/%ARCH%-elf-toolchain.cmake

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
    %SCRATCH% ^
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