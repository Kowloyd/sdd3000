@echo off
rem Usage: scripts\build.bat [extra cmake options]
cd /d "%~dp0.."
cmake --preset windows %* || exit /b 1
cmake --build --preset windows --parallel || exit /b 1
ctest --preset windows || exit /b 1
