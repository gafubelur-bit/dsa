@echo off
setlocal EnableDelayedExpansion

if exist "C:\MinGW64\bin\gcc.exe" set "PATH=C:\MinGW64\bin;%PATH%"

where gcc.exe >nul 2>&1
if errorlevel 1 (
    set "GCC_DIR="
    set "WINLIBS_DIR=C:\Users\Abdul Gafur\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64"
    if exist "!WINLIBS_DIR!\bin\gcc.exe" (
        if not exist "C:\MinGW64\bin\gcc.exe" mklink /J C:\MinGW64 "!WINLIBS_DIR!" >nul
        if exist "C:\MinGW64\bin\gcc.exe" set "GCC_DIR=C:\MinGW64\bin"
    )
    if defined GCC_DIR (
        set "PATH=!GCC_DIR!;%PATH%"
        echo Using WinLibs GCC from !GCC_DIR!
    ) else (
        echo Error: gcc is not installed or not on PATH.
        echo Install MinGW-w64/WinLibs, then run build.bat again.
        exit /b 1
    )
)

if not exist build mkdir build

echo Compiling Mathematical Expression Engine (C11 + GCC)...
gcc -std=c11 -Wall -Wextra -O2 -Iinclude ^
    src\main.c ^
    src\common.c ^
    src\stack.c ^
    src\tokenizer.c ^
    src\shunting_yard.c ^
    src\evaluator.c ^
    src\expr_tree.c ^
    src\json.c ^
    src\engine_api.c ^
    src\http_server.c ^
    -o build\math_engine.exe -lws2_32 -lm

if %ERRORLEVEL% NEQ 0 (
    echo Build failed!
    exit /b %ERRORLEVEL%
)

echo Build succeeded: build\math_engine.exe
echo Run: build\math_engine.exe 8080 public
