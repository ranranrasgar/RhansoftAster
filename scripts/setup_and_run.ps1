#Requires -RunAsAdministrator
$ErrorActionPreference = "Stop"

$Root = Resolve-Path (Join-Path $PSScriptRoot "..")
$Release = Join-Path $Root "build\apps\gui\Release"
$Dist = "C:\multiseat_dist"

if (-not (Test-Path $Release)) {
    Write-Host "Build folder not found. Run: cmake --build build --config Release" -ForegroundColor Red
    exit 1
}

Write-Host "=== RyzeR Multiseat Setup ===" -ForegroundColor Cyan
Write-Host "Release dir: $Release"

Get-Process multiseat_service, multiseat_gui -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 400

Push-Location $Release

Write-Host "[1/4] Generating config.json from detected hardware..." -ForegroundColor Yellow
& ".\multiseat_service.exe" --auto-config --console
if (-not (Test-Path ".\config.json")) {
    Write-Host "FAILED: config.json was not created." -ForegroundColor Red
    Pop-Location
    exit 1
}
Get-Content ".\config.json" | Write-Host

Write-Host "[2/4] Starting multiseat_service..." -ForegroundColor Yellow
Start-Process -FilePath ".\multiseat_service.exe" -ArgumentList "--console" -WorkingDirectory $Release

Start-Sleep -Seconds 2
if (-not (Get-Process multiseat_service -ErrorAction SilentlyContinue)) {
    Write-Host "FAILED: service did not start." -ForegroundColor Red
    Pop-Location
    exit 1
}

if (Test-Path ".\logs\multiseat.log") {
    Write-Host "--- Service log ---" -ForegroundColor DarkGray
    Get-Content ".\logs\multiseat.log" -Tail 20
}

Write-Host "[3/4] Starting multiseat_gui..." -ForegroundColor Yellow
Start-Process -FilePath ".\multiseat_gui.exe" -WorkingDirectory $Release

Start-Sleep -Seconds 2
if (-not (Get-Process multiseat_gui -ErrorAction SilentlyContinue)) {
    Write-Host "WARNING: GUI may have failed (check Qt DLLs). Trying windeployqt..." -ForegroundColor Yellow
    $windeploy = Get-ChildItem -Path "C:\Qt" -Recurse -Filter "windeployqt.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($windeploy) {
        & $windeploy.FullName --no-compiler-runtime --no-translations ".\multiseat_gui.exe"
        Start-Process -FilePath ".\multiseat_gui.exe" -WorkingDirectory $Release
    }
}

Write-Host "[4/4] Copying to C:\multiseat_dist ..." -ForegroundColor Yellow
New-Item -ItemType Directory -Force -Path $Dist | Out-Null
Copy-Item -Force "$Release\*" $Dist -Recurse -ErrorAction SilentlyContinue

Pop-Location

Write-Host ""
Write-Host "DONE. Service + GUI should be running." -ForegroundColor Green
Write-Host "Folder: $Release"
Write-Host "Log:    $Release\logs\multiseat.log"
