@echo off
setlocal EnableExtensions
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
set "GAME=%~1"
if not defined GAME set "GAME=mshvsf"
if /I not "%GAME%"=="mshvsf" if /I not "%GAME%"=="xmvsf" (
    echo Usage: RUN.bat [mshvsf or xmvsf] [optional ROM zip path]
    exit /b 1
)
set "EXE=fbneo.exe"
if "%CPS2_BASELINE%"=="1" set "EXE=fbneo.baseline.exe"
if not exist "%~dp0runtime\%EXE%" (
    echo Run BUILD.bat first.
    exit /b 1
)
set "ROM=%~dp0rom\%GAME%.zip"
if not exist "%ROM%" set "ROM=%~dp0..\rom\%GAME%.zip"
if not "%~2"=="" set "ROM=%~f2"
if not exist "%ROM%" (
    echo Missing ROM: "%ROM%"
    echo Place the matching FBNeo parent set in cps2_extractor\rom or pass its path.
    exit /b 1
)
python "%~dp0verify_rom.py" "%GAME%" "%ROM%"
if errorlevel 1 exit /b 1
if not exist "%~dp0runtime\roms" mkdir "%~dp0runtime\roms"
copy /Y "%ROM%" "%~dp0runtime\roms\%GAME%.zip" >nul
if errorlevel 1 exit /b 1
set "CPS2_CAPTURE_DIR=%~dp0captures\%GAME%"
if not exist "%CPS2_CAPTURE_DIR%" mkdir "%CPS2_CAPTURE_DIR%"
set "CPS1_CAPTURE_DIR="
set "XM44_CAPTURE="
if not defined CPS2_INFINITE_HEALTH set "CPS2_INFINITE_HEALTH=1"
if not defined CPS2_INFINITE_TIME set "CPS2_INFINITE_TIME=1"
echo Practice aids: health=%CPS2_INFINITE_HEALTH% time=%CPS2_INFINITE_TIME%
echo F9 starts and stops continuous native data capture. No screenshots.
if "%CPS2_BASELINE%"=="1" (
    set "CPS2_CAPTURE_DIR="
    set "CPS2_INFINITE_HEALTH=0"
    set "CPS2_INFINITE_TIME=0"
    echo Running original donor baseline without capture or practice hooks.
)
pushd "%~dp0runtime" || exit /b 1
"%EXE%" %GAME% -joy
set "RC=%ERRORLEVEL%"
popd
exit /b %RC%
