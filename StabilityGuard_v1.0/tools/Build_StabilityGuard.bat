@echo off
setlocal
cd /d "%~dp0\.."
where cmake >nul 2>nul
if errorlevel 1 (
  echo [ERROR] CMake was not found. Install CMake 3.21+ and Visual Studio 2022 C++ workload.
  exit /b 1
)
cmake -S . -B build -A x64
if errorlevel 1 exit /b 1
cmake --build build --config Release
if errorlevel 1 exit /b 1
if not exist "build\package\Data\F4SE\Plugins\StabilityGuard.dll" (
  echo [ERROR] DLL output not found. Check the build output above.
  exit /b 1
)
echo.
echo [SUCCESS] Build output: %CD%\build\package\Data
 echo Install the Data folder as a new MO2 mod in a separate test profile.
exit /b 0
