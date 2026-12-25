param(
    [string]$Port = "",
    [switch]$CompileOnly,
    [switch]$Monitor
)

$ErrorActionPreference = "Stop"
$SketchDir = Split-Path -Parent $MyInvocation.MyCommand.Path

# Support direct PlatformIO CLI ('pio') or automatic uv tool runner ('uv')
$PioCmd = Get-Command pio -ErrorAction SilentlyContinue
$UvCmd  = Get-Command uv -ErrorAction SilentlyContinue
if (-not $UvCmd -and (Test-Path "$env:LOCALAPPDATA\hermes\bin\uv.exe")) {
    $UvExe = "$env:LOCALAPPDATA\hermes\bin\uv.exe"
} elseif ($UvCmd) {
    $UvExe = $UvCmd.Source
} else {
    $UvExe = $null
}

function Invoke-Pio {
    param([string[]]$PioArgs)
    if ($PioCmd) {
        & $PioCmd.Source @PioArgs
    } elseif ($UvExe) {
        & $UvExe tool run --from platformio pio @PioArgs
    } else {
        throw "Neither 'pio' (PlatformIO) nor 'uv' was found on PATH. Install PlatformIO or uv first."
    }
}

Write-Host "=== Building Pit Boss TTGO T-Display (16MB) Firmware ===" -ForegroundColor Cyan
Invoke-Pio @("run", "-d", $SketchDir)
if ($LASTEXITCODE -ne 0) {
    throw "Firmware build failed with exit code $LASTEXITCODE"
}

$BinPath = Join-Path $SketchDir ".pio\build\ttgo-t-display-16mb\firmware.bin"
Write-Host "Build succeeded! OTA / Flash binary: $BinPath" -ForegroundColor Green

if ($CompileOnly) {
    return
}

if (-not $Port) {
    Write-Host "`nDetected Serial Devices:" -ForegroundColor Yellow
    Invoke-Pio @("device", "list", "--serial")
    Write-Host "`nPlug in a TTGO T-Display via USB-C and run:" -ForegroundColor Cyan
    Write-Host "  .\flash.ps1 -Port COMx" -ForegroundColor White
    return
}

Write-Host "`n=== Flashing TTGO T-Display (16MB) on $Port ===" -ForegroundColor Cyan
Invoke-Pio @("run", "-d", $SketchDir, "-t", "upload", "--upload-port", $Port)
if ($LASTEXITCODE -ne 0) {
    throw "Upload to $Port failed!"
}
Write-Host "Successfully flashed $Port!" -ForegroundColor Green

if ($Monitor) {
    Invoke-Pio @("device", "monitor", "-p", $Port, "-b", "115200")
}
