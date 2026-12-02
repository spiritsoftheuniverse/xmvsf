@echo off
setlocal
if not exist "%~dp0captures" mkdir "%~dp0captures"
if exist "%~dp0captures\START.flag" (
    echo Capture already pending. Make sure SF2HF is running with 32-bit video.
    exit /b 1
)
type nul > "%~dp0captures\START.flag"
echo One native frame requested. Run EXPORT.bat after STATUS.txt says COMPLETE.
