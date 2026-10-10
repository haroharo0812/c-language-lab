@echo off
rem ================================================================
rem  C Language Lab - build script (MSVC / Visual Studio 2022 or later)
rem    build.bat         build app + tests (release) and run tests
rem    build.bat debug   debug build (/Od /Zi /fsanitize=address)
rem  Output: bin\CLangLab.exe (form app), bin\CLangLabTests.exe (tests)
rem ================================================================
setlocal
cd /d "%~dp0"

where cl >nul 2>&1
if not errorlevel 1 goto :have_cl
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :no_vs
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto :no_vs
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
:have_cl

set "CFLAGS=/nologo /std:clatest /experimental:c11atomics /utf-8 /W4 /permissive- /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS"
if /i "%~1"=="debug" (
    set "CFLAGS=%CFLAGS% /Od /Zi /fsanitize=address"
) else (
    set "CFLAGS=%CFLAGS% /O2 /DNDEBUG"
)

if not exist bin mkdir bin
if not exist build\obj mkdir build\obj
if not exist build\test mkdir build\test

set "LESSONS=src\out.c src\registry.c src\lessons_mem.c src\lessons_bits.c src\lessons_func.c"

echo === [1/4] resources (icon, manifest) ===
rc /nologo /fo build\obj\app.res src\app.rc || exit /b 1

echo === [2/4] form app  bin\CLangLab.exe ===
cl %CFLAGS% /Fobuild\obj\ /Febin\CLangLab.exe src\app.c src\bmp.c %LESSONS% build\obj\app.res /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comctl32.lib comdlg32.lib shell32.lib || exit /b 1

echo === [3/4] tests  bin\CLangLabTests.exe ===
cl %CFLAGS% /Fobuild\test\ /Febin\CLangLabTests.exe tests\test_main.c %LESSONS% /link /SUBSYSTEM:CONSOLE || exit /b 1

echo === [4/4] run tests ===
bin\CLangLabTests.exe
exit /b %errorlevel%

:no_vs
echo [ERROR] MSVC not found. Install Visual Studio with "Desktop development with C++".
exit /b 1
