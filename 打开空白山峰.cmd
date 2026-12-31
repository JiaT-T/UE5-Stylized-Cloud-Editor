@echo off
python "%~dp0Tests\g3.py" open --map G3_C
if errorlevel 1 pause
