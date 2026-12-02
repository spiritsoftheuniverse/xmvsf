@echo off
python "%~dp0compose_reference.py" %*
exit /b %ERRORLEVEL%
