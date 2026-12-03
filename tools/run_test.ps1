# Runs acenet_client_release.exe from game/ for a few seconds with the full wrapper log, closes it and prints what happened.
# Usage: powershell -File tools/run_test.ps1 [-Seconds 20] [-GameArgs ""] [-FrameShots 5]
#        [-Keys "8:Enter 12:Esc"] [-Level 2]
#   -FrameShots n  the wrapper saves the frame it shows every n seconds in game\shots
#   -Keys          "second:key[+ms] ..." keys the game sees (key names of [keys] in RedAceSquadronRevived.ini: Esc Enter
#                  Space Up Down Left Right LCtrl LAlt LShift Tab F1..F12 A..Z 0..9; ESC CTRL ALT SHIFT work too);
#                  +ms holds the key that long (default 150); KEY~KEY presses them together (ALT~F4);
#                  MouseTo=x,y moves the game's pointer (640x480 screen), Click presses the left button;
#                  CLOSE sends WM_CLOSE to the window (the close button)
#   -Level 3       also logs every file the game opens
#   -Screens n     also saves the whole desktop (what the monitor shows) every n s to scratch\screens
#   -Original      runs with the system's DirectDraw (the logger build, wrapper\build\logger) for A/B comparisons;
#                  our ddraw.dll is put back afterwards
#   -Game dir      runs the game in another folder (e.g. a copy of dist\Red Ace Squadron) instead of game\

param([int]$Seconds = 20, [string]$GameArgs = "", [int]$FrameShots = 0, [string]$Keys = "",
      [int]$Level = 2, [int]$Screens = 0, [switch]$Original, [string]$Game = "")

$root = Split-Path -Parent $PSScriptRoot
$game = if ($Game) { (Resolve-Path $Game).Path } else { Join-Path $root "game" }
$exe = Join-Path $game "acenet_client_release.exe"
$env:RAW_LOG_LEVEL = $Level
$env:RAW_BACKGROUND_INPUT = 1
if ($FrameShots) { $env:RAW_SHOTS = $FrameShots; Remove-Item (Join-Path $game "shots") -Recurse -ErrorAction SilentlyContinue }
Remove-Item (Join-Path $game "ddraw_log.txt") -ErrorAction SilentlyContinue

# Keys and mouse go to the game through the wrapper (RAW_TEST_KEYS): nothing is typed into other windows, and the
# real keyboard and mouse are ignored by the game during the test. CLOSE is sent by this script as WM_CLOSE to the game window.
$alias = @{ ESC = "Esc"; CTRL = "LCtrl"; ALT = "LAlt"; SHIFT = "LShift" }
$scripted = @(); $closes = @()
foreach ($k in ($Keys -split " " | Where-Object { $_ })) {
    $at, $key = $k -split ":", 2
    if ($key -eq "CLOSE") { $closes += [int]$at; continue }
    $names, $hold = $key -split "\+", 2
    $names = ($names -split "~" | ForEach-Object { if ($alias[$_.ToUpper()]) { $alias[$_.ToUpper()] } else { $_ } }) -join "~"
    $scripted += "${at}:$names" + $(if ($hold) { "+$hold" } else { "" })
}
$env:RAW_TEST_KEYS = $scripted -join " "
if (-not $env:RAW_TEST_KEYS) { Remove-Item Env:RAW_TEST_KEYS -ErrorAction SilentlyContinue }
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class GameWindow {
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutA(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint ms, out IntPtr r);
    public static void Close(IntPtr h) { IntPtr r; SendMessageTimeoutA(h, 0x10, IntPtr.Zero, IntPtr.Zero, 0, 5000, out r); }
}
"@
$ours = Join-Path $game "ddraw.dll"
if ($Original) {
    Copy-Item $ours (Join-Path $root "scratch\ddraw.ours.dll") -Force
    Copy-Item (Join-Path $root "wrapper\build\logger\Release\ddraw.dll") $ours -Force
}
$t0 = Get-Date
$start = @{ FilePath = $exe; WorkingDirectory = $game; PassThru = $true }
if ($GameArgs) { $start.ArgumentList = $GameArgs }
$p = Start-Process @start
if ($scripted) { Write-Output "keys: $env:RAW_TEST_KEYS" }
foreach ($at in $closes) {
    $left = $at * 1000 - ((Get-Date) - $t0).TotalMilliseconds
    if ($left -gt 0 -and $p.WaitForExit([int]$left)) { break }
    $p.Refresh(); [GameWindow]::Close($p.MainWindowHandle)
    Write-Output "sent CLOSE at $at s"
}
if ($Screens) {
    Add-Type -AssemblyName System.Drawing, System.Windows.Forms
    $screen_dir = Join-Path $root "scratch\screens"
    Remove-Item $screen_dir -Recurse -ErrorAction SilentlyContinue; New-Item -ItemType Directory $screen_dir -Force | Out-Null
    while (-not $p.WaitForExit([int][Math]::Min($Screens * 1000, [Math]::Max(0, $Seconds * 1000 - ((Get-Date) - $t0).TotalMilliseconds)))) {
        $ms = [int]((Get-Date) - $t0).TotalMilliseconds
        if ($ms -ge $Seconds * 1000) { break }
        $b = [System.Windows.Forms.SystemInformation]::VirtualScreen
        $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.CopyFromScreen($b.Left, $b.Top, 0, 0, $bmp.Size)
        $bmp.Save((Join-Path $screen_dir ("{0:d6}.png" -f $ms)), [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose()
    }
}
$p.WaitForExit([Math]::Max(0, $Seconds * 1000 - ((Get-Date) - $t0).TotalMilliseconds)) | Out-Null
if ($p.HasExited) { Write-Output ("game exited after {0:n1}s with code 0x{1:X8}" -f ((Get-Date) - $t0).TotalSeconds, $p.ExitCode) }
else { Write-Output "game still running after $Seconds s: closing it"; Stop-Process -Id $p.Id -Force }
Start-Sleep -Seconds 1
if ($Original) { Copy-Item (Join-Path $root "scratch\ddraw.ours.dll") $ours -Force }
Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Id = 1000; StartTime = $t0 } -ErrorAction SilentlyContinue |
    Where-Object { $_.Message -match 'acenet_client' } | ForEach-Object { "WER: " + (($_.Message -split "`n")[0..4] -join " | ") }
