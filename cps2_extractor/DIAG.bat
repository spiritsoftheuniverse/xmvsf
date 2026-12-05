@echo off
setlocal EnableExtensions
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
if not defined CPS2_DONOR set "CPS2_DONOR=F:/dev/FBNeo"
set "CPS2_DONOR=%CPS2_DONOR:\=/%"
set "CPS2_BASELINE=1"
set "CPS2_INFINITE_HEALTH=0"
set "CPS2_INFINITE_TIME=0"
pushd "%~dp0..\cps1_extractor\FBNeo" || exit /b 1
make -f makefile.sdl2 SDL_BUILD_PHASE=cps2-cache "CPS2_DONOR=%CPS2_DONOR%" LSB_FIRST=1 INCLUDE_7Z_SUPPORT=1 cps2_baseline
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" exit /b %RC%
call "%~dp0RUN.bat" %*
exit /b %ERRORLEVEL%
