@echo off
setlocal EnableExtensions
set "GAME=%~1"
if not defined GAME set "GAME=mshvsf"
if /I not "%GAME%"=="mshvsf" if /I not "%GAME%"=="xmvsf" exit /b 1
set "ROOT=%~dp0captures\%GAME%"
if not exist "%ROOT%" mkdir "%ROOT%"
if exist "%ROOT%\START.flag" (
    echo A capture is already pending.
    exit /b 1
)
type nul > "%ROOT%\START.flag"
echo Capture requested. Perform the isolated attack now.
echo See the new shot folder and STATUS.txt for completion.
