# Flash a hex as soon as the onboard programmer answers (UART switch -> PIC),
# then log several cold boots (switch -> AVR, unplug/replug USB).
#   powershell -File tools\scripts\flash_then_boots.ps1 [-Port COM8] [-Hex build\firmware.hex]
param([string]$Port = 'COM8', [int]$Minutes = 20, [int]$Boots = 4,
      [string]$Hex = "$PSScriptRoot\..\..\build\firmware.hex")

$Hex = (Resolve-Path $Hex).Path
$avrdude = "$env:USERPROFILE\scoop\shims\avrdude.exe"
$deadline = (Get-Date).AddMinutes($Minutes)
$flashed = $false
while (-not $flashed -and (Get-Date) -lt $deadline) {
    $out = & $avrdude -c stk500v2 -P $Port -b 115200 -p m128 -U "flash:w:${Hex}:i" 2>&1 | Out-String
    if ($LASTEXITCODE -eq 0 -and $out -match 'verified') { $flashed = $true } else { Start-Sleep -Seconds 2 }
}
if (-not $flashed) { "FLASH TIMEOUT"; exit 1 }
"FLASH OK $(Get-Date -Format HH:mm:ss)"
$left = [int][Math]::Max(1, ($deadline - (Get-Date)).TotalMinutes)
& "$PSScriptRoot\capture_boots.ps1" -Port $Port -Minutes $left -Boots $Boots
