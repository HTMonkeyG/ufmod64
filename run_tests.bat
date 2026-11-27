@echo off
setlocal EnableExtensions
rem =========================================================================
rem  Short functional test run for the uFMOD x64 DLLs.
rem  Run build.bat and build_tests.bat first.
rem =========================================================================
set "ROOT=%~dp0"
set "T=%ROOT%test"
set "FAIL=0"

pushd "%T%"

echo === WINMM / file loading =============================================
.\play64.exe ..\ufmod64.dll mini.xm 2 || set "FAIL=1"

echo.
echo === WINMM / memory loading ===========================================
.\play64.exe ..\ufmod64.dll mini.xm 2 mem || set "FAIL=1"

echo.
echo === WINMM / resource loading =========================================
.\playres64.exe ..\ufmod64.dll || set "FAIL=1"

echo.
echo === DirectSound ======================================================
.\playds64.exe ..\dsufmod64.dll mini.xm 2 || set "FAIL=1"

echo.
echo === OpenAL ===========================================================
if exist OpenAL32.dll (
    .\playoal64.exe ..\oalufmod64.dll mini.xm 2 || set "FAIL=1"
) else (
    echo OpenAL32.dll not found - SKIP
)

echo.
echo === XM_NOLOOP ========================================================
.\noloop64.exe ..\ufmod64.dll mini.xm || set "FAIL=1"

echo.
echo === player / dynamic WINMM ===========================================
.\ufmodplay.exe mini.xm --seconds 2 || set "FAIL=1"

echo.
echo === player / dynamic DirectSound =====================================
.\ufmodplay.exe mini.xm --ds --seconds 2 || set "FAIL=1"

echo.
echo === player / static WINMM ============================================
.\ufmodplay_static.exe mini.xm --seconds 2 || set "FAIL=1"

echo.
echo === player / static DirectSound ======================================
.\ufmodplay_static_ds.exe mini.xm --seconds 2 || set "FAIL=1"

popd

echo.
if "%FAIL%"=="0" (echo ALL TESTS PASSED) else (echo SOME TESTS FAILED)
exit /b %FAIL%
