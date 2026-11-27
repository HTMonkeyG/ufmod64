@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem =========================================================================
rem  uFMOD x64 build script (ML64 + LINK)
rem
rem  Builds:
rem    ufmod64.dll          - WINMM driver (DLL)
rem    dsufmod64.dll        - DirectSound driver (DLL)
rem    oalufmod64.dll       - OpenAL driver (DLL)
rem    ufmod64.lib          - WINMM import library
rem    dsufmod64.lib        - DirectSound import library
rem    oalufmod64.lib       - OpenAL import library
rem    ufmod64_static.lib   - WINMM static library (code, not import)
rem    dsufmod64_static.lib - DirectSound static library
rem    oalufmod64_static.lib- OpenAL static library
rem
rem  The sources are copied to an ASCII temporary directory first, because
rem  ML64 does not handle non-ASCII paths on some systems.
rem =========================================================================

set "ROOT=%~dp0"
set "SRC=%ROOT%src"
set "BUILD=%TEMP%\ufmod-x64-build"
set "VCBIN="
set "VSPATH="
set "SDKUM="
set "KITS="

rem ---- locate Visual Studio x64 tools -----------------------------------
where ml64.exe >nul 2>&1
if not errorlevel 1 for /f "delims=" %%i in ('where ml64.exe') do set "VCBIN=%%~dpi"

if not defined VCBIN (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSPATH=%%i"
    if defined VSPATH if exist "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" (
        call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
        for /f "delims=" %%i in ('where ml64.exe') do set "VCBIN=%%~dpi"
    )
)
if not defined VCBIN (
    echo [error] ml64.exe not found. Run from a VS x64 developer prompt.
    exit /b 1
)

rem ---- locate Windows SDK x64 import libraries --------------------------
if defined WindowsSdkDir if defined WindowsSDKVersion set "SDKUM=%WindowsSdkDir%Lib\%WindowsSDKVersion%\um\x64"
if defined SDKUM if not exist "%SDKUM%\kernel32.lib" set "SDKUM="
if not defined SDKUM (
    for /f "tokens=2*" %%a in ('reg query "HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots" /v KitsRoot10 2^>nul ^| findstr /i KitsRoot10') do set "KITS=%%b"
    if defined KITS for /d %%d in ("!KITS!Lib\*") do if exist "%%~d\um\x64\kernel32.lib" set "SDKUM=%%~d\um\x64"
)
if not defined SDKUM (
    echo [error] Windows SDK x64 libraries not found.
    exit /b 1
)

echo Visual Studio tools : %VCBIN%
echo Windows SDK libs    : %SDKUM%
echo Build directory     : %BUILD%
echo.

if exist "%BUILD%" rmdir /s /q "%BUILD%"
mkdir "%BUILD%\src" >nul
copy /y "%SRC%\*.asm" "%BUILD%\src\" >nul
copy /y "%SRC%\*.inc" "%BUILD%\src\" >nul
copy /y "%SRC%\*.def" "%BUILD%\src\" >nul

set "UF_ML64=%VCBIN%ml64.exe"
set "UF_LINK=%VCBIN%link.exe"
set "UF_LIBTOOL=%VCBIN%lib.exe"

echo [1/10] creating OpenAL import library
"%UF_LIBTOOL%" /nologo /def:"%BUILD%\src\openal64.def" /machine:x64 /out:"%BUILD%\openal64.lib" || goto :fail

pushd "%BUILD%\src"
echo [2/10] assembling WINMM
"%UF_ML64%" /nologo /c /DWINMM /Fo "..\ufmod64.obj" masm64.asm || goto :fail
echo [3/10] assembling DIRECTSOUND
"%UF_ML64%" /nologo /c /DDIRECTSOUND /Fo "..\dsufmod64.obj" masm64.asm || goto :fail
echo [4/10] assembling OPENAL
"%UF_ML64%" /nologo /c /DOPENAL /Fo "..\oalufmod64.obj" masm64.asm || goto :fail
popd

echo [5/10] linking ufmod64.dll
"%UF_LINK%" /nologo /DLL /ENTRY:DllEntry /NODEFAULTLIB /DEF:"%BUILD%\src\ufmod64.def" /OUT:"%BUILD%\ufmod64.dll" /IMPLIB:"%BUILD%\ufmod64.lib" "%BUILD%\ufmod64.obj" "%SDKUM%\kernel32.lib" "%SDKUM%\winmm.lib" || goto :fail

echo [6/10] linking dsufmod64.dll
"%UF_LINK%" /nologo /DLL /ENTRY:DllEntry /NODEFAULTLIB /DEF:"%BUILD%\src\dsufmod64.def" /OUT:"%BUILD%\dsufmod64.dll" /IMPLIB:"%BUILD%\dsufmod64.lib" "%BUILD%\dsufmod64.obj" "%SDKUM%\kernel32.lib" || goto :fail

echo [7/10] linking oalufmod64.dll
"%UF_LINK%" /nologo /DLL /ENTRY:DllEntry /NODEFAULTLIB /DEF:"%BUILD%\src\oalufmod64.def" /OUT:"%BUILD%\oalufmod64.dll" /IMPLIB:"%BUILD%\oalufmod64.lib" "%BUILD%\oalufmod64.obj" "%SDKUM%\kernel32.lib" "%BUILD%\openal64.lib" || goto :fail

echo [8/10] creating ufmod64_static.lib
"%UF_LIBTOOL%" /nologo /OUT:"%BUILD%\ufmod64_static.lib" "%BUILD%\ufmod64.obj" || goto :fail

echo [9/10] creating dsufmod64_static.lib
"%UF_LIBTOOL%" /nologo /OUT:"%BUILD%\dsufmod64_static.lib" "%BUILD%\dsufmod64.obj" || goto :fail

echo [10/10] creating oalufmod64_static.lib
"%UF_LIBTOOL%" /nologo /OUT:"%BUILD%\oalufmod64_static.lib" "%BUILD%\oalufmod64.obj" || goto :fail

copy /y "%BUILD%\ufmod64.dll"           "%ROOT%" >nul
copy /y "%BUILD%\dsufmod64.dll"         "%ROOT%" >nul
copy /y "%BUILD%\oalufmod64.dll"        "%ROOT%" >nul
copy /y "%BUILD%\ufmod64.lib"           "%ROOT%" >nul
copy /y "%BUILD%\dsufmod64.lib"         "%ROOT%" >nul
copy /y "%BUILD%\oalufmod64.lib"        "%ROOT%" >nul
copy /y "%BUILD%\ufmod64_static.lib"    "%ROOT%" >nul
copy /y "%BUILD%\dsufmod64_static.lib"  "%ROOT%" >nul
copy /y "%BUILD%\oalufmod64_static.lib" "%ROOT%" >nul

echo.
echo Done: DLLs, import libraries and static libraries.
exit /b 0

:fail
popd 2>nul
echo.
echo [error] build failed
exit /b 1
