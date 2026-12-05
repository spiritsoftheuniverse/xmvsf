@echo off
setlocal EnableExtensions
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
if not defined CPS2_PROVEN_EXE set "CPS2_PROVEN_EXE=F:\xmvsf\runtime\stable\XMVSF_Test_87_433.exe"
if not defined CPS2_WORKDIR set "CPS2_WORKDIR=F:\xmvsf\FBNeo"
set "GAME=%~1"
if not defined GAME set "GAME=mshvsf"
set "CPS2_CAPTURE_DIR="
set "CPS2_INFINITE_HEALTH=0"
set "CPS2_INFINITE_TIME=0"
pushd "%CPS2_WORKDIR%" || exit /b 1
"%CPS2_PROVEN_EXE%" %GAME% -joy
set "RC=%ERRORLEVEL%"
popd
exit /b %RC%
