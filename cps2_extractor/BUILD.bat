@echo off
setlocal EnableExtensions
rem One source tree, one set of object files, one shared FBNeo build.
call "%~dp0..\cps1_extractor\BUILD.bat"
if errorlevel 1 exit /b 1
if not exist "%~dp0..\cps1_extractor\FBNeo\fbneo.exe" (
    echo Shared FBNeo executable not found after build.
    exit /b 1
)
if not exist "%~dp0runtime" mkdir "%~dp0runtime"
copy /Y "%~dp0..\cps1_extractor\FBNeo\fbneo.exe" "%~dp0runtime\fbneo.exe" >nul
if errorlevel 1 exit /b 1
echo CPS2 extractor runtime ready.
