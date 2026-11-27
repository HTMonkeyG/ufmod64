@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem =========================================================================
rem  Build the uFMOD x64 test hosts (requires Visual C++ / Windows SDK)
rem  The tests are compiled in an ASCII temporary directory, then copied
rem  back next to their sources.
rem =========================================================================

set "ROOT=%~dp0"
set "T=%ROOT%test"
set "BUILD=%TEMP%\ufmod-x64-tests"
set "VSPATH="

rem ---- Visual Studio environment ---------------------------------------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSPATH=%%i"
if defined VSPATH if exist "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
where cl.exe >nul 2>&1
if errorlevel 1 (
    echo [error] cl.exe not found. Run from a VS x64 developer prompt.
    exit /b 1
)

if not exist "%ROOT%ufmod64_static.lib" (
    echo [error] ufmod64_static.lib not found. Run build.bat first.
    exit /b 1
)
if not exist "%ROOT%dsufmod64_static.lib" (
    echo [error] dsufmod64_static.lib not found. Run build.bat first.
    exit /b 1
)
if not exist "%ROOT%oalufmod64_static.lib" (
    echo [error] oalufmod64_static.lib not found. Run build.bat first.
    exit /b 1
)

if exist "%BUILD%" rmdir /s /q "%BUILD%"
mkdir "%BUILD%" >nul
copy /y "%T%\*.c" "%BUILD%\" >nul
copy /y "%T%\*.rc" "%BUILD%\" >nul
copy /y "%T%\mini.xm" "%BUILD%\" >nul
copy /y "%ROOT%ufmod64_static.lib"   "%BUILD%\" >nul
copy /y "%ROOT%dsufmod64_static.lib" "%BUILD%\" >nul
copy /y "%ROOT%oalufmod64_static.lib" "%BUILD%\" >nul
copy /y "%ROOT%openal64.lib"         "%BUILD%\" >nul

pushd "%BUILD%"
echo [1/8] play64.exe
cl /nologo /O2 play64.c /Fe:play64.exe || goto :fail
echo [2/8] playds64.exe
cl /nologo /O2 playds64.c /Fe:playds64.exe dsound.lib ole32.lib user32.lib || goto :fail
echo [3/8] playres64.exe
rc /nologo /fo res.res res.rc || goto :fail
cl /nologo /O2 playres64.c res.res /Fe:playres64.exe || goto :fail
echo [4/8] noloop64.exe
cl /nologo /O2 noloop64.c /Fe:noloop64.exe || goto :fail
echo [5/8] playoal64.exe (dynamic OpenAL)
cl /nologo /O2 playoal64.c /Fe:playoal64.exe || goto :fail
echo [6/8] ufmodplay.exe (dynamic)
cl /nologo /O2 ufmodplay.c /Fe:ufmodplay.exe dsound.lib ole32.lib user32.lib || goto :fail
echo [7/8] ufmodplay_static.exe (WINMM static library)
cl /nologo /O2 /DUFMOD_STATIC ufmodplay.c /Fe:ufmodplay_static.exe ufmod64_static.lib winmm.lib || goto :fail
echo [8/8] ufmodplay_static_ds.exe (DirectSound static library)
cl /nologo /O2 /DUFMOD_STATIC /DUFMOD_DS ufmodplay.c /Fe:ufmodplay_static_ds.exe dsufmod64_static.lib dsound.lib ole32.lib user32.lib || goto :fail
popd

copy /y "%BUILD%\play64.exe"             "%T%\" >nul
copy /y "%BUILD%\playds64.exe"           "%T%\" >nul
copy /y "%BUILD%\playres64.exe"          "%T%\" >nul
copy /y "%BUILD%\noloop64.exe"           "%T%\" >nul
copy /y "%BUILD%\playoal64.exe"          "%T%\" >nul
copy /y "%BUILD%\ufmodplay.exe"          "%T%\" >nul
copy /y "%BUILD%\ufmodplay_static.exe"   "%T%\" >nul
copy /y "%BUILD%\ufmodplay_static_ds.exe" "%T%\" >nul

rem make the DLLs available next to the test executables for convenient runs
if exist "%ROOT%ufmod64.dll"    copy /y "%ROOT%ufmod64.dll"    "%T%\" >nul
if exist "%ROOT%dsufmod64.dll"  copy /y "%ROOT%dsufmod64.dll"  "%T%\" >nul
if exist "%ROOT%oalufmod64.dll" copy /y "%ROOT%oalufmod64.dll" "%T%\" >nul
if not exist "%T%\OpenAL32.dll" echo [note] OpenAL32.dll not found in test\; the OpenAL test will be skipped.

echo.
echo Done: test\ test hosts and players built.
exit /b 0

:fail
popd 2>nul
echo.
echo [error] test build failed
exit /b 1
