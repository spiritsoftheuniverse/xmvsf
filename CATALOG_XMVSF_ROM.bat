@echo off
setlocal EnableExtensions
cd /d "%~dp0"
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
py -3 tools\xmvsf_rom_catalog.py %*
exit /b %errorlevel%
