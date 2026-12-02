@echo off
setlocal EnableExtensions
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
set "ROM=F:\xmvsf-recomp\rom\sf2hf.zip"
if not "%~1"=="" set "ROM=%~f1"
if not exist "%ROM%" (
    echo Missing ROM: "%ROM%"
    exit /b 1
)
if not exist "%~dp0FBNeo\fbneo.exe" (
    echo Run BUILD.bat first.
    exit /b 1
)
set "CPS1_CAPTURE_DIR=%~dp0captures"
if not exist "%CPS1_CAPTURE_DIR%" mkdir "%CPS1_CAPTURE_DIR%"
if not exist "%~dp0FBNeo\roms" mkdir "%~dp0FBNeo\roms"
copy /Y "%ROM%" "%~dp0FBNeo\roms\sf2hf.zip" >nul
if errorlevel 1 exit /b 1
echo Enter a match, then run CAPTURE.bat in another terminal.
echo Capture root: "%CPS1_CAPTURE_DIR%"
pushd "%~dp0FBNeo" || exit /b 1
fbneo.exe sf2hf -joy
set "RC=%ERRORLEVEL%"
popd
exit /b %RC%
