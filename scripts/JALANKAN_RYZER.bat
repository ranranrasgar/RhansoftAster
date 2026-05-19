@echo off
title RyzeR Multiseat
cd /d "C:\multiseat_dist"

echo ============================================
echo   RyzeR Multiseat - C:\multiseat_dist
echo ============================================
echo.

net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Meminta hak Administrator...
    powershell -Command "Start-Process '%~f0' -Verb RunAs"
    exit /b
)

echo [1] Generate config.json dari hardware...
multiseat_service.exe --auto-config --console

echo [2] Start service...
taskkill /F /IM multiseat_service.exe >nul 2>&1
timeout /t 1 /nobreak >nul
start "RyzeR Service" /D "C:\multiseat_dist" multiseat_service.exe --console

timeout /t 2 /nobreak >nul

echo [3] Start GUI...
start "" /D "C:\multiseat_dist" multiseat_gui.exe

echo.
echo.
echo PENTING (seperti ASTER):
echo - Buat akun Windows: Ryzer_WS2, Ryzer_WS3, Ryzer_WS4
echo - Isi di Settings GUI, lalu TERAPKAN PENGATURAN
echo - Login di layar monitor WS2-WS4
echo.
echo Selesai. Log: C:\multiseat_dist\logs\multiseat.log
pause
