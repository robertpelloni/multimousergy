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

rem Incremental build — only recompiles changed files
cmake --build .
if %ERRORLEVEL% NEQ 0 (
    echo [Error] C++ build failed.
    exit /b %ERRORLEVEL%
)

cd ..
if exist ui\package.json (
    echo [Info] Installing UI frontend dependencies...
    cd ui ^&^& call npm install ^&^& cd ..
)

echo ==============================================
echo [MultiMousergy] Build succeeded!
echo ==============================================
pause
