@echo off
echo ========================================
echo   RHANSOFT PRO - MASTER BUILD SYSTEM
echo ========================================
cd build

echo [1/3] Building GUI...
cmake --build . --config Release --target multiseat_gui
if %errorlevel% neq 0 exit /b %errorlevel%

echo [2/3] Building Service...
cmake --build . --config Release --target multiseat_service
if %errorlevel% neq 0 exit /b %errorlevel%

echo [3/3] Deploying to C:\multiseat_dist...
if not exist "C:\multiseat_dist" mkdir "C:\multiseat_dist"
copy /Y "apps\gui\Release\multiseat_gui.exe" "C:\multiseat_dist\"
copy /Y "apps\service\Release\multiseat_service.exe" "C:\multiseat_dist\"
copy /Y "..\logo-rhansoft.png" "C:\multiseat_dist\"

echo Running WindeployQT...
"C:\Qt\6.11.1\msvc2022_64\bin\windeployqt.exe" --compiler-runtime "C:\multiseat_dist\multiseat_gui.exe"

echo ========================================
echo   BUILD SELESAI! SIAP DISTRIBUSI.
echo ========================================
pause
