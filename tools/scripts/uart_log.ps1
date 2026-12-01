# Capture the test firmware's UART report (38400 8N1) until one full report arrives.
#   powershell -File uart_log.ps1 -Port COM8 [-Minutes 10]
param([string]$Port = 'COM8', [int]$Minutes = 10, [string]$Log = "$PSScriptRoot\uart.log")

$p = New-Object System.IO.Ports.SerialPort $Port, 38400, 'None', 8, 'One'
$p.DtrEnable = $false
$p.RtsEnable = $false
$p.Open()
$buf = ''
Set-Content -Path $Log -Value '' -NoNewline
$deadline = (Get-Date).AddMinutes($Minutes)
try {
    while ((Get-Date) -lt $deadline) {
        $s = $p.ReadExisting()
        if ($s) { $buf += $s; Add-Content -Path $Log -Value $s -NoNewline }
        if ($buf -match '(?s)=== JKIT TFT TEST ===.*TOUCH : [^\r\n]*\r?\n') {
            Start-Sleep -Milliseconds 400
            $s = $p.ReadExisting(); if ($s) { Add-Content -Path $Log -Value $s -NoNewline }
            break
        }
        Start-Sleep -Milliseconds 100
    }
} finally {
    $p.Close()
}
Get-Content $Log
