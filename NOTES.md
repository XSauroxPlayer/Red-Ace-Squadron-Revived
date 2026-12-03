# Red Ace Squadron: porting notes

Red Ace Squadron (Small Rockets, 2003-2009), a WWI air combat game with single-player campaigns and online
multiplayer. Same engine as Master of the Skies: The Red Ace (RenderWare 3 + Small Rockets' "Dive"), so the port
starts from The Red Ace Revived's `ddraw.dll`.

## Versions found

| File | Installer | Client | Used |
| --- | --- | --- | --- |
| `sr-squadron-pro-demo-v01.exe` (17,042,589 or 17,037,304 bytes, same files) | NSIS, 2010 | `acenet_client_release.exe` 1.09, PE time stamp 0x49f85dc7, MD5 33037eb0681408dcbb59c8115642c926; menus say "v1.10 Pro" | yes |
| `Red Ace Squadron Pro Setup.exe` (16,833,754 bytes) | NSIS, 2006 | client from 2005 (0x42a6b4dd), needs a license key (srkey.exe) | no |
| `sr-squadron-demo-beta.exe` | InstallShield | beta | no |

1.09 needs no license: where 2005 showed "Registered to <name>" (`registername`), 1.09 prints the fixed string
`v%d.%02d Pro` (1, 10). Its license code (`LicenseName` / `LicenseCode` under `HKLM\Software\SmallRockets\<product>`,
checked by the game itself) is never read in our runs.

## The game

- `acenet_client_release.exe`, image base 0x400000, imports `ddraw.dll` (DirectDraw 4 + Direct3D 3 through RenderWare's
  D3D driver), `dinput.dll`, `dsound.dll`, `ws2_32` / `wininet` (multiplayer, GameSpy, key server).
- Menus are HTML pages laid out at 640x480 (`language/english/menus/*.html`); the game draws them at 640x480 and
  switches to the pilot's mode for missions.
- Files: settings `redace.ini` (graphics, controls), pilots `characters.ini` (one section per pilot, with
  `videowidth` / `videoheight`), logs `SopwithErrorLog.txt`, `divelog.txt`, all in the game folder.
- Registry: `RegCreateKeyExA(HKLM\Software\SmallRockets\Application\Squadron)` at start, then `machinegameid`
  (16 random bytes, REG_BINARY). On Windows 11 without admin rights the HKLM write fails (error 5).
- Sounds: the installer ships `sound\*.l3` (MP3) and converts them to `.wav` with `mpconv2.exe -dir sound -decompress`
  (Fiendish Games' converter, XAudio decoder inside; options from its table at 0x455080: `-help -dir -huff -recursive
  -language -decompress`). `-dir . -recursive` converts nothing. Without the `.wav` files the game crashed while
  loading `sound\BombRelease.wav` (call through a null vtable).
- Input: DirectInput keyboard and mouse (mouse cooperative level 0x5, exclusive + foreground). Typed text (pilot
  name) comes from `WM_CHAR`: the window procedure `FUN_004fc9a0` passes `WM_CHAR` and extended `WM_KEYDOWN` keys to
  the focused page.
- Window procedure: on `WM_ACTIVATE` it calls `ShowWindow` 3 (maximize) or 2 (minimize); `WM_GETMINMAXINFO` limits
  the window to the display mode size. With our borderless fullscreen window that made it 640x480 in the top left
  corner after the first focus change.

## Windows 11 with the system DirectDraw

The original hangs at start: no window shows; the log ends after the display mode enumeration (`run_test.ps1
-Original`, 15 s).

## The port

- `ddraw.dll` from The Red Ace Revived (DirectDraw 1/2/4, Direct3D 2/3 on a Direct3D 11 back end, CPU fallback).
- `registry.c`: the game's `Software\SmallRockets` keys (HKLM and HKCU) go to `registry.ini` in the game folder.
  Only the game's import table is hooked (RegOpenKeyExA, RegCreateKeyExA, RegQueryValueExA, RegSetValueExA,
  RegDeleteKeyA, RegDeleteValueA, RegCloseKey, RegEnumKeyExA); our handles are 0x5241f000 + 4 * slot.
- RenderWare lists its windowed mode 0 with the format of a primary surface made before any mode is set. Ours was
  16-bit, so the game's 16-bit fullscreen list got a second 640x480 that became the starting mode and shifted the
  indexes. That surface is now 32-bit, as the desktop of a real PC.
- Widescreen (`game.c`):
  - Video Options lists only 640x480, 800x600, 1024x768, 1280x1024 (`cmp eax, 0x500` / `cmp [esi+4], ebp`, then
    `jne` to an empty line): the `jne` at 0x43f3f8 and 0x43f401 (`0f 85 64 00 00 00`, `0f 85 5b 00 00 00`) become
    NOPs, so every mode we offer is a link. Our list: the 4:3 sizes up to the monitor, the monitor's shape at 480,
    600 and 768 lines, the monitor's size.
  - A new pilot's mode is 800x600 (`push 0x320` at 0x43b2da when the pilot is made, `mov [esp+24h], 0x320` at
    0x437c15 when a pilot has none): on a monitor wider than 4:3 both become the monitor's shape 600 lines high
    (1432x600 on 3440x1440). The 3D widens its view by itself (Hor+); gauges keep their pixel size.
  - Menus: the game sets 640x480 at start (`push 0x1e0; push 0x280` at 0x401bd5) and after a mission (at 0x43c2be);
    with `menus=wide` both ask for the wide 600-line mode and the game stretches its 640x480 pages over it (clicks
    stay in page coordinates).
- Menus' frame rate (`gpu.c`): every menu frame the game locks its 3D picture (the flying planes) to draw the page
  over it. At 3x that was a 4296x1800 read back from the GPU and averaged down on the CPU, then uploaded again: about
  25 frames a second in the wide menus. A picture read back 10 times in a row (every frame or every other, since Flip
  swaps the two buffers) is drawn at the mode's size, which the lock brings it down to anyway; after 30 frames
  without a read back it is drawn at 3x again. Menus now 60 fps, flight unchanged. The stats line in the log counts
  GPU read backs and uploads.
- Window (`present.c`): the game's `MoveWindow` / `SetWindowLongA` (style) / `SetWindowPos` on its window are
  ignored, maximize becomes restore, minimize is skipped in window mode, `WM_GETMINMAXINFO` goes to
  `DefWindowProcA`.
- Tests (`input.c`): scripted keys also go to the buffered keyboard data and are posted as `WM_KEYDOWN` / `WM_KEYUP`
  from a timer thread (TranslateMessage makes the `WM_CHAR`).

## Tests

`pwsh -File tools/run_test.ps1 -Seconds 45 -FrameShots 5 -Keys "..."`, then `python tools/grid.py first count cols`
puts the frame shots in `scratch/grid.png`. Mouse positions are in the menus' 640x480 coordinates. From a fresh
`characters.ini` into Allied mission 1:
`8:P 8.5:I 9:L 9.5:O 10:T 11:Enter` (pilot name), `14:MouseTo=224,287 15:Click` (face), `19:MouseTo=60,133 20:Click`
(Missions), `23:MouseTo=221,261 24:Click` (Allied mission 1), `28:MouseTo=528,400 29:Click` (Fly Mission; flight at
~31 s). Options: `60,301`; its Video Modes list starts at `327,333`, 14 lines apart; the confirm link of a new mode is
at `317,248`. Quit: `60,343`.
