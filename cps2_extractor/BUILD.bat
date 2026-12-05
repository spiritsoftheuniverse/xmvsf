@echo off
setlocal EnableExtensions
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
rem Original imported donor; never use the incomplete CPS1 copy's obj.
if not defined CPS2_DONOR set "CPS2_DONOR=F:/dev/FBNeo"
if not "%~1"=="" set "CPS2_DONOR=%~1"
set "CPS2_DONOR=%CPS2_DONOR:\=/%"
echo CPS2: validating cached donor "%CPS2_DONOR%"...
python "%~dp0check_donor.py" "%CPS2_DONOR%" "%~dp0runtime"
if errorlevel 1 exit /b 1
rem Refresh the existing isolated CPS1 capture header without building CPS1.
python "%~dp0..\cps1_extractor\install_capture.py"
if errorlevel 1 exit /b 1
pushd "%~dp0..\cps1_extractor\FBNeo" || exit /b 1
echo CPS2: relinking external cache; no full build will run.
make -f makefile.sdl2 SDL_BUILD_PHASE=cps2-cache "CPS2_DONOR=%CPS2_DONOR%" LSB_FIRST=1 INCLUDE_7Z_SUPPORT=1 -j3 cps2_cached
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" exit /b %RC%
echo CPS2 extractor runtime ready.
