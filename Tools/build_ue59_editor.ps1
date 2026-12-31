# Builds SPACEWAREditor (UE 5.9.0) and executes all 6 UE 5.9 Automation Tests on DX12 GPU.
# Note: UE 5.9 SwarmInterface (Editor target) requires .NET Framework SDK >= 4.6.0 (NetFxSDK).
# Run this script once from an elevated (Administrator) PowerShell if NetFxSDK is not installed.

$ErrorActionPreference = "Stop"
$ProjectPath = Join-Path $PSScriptRoot "..\SPACEWAR.uproject" | Resolve-Path
$UE59Root = "$env:USERPROFILE\Epic Games\UE_5.9"

if (-not (Test-Path "C:\Program Files (x86)\Windows Kits\NETFXSDK")) {
    Write-Host "Installing Microsoft .NET Framework 4.8.1 Developer Pack (NetFxSDK)..." -ForegroundColor Yellow
    winget install --id Microsoft.DotNet.Framework.DeveloperPack_4 --accept-package-agreements --accept-source-agreements
}

Write-Host "Building SPACEWAREditor Win64 Development..." -ForegroundColor Cyan
& "$UE59Root\Engine\Build\BatchFiles\Build.bat" SPACEWAREditor Win64 Development -Project="$ProjectPath" -WaitMutex -FromMsBuild
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Generating Visual Studio project files..." -ForegroundColor Cyan
& "$UE59Root\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -projectfiles -project="$ProjectPath" -game -rocket -progress

$ReportDir = Join-Path $PSScriptRoot "..\build-msvc\ue59-dx12-report"
$LogFile = Join-Path $PSScriptRoot "..\build-msvc\ue59_dx12_gpu.log"
Write-Host "Running UE 5.9 DX12 GPU automation tests..." -ForegroundColor Cyan
& "$UE59Root\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$ProjectPath" -d3d12 -ExecCmds="Automation RunTests Spacewar; Quit" -unattended -nopause -nosplash -TestExit="Automation Test Queue Empty" -ReportExportPath="$ReportDir" -abslog="$LogFile"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Done! Report exported to: $ReportDir" -ForegroundColor Green
