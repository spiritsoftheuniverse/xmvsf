@echo off
setlocal EnableExtensions
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
if not defined CPS2_DONOR set "CPS2_DONOR=F:\xmvsf\dev\stable\buildtree"
if not defined CPS2_PROVEN_EXE set "CPS2_PROVEN_EXE=F:\xmvsf\runtime\stable\XMVSF_Test_87_433.exe"
set "CPS2_ROOT=%~dp0"
set "CPS2_ROOT=%CPS2_ROOT:\=/%"
set "CPS2_ROOT=%CPS2_ROOT:~0,-1%"
echo CPS2: using the MSHVSF-proven TEST donor.
python "%~dp0prepare_proven.py" "%CPS2_DONOR%" "%CPS2_PROVEN_EXE%"
if errorlevel 1 exit /b 1
pushd "%CPS2_DONOR%" || exit /b 1
set "MAKELEVEL=2"
make -rR -f makefile.sdl2 -f "%CPS2_ROOT%/proven.mk" LSB_FIRST=1 INCLUDE_7Z_SUPPORT=1 SKIPDEPEND=1 DEPEND= XMVSF_BUILD_SIGNATURE= allobj= autdrv= alldep= "CPS2_ROOT=%CPS2_ROOT%" "CPS2_OUT=%CPS2_ROOT%/runtime/proven" -j3 cps2_proven
set "RC=%ERRORLEVEL%"
popd
exit /b %RC%
