@echo off
REM build.bat - Build the Glass UI Demo
REM Requires MinGW-w64 (gcc) or MSVC (cl) in PATH

echo === Glass UI Demo Build Script ===
echo.

where gcc >nul 2>&1
if %ERRORLEVEL% EQU 0 (
    echo [MinGW] Building with GCC...
    gcc -o demo.exe demo.c glass_ui.c -lgdi32 -ldwmapi -lcomctl32 -O2 -Wall -mwindows -municode
    if %ERRORLEVEL% EQU 0 (
        echo [OK] demo.exe built successfully.
    ) else (
        echo [FAIL] Build failed.
    )
    goto :end
)

where cl >nul 2>&1
if %ERRORLEVEL% EQU 0 (
    echo [MSVC] Building with CL...
    cl /nologo /O2 /W3 demo.c glass_ui.c /Fe:demo.exe /link user32.lib gdi32.lib dwmapi.lib comctl32.lib
    if %ERRORLEVEL% EQU 0 (
        echo [OK] demo.exe built successfully.
    ) else (
        echo [FAIL] Build failed.
    )
    goto :end
)

echo [ERROR] No compiler found (gcc or cl). Please install MinGW-w64 or Visual Studio.
echo.
echo Manual build commands:
echo   MinGW:  gcc -o demo.exe demo.c glass_ui.c -lgdi32 -ldwmapi -lcomctl32 -mwindows -municode
echo   MSVC:   cl demo.c glass_ui.c /Fe:demo.exe /link user32.lib gdi32.lib dwmapi.lib comctl32.lib

:end
echo.
pause
