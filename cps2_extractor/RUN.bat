@echo off
setlocal EnableExtensions
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
if not defined CPS2_WORKDIR set "CPS2_WORKDIR=F:\xmvsf\FBNeo"
set "GAME=%~1"
if not defined GAME set "GAME=mshvsf"
if /I not "%GAME%"=="mshvsf" if /I not "%GAME%"=="xmvsf" (
    echo Usage: RUN.bat [mshvsf or xmvsf]
    exit /b 1
)
if not exist "%~dp0runtime\mshvssf-proven.exe" (
    echo Run BUILD.bat first.
    exit /b 1
)
if not exist "%CPS2_WORKDIR%\roms\%GAME%.zip" (
    echo Missing ROM in the working TEST donor: "%CPS2_WORKDIR%\roms\%GAME%.zip"
    exit /b 1
)
python "%~dp0verify_rom.py" "%GAME%" "%CPS2_WORKDIR%\roms\%GAME%.zip"
if errorlevel 1 exit /b 1
set "CPS2_CAPTURE_DIR=%~dp0captures\%GAME%"
if not exist "%CPS2_CAPTURE_DIR%" mkdir "%CPS2_CAPTURE_DIR%"
set "CPS1_CAPTURE_DIR="
set "XM44_CAPTURE=0"
set "XM87203_STAGE_CAPTURE_ENABLE=0"
set "XM87203_STAGE_CAPTURE_DIR="
set "XM8764_REPLAY_ROOT="
set "XM8764_REPLAY_SESSION="
set "XM87121_CYCLOPS_RELEASE=0"
set "XM87144_DHC_NATIVE_TEST=0"
set "XM87156_PROOF_NATIVE=0"
set "XM87157_EARLY_CANCEL=0"
set "XM87184_EXPERIMENTAL_RECOVERY_TAG=0"
set "XM87185_TEST_EARLY_ACTIVE_TAG=0"
set "XM87189_TEST_NATIVE_SUPER_FAMILY=0"
set "XM87191_TEST_OPEN_SUPER_LIFETIME=0"
set "XM87192_TEST_RESERVE_OWNERSHIP=0"
set "XM87193_TEST_DETERMINISTIC_EXIT=0"
set "XM87194_TEST_NATIVE_PASSIVE_JUMP=0"
set "XM87196_TEST_IMMEDIATE_NATIVE_FALL=0"
set "XM87197_TEST_OPPONENT_FREEZE=0"
set "XM87198_TEST_NATIVE_OFFENSE_RELEASE=0"
set "XM87202_TEST_AIR_FOLLOWUP_REBOUND=0"
set "XM8786_STORM_BUTTON_TEST=0"
set "XM8795_NATIVE_HIT_TEST=0"
set "XM8796_DIZZY_HANDOFF_TEST=0"
set "XM8799_GROUND_DEFENSE_TEST=0"
set "XM87160_DISCOVER=0"
set "XM8649_WILY_RENDER=0"
set "XM44_CAPTURE=0"
if not defined CPS2_INFINITE_HEALTH set "CPS2_INFINITE_HEALTH=1"
if not defined CPS2_INFINITE_TIME set "CPS2_INFINITE_TIME=1"
if not defined CPS2_STARTUP_TRACE set "CPS2_STARTUP_TRACE=1"
echo F9 starts and stops unlimited raw capture; no reset or PNG output.
pushd "%CPS2_WORKDIR%" || exit /b 1
"%~dp0runtime\mshvssf-proven.exe" %GAME% -joy
set "RC=%ERRORLEVEL%"
popd
exit /b %RC%
