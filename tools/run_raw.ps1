# Runs game\acenet_client_release.exe for a few seconds, takes full-screen screenshots, then closes it.
# Usage: pwsh -File tools/run_raw.ps1 [-Seconds 20] [-Every 4] [-Out scratch\shots]
param([int]$Seconds = 20, [int]$Every = 4, [string]$Out = "scratch\shots", [string]$Exe = "acenet_client_release.exe")
$root = Split-Path -Parent $PSScriptRoot
$game = Join-Path $root "game"
$out = Join-Path $root $Out
Remove-Item $out -Recurse -ErrorAction SilentlyContinue; New-Item -ItemType Directory $out | Out-Null
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
function Save-Screen($path) {
    $b = [System.Windows.Forms.SystemInformation]::VirtualScreen
    $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($b.Left, $b.Top, 0, 0, $bmp.Size)
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose()
}
$t0 = Get-Date
$p = Start-Process -FilePath (Join-Path $game $Exe) -WorkingDirectory $game -PassThru
$n = 0
while (((Get-Date) - $t0).TotalSeconds -lt $Seconds) {
    if ($p.WaitForExit($Every * 1000)) { break }
    $n++; Save-Screen (Join-Path $out ("shot{0:d2}.png" -f $n))
}
if ($p.HasExited) { Write-Output ("exited after {0:n1}s code 0x{1:X8}" -f ((Get-Date) - $t0).TotalSeconds, $p.ExitCode) }
else { Write-Output "still running after $Seconds s: killing"; Stop-Process -Id $p.Id -Force }
Start-Sleep 1
Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Id = 1000; StartTime = $t0 } -ErrorAction SilentlyContinue |
    ForEach-Object { "WER: " + (($_.Message -split "`n")[0..4] -join " | ") }
