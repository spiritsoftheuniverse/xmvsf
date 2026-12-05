@echo off
setlocal EnableExtensions
python "%~dp0fx_catalog.py" %*
exit /b %ERRORLEVEL%
