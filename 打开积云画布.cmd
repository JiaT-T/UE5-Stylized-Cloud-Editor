@echo off
python "%~dp0Tests\g2.py" open
if errorlevel 1 pause
