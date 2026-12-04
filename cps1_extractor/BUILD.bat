@echo off
setlocal EnableExtensions
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
if not exist "%~dp0FBNeo\src\burn\drv\capcom\cps_draw.cpp" (
    echo Missing donor. Run COPY_FBNEO.ps1 first.
    exit /b 1
)
perl -e "exit 0" >nul 2>&1
if errorlevel 1 (
    echo Missing MSYS2 Perl. In MSYS2 UCRT64 run: pacman -S --needed perl
    exit /b 1
)
python "%~dp0install_capture.py"
if errorlevel 1 exit /b 1
pushd "%~dp0FBNeo" || exit /b 1
if not defined CPS1_BUILD_JOBS set CPS1_BUILD_JOBS=8
make -f makefile.sdl2 LSB_FIRST=1 INCLUDE_7Z_SUPPORT=1 DEPEND=1 -j%CPS1_BUILD_JOBS%
set "RC=%ERRORLEVEL%"
popd
exit /b %RC%
