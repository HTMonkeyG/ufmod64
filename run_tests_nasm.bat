@echo off
setlocal EnableExtensions
rem =========================================================================
rem  Functional test run for the NASM-built DLLs in dist\nasm.
rem  Run build_nasm.bat and build_tests.bat first.
rem =========================================================================
set "ROOT=%~dp0"
set "T=%ROOT%test"
set "D=%ROOT%dist\nasm"
set "FAIL=0"

if not exist "%D%\ufmod64.dll" (
    echo [error] dist\nasm\ufmod64.dll not found. Run build_nasm.bat first.
    exit /b 1
)

pushd "%T%"

echo === NASM WINMM / file ================================================
.\play64.exe ..\dist\nasm\ufmod64.dll mini.xm 2 || set "FAIL=1"

echo.
echo === NASM WINMM / memory ==============================================
.\play64.exe ..\dist\nasm\ufmod64.dll mini.xm 2 mem || set "FAIL=1"

echo.
echo === NASM WINMM / resource ============================================
.\playres64.exe ..\dist\nasm\ufmod64.dll || set "FAIL=1"

echo.
echo === NASM DirectSound =================================================
.\playds64.exe ..\dist\nasm\dsufmod64.dll mini.xm 2 || set "FAIL=1"

echo.
echo === NASM OpenAL ======================================================
if exist OpenAL32.dll (
    .\playoal64.exe ..\dist\nasm\oalufmod64.dll mini.xm 2 || set "FAIL=1"
) else (
    echo OpenAL32.dll not found - SKIP
)

echo.
echo === NASM XM_NOLOOP ===================================================
.\noloop64.exe ..\dist\nasm\ufmod64.dll mini.xm || set "FAIL=1"

popd

echo.
if "%FAIL%"=="0" (echo ALL NASM TESTS PASSED) else (echo SOME NASM TESTS FAILED)
exit /b %FAIL%
