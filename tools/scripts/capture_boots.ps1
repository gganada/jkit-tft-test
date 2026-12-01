# Log the TRY/BOOT lines of several cold boots (unplug/replug USB with the UART switch at AVR).
param([string]$Port = 'COM8', [int]$Minutes = 8, [int]$Boots = 4, [string]$Log = "$PSScriptRoot\boots.log")

Set-Content -Path $Log -Value '' -Encoding utf8
$deadline = (Get-Date).AddMinutes($Minutes)
$sp = $null; $cur = ''; $seen = 0
while ((Get-Date) -lt $deadline -and $seen -lt $Boots) {
    if (-not $sp) {
        try {
            $sp = New-Object System.IO.Ports.SerialPort $Port, 38400, 'None', 8, 'One'
            $sp.DtrEnable = $false; $sp.RtsEnable = $false
            $sp.Open(); $cur = ''
            Add-Content $Log "[port opened $(Get-Date -Format HH:mm:ss)]" -Encoding utf8
        } catch { $sp = $null; Start-Sleep -Milliseconds 200; continue }
    }
    try { $cur += $sp.ReadExisting() }
    catch { try { $sp.Close() } catch {}; $sp = $null; Add-Content $Log "[port lost $(Get-Date -Format HH:mm:ss)]" -Encoding utf8; continue }
    if ($cur -match '(?s)BOOT  : [^\r\n]*\r?\n(?:TRY [^\r\n]*\r?\n)+') {
        $seen++
        Add-Content $Log ("boot #$seen`r`n" + ($Matches[0].Trim())) -Encoding utf8
        try { $sp.Close() } catch {}; $sp = $null
        while ((Get-Date) -lt $deadline) {        # wait for the replug (port disappears)
            if (-not ([System.IO.Ports.SerialPort]::GetPortNames() -contains $Port)) { break }
            Start-Sleep -Milliseconds 200
        }
    }
    Start-Sleep -Milliseconds 50
}
if ($sp) { try { $sp.Close() } catch {} }
Get-Content $Log
