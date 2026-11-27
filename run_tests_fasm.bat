@echo off
setlocal EnableExtensions
rem =========================================================================
rem  Functional test run for the FASM-built DLLs in dist\fasm.
rem  Run build_fasm.bat and build_tests.bat first.
rem =========================================================================
set "ROOT=%~dp0"
set "T=%ROOT%test"
set "D=%ROOT%dist\fasm"
set "FAIL=0"

if not exist "%D%\ufmod64.dll" (
    echo [error] dist\fasm\ufmod64.dll not found. Run build_fasm.bat first.
    exit /b 1
)

pushd "%T%"

echo === FASM WINMM / file ================================================
.\play64.exe ..\dist\fasm\ufmod64.dll mini.xm 2 || set "FAIL=1"

echo.
echo === FASM WINMM / memory ==============================================
.\play64.exe ..\dist\fasm\ufmod64.dll mini.xm 2 mem || set "FAIL=1"

echo.
echo === FASM WINMM / resource ============================================
.\playres64.exe ..\dist\fasm\ufmod64.dll || set "FAIL=1"

echo.
echo === FASM DirectSound =================================================
.\playds64.exe ..\dist\fasm\dsufmod64.dll mini.xm 2 || set "FAIL=1"

echo.
echo === FASM OpenAL ======================================================
if exist OpenAL32.dll (
    .\playoal64.exe ..\dist\fasm\oalufmod64.dll mini.xm 2 || set "FAIL=1"
) else (
    echo OpenAL32.dll not found - SKIP
)

echo.
echo === FASM XM_NOLOOP ===================================================
.\noloop64.exe ..\dist\fasm\ufmod64.dll mini.xm || set "FAIL=1"

popd

echo.
if "%FAIL%"=="0" (echo ALL FASM TESTS PASSED) else (echo SOME FASM TESTS FAILED)
exit /b %FAIL%
