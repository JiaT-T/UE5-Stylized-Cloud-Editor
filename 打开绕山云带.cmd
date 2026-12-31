@echo off
python "%~dp0Tests\g3.py" open %*
if errorlevel 1 pause
