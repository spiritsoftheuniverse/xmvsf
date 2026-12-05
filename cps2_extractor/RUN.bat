@echo off
setlocal EnableExtensions
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
if not defined CPS2_PROJECT set "CPS2_PROJECT=F:\xmvsf"
if not defined CPS2_WORKDIR set "CPS2_WORKDIR=%CPS2_PROJECT%\FBNeo"
set "GAME=%~1"
if not defined GAME set "GAME=mshvsf"
if /I not "%GAME%"=="mshvsf" (
    echo Usage: RUN.bat mshvsf
    exit /b 1
)
set "EXE=%CPS2_PROJECT%\runtime\stable\XMVSF_Test_87_433_2.exe"
if not exist "%EXE%" (
    echo Run BUILD.bat first. Original 87.433 remains untouched.
    exit /b 1
)
set "CPS2_CAPTURE_DIR=%~dp0captures\mshvsf"
if not exist "%CPS2_CAPTURE_DIR%" mkdir "%CPS2_CAPTURE_DIR%"
if not exist "%CPS2_CAPTURE_DIR%" exit /b 1
if not defined CPS2_INFINITE_HEALTH set "CPS2_INFINITE_HEALTH=1"
if not defined CPS2_INFINITE_GAUGE set "CPS2_INFINITE_GAUGE=1"
if not defined CPS2_INFINITE_TIME set "CPS2_INFINITE_TIME=1"
echo Launching "%EXE%"
echo Practice: health=%CPS2_INFINITE_HEALTH% gauge=%CPS2_INFINITE_GAUGE% time=%CPS2_INFINITE_TIME%
echo F9 starts and stops unlimited raw diagnostics. No forced reset or PNGs.
pushd "%CPS2_WORKDIR%" || exit /b 1
"%EXE%" mshvsf -joy
set "RC=%ERRORLEVEL%"
popd
exit /b %RC%
