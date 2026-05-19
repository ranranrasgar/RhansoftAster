@echo off
:: Jalankan RyzeR Multiseat (minta hak Administrator)
cd /d "%~dp0..\build\apps\gui\Release"
powershell -ExecutionPolicy Bypass -File "%~dp0setup_and_run.ps1"
pause
