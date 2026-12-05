@echo off
setlocal EnableExtensions
python "%~dp0normal_fx_catalog.py" %*
exit /b %ERRORLEVEL%
