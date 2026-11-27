@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem =========================================================================
rem  uFMOD x64 - FASM build (MS64 COFF objects, linked with MS link.exe)
rem
rem  Outputs to dist\fasm:
rem    ufmod64.dll / dsufmod64.dll / oalufmod64.dll
rem    ufmod64.lib / dsufmod64.lib / oalufmod64.lib - import libraries
rem    ufmod64_static.lib / ...       - static libraries
rem    ufmod64.obj / ...              - raw FASM COFF objects
rem
rem  Requires FASM (fasm.exe/FASM.EXE) in PATH or UF_FASM pointing at it.
rem =========================================================================

set "ROOT=%~dp0"
set "SRC=%ROOT%src"
set "FASMSRC=%SRC%\fasm"
set "BUILD=%TEMP%\ufmod-fasm-build"
set "DIST=%ROOT%dist\fasm"
set "VCBIN="
set "VSPATH="
set "SDKUM="
set "KITS="
set "FASM="

rem ---- locate FASM -------------------------------------------------------
where fasm.exe >nul 2>&1
if not errorlevel 1 for /f "delims=" %%i in ('where fasm.exe') do set "FASM=%%~fi"
if not defined FASM if defined UF_FASM if exist "%UF_FASM%" set "FASM=%UF_FASM%"
if not defined FASM (
    echo [error] fasm.exe not found - add it to PATH or set UF_FASM.
    exit /b 1
)

rem ---- locate Visual Studio x64 tools -----------------------------------
where ml64.exe >nul 2>&1
if not errorlevel 1 for /f "delims=" %%i in ('where ml64.exe') do set "VCBIN=%%~dpi"
if defined VCBIN goto :have_vs
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSPATH=%%i"
if defined VSPATH if exist "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
where ml64.exe >nul 2>&1
if not errorlevel 1 for /f "delims=" %%i in ('where ml64.exe') do set "VCBIN=%%~dpi"
:have_vs
if not defined VCBIN (
    echo [error] ml64.exe not found - needed for link.exe/lib.exe. Run from a VS x64 prompt.
    exit /b 1
)

rem ---- locate Windows SDK x64 import libraries --------------------------
if defined WindowsSdkDir if defined WindowsSDKVersion set "SDKUM=%WindowsSdkDir%Lib\%WindowsSDKVersion%\um\x64"
if defined SDKUM if not exist "%SDKUM%\kernel32.lib" set "SDKUM="
if defined SDKUM goto :have_sdk
for /f "tokens=2*" %%a in ('reg query "HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots" /v KitsRoot10 2^>nul ^| findstr /i KitsRoot10') do set "KITS=%%b"
if defined KITS for /d %%d in ("!KITS!Lib\*") do if exist "%%~d\um\x64\kernel32.lib" set "SDKUM=%%~d\um\x64"
:have_sdk
if not defined SDKUM (
    echo [error] Windows SDK x64 libraries not found.
    exit /b 1
)

set "UF_LINK=%VCBIN%link.exe"
set "UF_LIBTOOL=%VCBIN%lib.exe"

echo FASM                  : %FASM%
echo Visual Studio tools   : %VCBIN%
echo Windows SDK libs      : %SDKUM%
echo Build directory       : %BUILD%
echo Output directory      : %DIST%
echo.

if exist "%BUILD%" rmdir /s /q "%BUILD%"
mkdir "%BUILD%" >nul
copy /y "%FASMSRC%\*.asm" "%BUILD%\" >nul
copy /y "%FASMSRC%\*.inc" "%BUILD%\" >nul
copy /y "%SRC%\eff.inc"    "%BUILD%\" >nul
copy /y "%SRC%\equs64.inc" "%BUILD%\" >nul
copy /y "%SRC%\ufmod64.def"    "%BUILD%\" >nul
copy /y "%SRC%\dsufmod64.def"  "%BUILD%\" >nul
copy /y "%SRC%\oalufmod64.def" "%BUILD%\" >nul
copy /y "%SRC%\openal64.def"   "%BUILD%\" >nul

rem ---- regenerate the translated sources if Python is available ---------
where python >nul 2>&1
if errorlevel 1 goto :no_python
echo [gen] translating MASM sources to FASM
python "%ROOT%tools\masm2nasm.py" --dialect fasm --out "%BUILD%\core64_fasm.inc" "%SRC%\core_mixer64.inc" "%SRC%\core_loader64.inc" "%SRC%\core_note64.inc" "%SRC%\core_eff64.inc"
if errorlevel 1 echo [warn] core translation failed, using checked-in copy
python "%ROOT%tools\masm2nasm.py" --dialect fasm --out "%BUILD%\ufmod64_fasm.inc" "%SRC%\ufmod64.asm"
if errorlevel 1 echo [warn] platform translation failed, using checked-in copy
goto :python_done
:no_python
echo [gen] Python not found - using checked-in FASM sources
:python_done

echo [1/8] creating OpenAL import library
"%UF_LIBTOOL%" /nologo /def:"%BUILD%\openal64.def" /machine:x64 /out:"%BUILD%\openal64.lib" || goto :fail

pushd "%BUILD%"
echo [2/8] assembling WINMM
"%FASM%" build_winmm.asm ufmod64_fasm.obj || goto :fail
echo [3/8] assembling DIRECTSOUND
"%FASM%" build_directsound.asm dsufmod64_fasm.obj || goto :fail
echo [4/8] assembling OPENAL
"%FASM%" build_openal.asm oalufmod64_fasm.obj || goto :fail
popd

if not exist "%DIST%" mkdir "%DIST%" >nul

echo [5/8] linking ufmod64.dll
"%UF_LINK%" /nologo /DLL /ENTRY:DllEntry /NODEFAULTLIB /DEF:"%BUILD%\ufmod64.def" /OUT:"%DIST%\ufmod64.dll" /IMPLIB:"%DIST%\ufmod64.lib" "%BUILD%\ufmod64_fasm.obj" "%SDKUM%\kernel32.lib" "%SDKUM%\winmm.lib" || goto :fail

echo [6/8] linking dsufmod64.dll
"%UF_LINK%" /nologo /DLL /ENTRY:DllEntry /NODEFAULTLIB /DEF:"%BUILD%\dsufmod64.def" /OUT:"%DIST%\dsufmod64.dll" /IMPLIB:"%DIST%\dsufmod64.lib" "%BUILD%\dsufmod64_fasm.obj" "%SDKUM%\kernel32.lib" || goto :fail

echo [7/8] linking oalufmod64.dll
"%UF_LINK%" /nologo /DLL /ENTRY:DllEntry /NODEFAULTLIB /DEF:"%BUILD%\oalufmod64.def" /OUT:"%DIST%\oalufmod64.dll" /IMPLIB:"%DIST%\oalufmod64.lib" "%BUILD%\oalufmod64_fasm.obj" "%SDKUM%\kernel32.lib" "%BUILD%\openal64.lib" || goto :fail

echo [8/8] creating static libraries and raw objects
"%UF_LIBTOOL%" /nologo /OUT:"%DIST%\ufmod64_static.lib"   "%BUILD%\ufmod64_fasm.obj"    || goto :fail
"%UF_LIBTOOL%" /nologo /OUT:"%DIST%\dsufmod64_static.lib" "%BUILD%\dsufmod64_fasm.obj"  || goto :fail
"%UF_LIBTOOL%" /nologo /OUT:"%DIST%\oalufmod64_static.lib" "%BUILD%\oalufmod64_fasm.obj" || goto :fail
copy /y "%BUILD%\ufmod64_fasm.obj"   "%DIST%\ufmod64.obj"   >nul
copy /y "%BUILD%\dsufmod64_fasm.obj" "%DIST%\dsufmod64.obj" >nul
copy /y "%BUILD%\oalufmod64_fasm.obj" "%DIST%\oalufmod64.obj" >nul
copy /y "%BUILD%\openal64.lib"       "%DIST%\openal64.lib"  >nul

echo.
echo Done: %DIST%
endlocal
exit /b 0

:fail
popd 2>nul
echo.
echo [error] FASM build failed
exit /b 1
