@echo off
rem Builds wrapper\build\ddraw\Release\ddraw.dll (32-bit) and copies it, with the default RedAceSquadronRevived.ini,
rem into game\ (made by tools\build.py). Needs Visual Studio 2022 with the C++ desktop tools.
setlocal
set "CMAKE=%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE%" set CMAKE=cmake
cd /d "%~dp0"
if not exist wrapper\build\CMakeCache.txt (
    "%CMAKE%" -S wrapper -B wrapper\build -A Win32 || exit /b 1
)
"%CMAKE%" --build wrapper\build --config Release --target ddraw ddraw_logger -- /m /v:minimal || exit /b 1
if exist game\acenet_client_release.exe (
    copy /y wrapper\build\ddraw\Release\ddraw.dll game\ >nul
    if not exist game\RedAceSquadronRevived.ini copy /y wrapper\RedAceSquadronRevived.ini game\ >nul
    echo game\ddraw.dll updated
) else (
    echo game\ not built yet: run python tools\build.py
)
