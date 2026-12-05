@echo off
setlocal EnableExtensions
rem Strict cache-only relink: never run the full CPS1 build.
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
pushd "%~dp0..\cps1_extractor\FBNeo" || exit /b 1
echo CPS2: checking existing donor cache; no full build will run.
make -f makefile.sdl2 SDL_BUILD_PHASE=cps2-cache LSB_FIRST=1 INCLUDE_7Z_SUPPORT=1 -j3 cps2_cached
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" exit /b %RC%
echo CPS2 extractor runtime ready.
