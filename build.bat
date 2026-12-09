@echo off
setlocal
echo ==============================================
echo [MultiMousergy] Building Backend ^& UI Client
echo ==============================================

rem Load MSVC environment (required for cl.exe and Ninja generator)
call "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat"

rem Prefer Ninja (fast incremental) over MSBuild (slow, breaks in non-interactive shells)
set "PATH=C:\w64devkit\bin;%PATH%"

if not exist build mkdir build
cd build

rem Configure with Ninja if cache is missing, otherwise skip to incremental build
if not exist CMakeCache.txt (
    cmake .. -G Ninja -DCMAKE_CXX_COMPILER=cl -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Release
    if %ERRORLEVEL% NEQ 0 (
        echo [Error] CMake configuration failed.
        exit /b %ERRORLEVEL%
    )
)

rem Incremental build � only recompiles changed files
rem Run the compile at BELOW-NORMAL priority so a heavy build cannot make the workstation
rem unresponsive or hang the user session (throttle heavyweight processes). `start /wait` still
rem propagates cmake's exit code into ERRORLEVEL, so the guard below is unchanged, and the whole
rem cl.exe process tree inherits the below-normal priority class.
start "" /belownormal /wait /b cmake --build .
if %ERRORLEVEL% NEQ 0 (
    echo [Error] C++ build failed.
    exit /b %ERRORLEVEL%
)

cd ..
if exist ui\package.json (
    echo [Info] Installing UI frontend dependencies...
    cd ui ^&^& call npm install ^&^& cd ..
)

rem Run the C++ unit-test suite to verify the build (a build is only trusted once tests pass).
rem Redirect stdin from NUL so NetMuxTests never blocks waiting for console input in a
rem non-interactive shell. Use goto labels + `if errorlevel` (runtime-checked) rather than a
rem nested `if %ERRORLEVEL%` inside a parenthesized block, which is expanded at parse time and
rem would miss the test result (the classic batch delayed-expansion trap).
set "TEST_EXE="
if exist build\NetMuxTests.exe set "TEST_EXE=build\NetMuxTests.exe"
if exist build\Release\NetMuxTests.exe set "TEST_EXE=build\Release\NetMuxTests.exe"
if not defined TEST_EXE goto NoTests
echo [Info] Running unit tests...
"%TEST_EXE%" ^< nul
if errorlevel 1 goto TestsFailed
echo [Info] All tests passed.
goto BuildDone

:TestsFailed
echo [Error] Tests FAILED - build artifacts are present but not trustworthy.
exit /b 1

:NoTests
echo [Warn] NetMuxTests.exe not found - skipped test verification.

:BuildDone
echo ==============================================
echo [MultiMousergy] Build succeeded!
echo ==============================================
pause
