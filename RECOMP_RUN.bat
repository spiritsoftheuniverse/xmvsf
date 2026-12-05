@echo off
setlocal EnableExtensions DisableDelayedExpansion
for %%I in ("%~dp0.") do set "PROJECT=%%~fI"
set "MSYSTEM=UCRT64"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
set "EXE=%PROJECT%\recomp\build\xmvsf\xmvsf.exe"
if not exist "%EXE%" (
  echo ERROR: Recomp executable not found. Run RECOMP_BUILD.bat first.
  goto :fail
)
if not exist "%PROJECT%\recomp\rom\xmvsf" (
  echo ERROR: Compatible XMVSF ROM set missing at recomp\rom\xmvsf.
  goto :fail
)
if not exist "%PROJECT%\recomp\work\xmvsf" mkdir "%PROJECT%\recomp\work\xmvsf"
REM 87.459: F6 screenshots always go to repo-root/screenshots.
set "XMVSF_SCREENSHOT_DIR=%PROJECT%\screenshots"
if not exist "%XMVSF_SCREENSHOT_DIR%" mkdir "%XMVSF_SCREENSHOT_DIR%"
if not exist "%XMVSF_SCREENSHOT_DIR%" (
  echo ERROR: Could not create "%XMVSF_SCREENSHOT_DIR%".
  goto :fail
)
pushd "%PROJECT%\recomp"
if errorlevel 1 goto :fail
"C:\msys64\usr\bin\bash.exe" -c "python3 ../recomp_port/tests/verify_replay_binary.py"
if errorlevel 1 (popd& goto :fail)
REM Prepare kept visual effects; never block the native game if assets are absent.
"C:\msys64\usr\bin\bash.exe" -c "python3 ../recomp_port/prepare_mshvsf_fx.py"
if errorlevel 1 echo MSHVSF overlay assets unavailable; native effects remain active.
REM Explicit file sink for the Windows GUI executable, independent of shell pipelines.
if not defined XMVSF_RUNTIME_LOG (
  set "XMVSF_RUNTIME_LOG=%PROJECT%\recomp-runtime.log"
  if defined XMVSF_FRAME_DATA_TRACE set "XMVSF_RUNTIME_LOG=%PROJECT%\frame-data.log"
)
> "%XMVSF_RUNTIME_LOG%" echo XMVSF runtime launch %DATE% %TIME%
if errorlevel 1 goto :fail
echo Runtime log: "%XMVSF_RUNTIME_LOG%"
echo Starting pinned XMVSF recomp. No rebuild or translation step.
"build\xmvsf\xmvsf.exe" --rom "rom\xmvsf" --eeprom "work\xmvsf\eeprom.bin" --settings "work\xmvsf\settings.ini" --record-entries "work\xmvsf\entries.txt" %*
set "RC=%ERRORLEVEL%"
>> "%XMVSF_RUNTIME_LOG%" echo XMVSF runtime exit code %RC%
popd
if not "%RC%"=="0" goto :fail
exit /b 0
:fail
pause
exit /b 1
