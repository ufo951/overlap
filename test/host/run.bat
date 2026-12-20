@echo off
rem Builds and runs the host tests (test_*.c here) with MSVC, against the fake NVS in fake\.
rem Usage: test\host\run.bat [seed]   (a seed repeats a run's random values; each run prints its seed)
setlocal
set "HERE=%~dp0"
set "SRC=%HERE%..\..\src"
set "OUT=%HERE%build"

where cl >nul 2>nul
if errorlevel 1 (
    rem vcvars64.bat calls vswhere.exe; put it on PATH to avoid a harmless warning.
    set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
    call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
)
if not exist "%OUT%" mkdir "%OUT%"

rem The sources that build on the host. Add one here when a test needs it.
set "UNITS="%SRC%\store.c" "%SRC%\race.c" "%SRC%\olp_tx.c" "%HERE%fake\fake_nvs.c""

set FAILED=0
for %%T in ("%HERE%test_*.c") do call :one "%%~fT" "%%~nT" %1
if %FAILED%==0 (echo ALL PASSED) else (echo SOME FAILED)
exit /b %FAILED%

:one
echo.
echo === %~2
rem strtok_r is POSIX (used by olp_tx.c); MSVC has the same function as strtok_s.
cl /nologo /W4 /TC /D_CRT_SECURE_NO_WARNINGS /Dstrtok_r=strtok_s /I"%HERE%fake" /I"%HERE%." /I"%SRC%" /Fe"%OUT%\%~2.exe" /Fo"%OUT%\\" %1 %UNITS% >"%OUT%\%~2.log"
if errorlevel 1 (
    type "%OUT%\%~2.log"
    echo build failed: %~2
    set FAILED=1
    exit /b 0
)
"%OUT%\%~2.exe" %3
if errorlevel 1 set FAILED=1
exit /b 0
