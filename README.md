# Red Ace Squadron Revived

*[Leggi in italiano](README.it.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![Allied mission 1 in 21:9 at 3440x1440](docs/screenshot.png)

**Red Ace Squadron** (Small Rockets), the WWI air combat game, running on Windows 10 and 11. The game was made for
DirectDraw and Direct3D 6 on Windows 98/XP; on Windows 11 it does not even open its window. This project gives it a
new `ddraw.dll`: DirectDraw and Direct3D, written from scratch, that draws the game's 3D with Direct3D 11 at the
resolution of your monitor, in widescreen too.

The game itself is unchanged on disk. The fix is a DLL next to `acenet_client_release.exe` and a settings file;
Windows loads the DLL with the game, so you start the game as always.

## Play

1. Download `RedAceSquadron-Revived.zip` from the [Releases](../../releases) page and unzip it.
2. Run `Red Ace Squadron\acenet_client_release.exe`.

You don't need to install anything, and no license key: this is version 1.09 ("v1.10 Pro"), which has none. The game
runs in a borderless full-screen window scaled to your monitor, without changing the screen resolution.

Type a pilot name, pick a face, then **Missions**: two campaigns (Allied and Central Powers) and three training
missions.

**Widescreen:** a new pilot flies in your monitor's shape, 600 lines high (1432x600 on a 3440x1440 monitor); the 3D is
drawn at your monitor's resolution in any case. Options > Video Modes changes it for the current pilot: the 480-line
mode makes the gauges and the map larger, 800x600 gives the original 4:3 picture. The menus run in the same wide mode
and the game stretches its 640x480 pages over it; `menus=4:3` in the settings keeps them 640x480.

Controls: the mouse flies the plane (left button machine guns, right button rockets or bombs), Shift / Ctrl (or `.` /
`,`) throttle, Space boost, the arrows move the camera. Every action can be changed in Options.

## What it fixes

- **It starts.** With Windows' own DirectDraw the game hangs at start without showing a window.
- **Graphics.** The new `ddraw.dll` implements what the game uses from DirectDraw 4 and Direct3D 6 (and the older
  interfaces). The 3D is drawn by the graphics card at the size it has on screen or above (1432x600 on a 1440p monitor
  is drawn at 4296x1800 and scaled down); a software renderer stays as a fallback.
- **Widescreen.** The game's 3D already widens its view with the screen; the Video Modes list offered only four 4:3
  modes, new pilots started at 800x600 and the menus ran at 640x480. Our DirectDraw offers modes with your monitor's
  shape, all of them can be picked, new pilots start in one and the menus fill the screen.
- **Full screen.** The game fills the monitor as a borderless window and stays in front. The game used to shrink its
  window to the display mode's size when it got the focus back; it now keeps the full screen.
- **Registry.** The game writes a machine id under `HKEY_LOCAL_MACHINE`, which Windows 10/11 refuses to normal users.
  The port keeps the game's registry keys in `registry.ini` in the game folder.
- **Sounds.** The installer converted the sounds from MP3 when it ran; the release ships them converted, with the
  game's own converter.
- **The mouse.** The game took the mouse in exclusive mode, which freezes the cursor on Windows 11.
- **Frame rate.** At most 60 frames a second, as in The Red Ace port (same engine), where the mouse flight controls
  went out of step above 60.

Multiplayer needs Small Rockets' servers, which are gone. `acenet_server_release.exe` (with `modem.bat`) can still
host a game; this port does not change it and it has not been tested.

## Settings

`RedAceSquadronRevived.ini`, next to the game:

| Section | Key | Values (default first) | Effect |
| --- | --- | --- | --- |
| `[display]` | `mode` | `fullscreen`, `window` | fullscreen is a borderless window scaled to the monitor |
| `[display]` | `menus` | `wide`, `4:3` | menus stretched over the screen in the monitor's shape, or 640x480 as in the original |
| `[display]` | `topmost` | `1`, `0` | keep the game window above other windows |
| `[display]` | `filter` | `sharp`, `smooth` | scaling of the 2D picture (menus, gauges) |
| `[display]` | `integer_scale` | `0`, `1` | 1 = scale the picture by whole numbers only |
| `[display]` | `render_scale` | `0`, `1`..`8` | 3D resolution: 0 = as high as the screen allows, 1 = the game's mode, n = n times |
| `[display]` | `renderer` | `gpu`, `cpu` | Direct3D 11, or the software renderer if the graphics card gives trouble |
| `[display]` | `fill_cracks` | `1`, `0` | close the thin gaps between polygons that show at high resolution |
| `[display]` | `max_fps` | `60`, *n*, `0` | most frames a second; 0 = the monitor's refresh rate |
| `[mouse]` | `capture` | `auto`, `on`, `off` | keep the cursor in the game (auto = in fullscreen only) |
| `[debug]` | `log` | `1`, `0`, `2` | `ddraw_log.txt`: 0 none, 1 problems, 2 everything |
| `[keys]` | *GameKey* | *YourKey*`, `*YourKey*... | remap keys, e.g. `Space = LCtrl, Enter`; names as in `wrapper\src\input.c` |

The game's own settings (draw distance, details, sound, controls) are in `redace.ini`, the pilots and their video
mode in `characters.ini`; both are changed from the game's Options.

In full screen, if the game window loses the focus (Alt+Tab), the game minimizes itself, as it always did; click it in
the taskbar.

## Building

Needs Python 3 (with Pillow for `tools\grid.py` and `capstone` for `tools\disasm.py` only), 7-Zip and Visual Studio
2022 with C++. The game is not in this repository: `tools\build.py` takes the 1.09 installer,
`sr-squadron-pro-demo-v01.exe` (its `acenet_client_release.exe` has MD5 `33037eb0681408dcbb59c8115642c926`), or a RAR
holding it, or an installed game folder, and unpacks it with 7-Zip without running it. Without `-Src` / `--src`
it looks for the installer (or a RAR) in the project folder.

```
powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1 -Src "path\to\sr-squadron-pro-demo-v01.exe"
```

It runs `build.bat` (the DLL), `tools\build.py` (the game folder, with the sounds converted as the installer did and
without the installer's own files), then writes `dist\Red Ace Squadron\` and `dist\RedAceSquadron-Revived.zip`. For
development, `python tools\build.py --src ...` makes `game\` and `build.bat` puts the DLL in it.

| Path | Contents |
| --- | --- |
| `wrapper\src\` | the `ddraw.dll` sources (C); `game.c` holds the game patches, `registry.c` the registry in an ini |
| `wrapper\RedAceSquadronRevived.ini` | the default settings |
| `tools\` | `build.py`, `make_dist.ps1`, `run_test.ps1` (automated test runs), `grid.py` (test frames side by side), `run_raw.ps1`, `disasm.py`, `fn.py`, `ghidra\` export script |
| `NOTES.md` | how the game and the port work, and the findings behind each fix |

`wrapper\build\logger\Release\ddraw.dll` is a second DLL with the same name: a diagnostic proxy that logs every
DirectDraw / Direct3D call and passes it to the system's DirectDraw (`run_test.ps1 -Original` uses it).

## Testing

`tools\run_test.ps1` starts the game, plays scripted keys and mouse moves at given seconds, closes it and prints what
happened. The real keyboard and mouse are ignored during the test. Mouse positions are in the menus' 640x480
coordinates. From a new pilot into the first Allied mission:

```
powershell -File tools/run_test.ps1 -Seconds 45 -FrameShots 5 -Keys "8:P 8.5:I 9:L 9.5:O 10:T 11:Enter 14:MouseTo=224,287 15:Click 19:MouseTo=60,133 20:Click 23:MouseTo=221,261 24:Click 28:MouseTo=528,400 29:Click"
python tools/grid.py 0 9 3
```

Environment variables read by `ddraw.dll`:

| Variable | Effect |
| --- | --- |
| `RAW_LOG_LEVEL=n` | log level, overrides `[debug] log` (3 also logs every file opened) |
| `RAW_LOG=path` | log file instead of `ddraw_log.txt` |
| `RAW_BACKGROUND_INPUT=1` | keyboard and mouse input also when the window is not in front |
| `RAW_TEST_KEYS=...` | scripted keys and mouse (see `wrapper\src\input.c`) |
| `RAW_SHOTS=n` | save the game's frame every n seconds in `shots\` |
| `RAW_DUMP_FRAME=n` / `key` / `t<ms>` | write every 3D draw of frame n (or after F12, or after ms) to `dump_frame.txt` |
| `RAW_TEST_CLOSE_AT=s` | close the window after s seconds, as Alt+F4 does |

## License

The code in this repository is under the [MIT License](LICENSE). Red Ace Squadron and its data belong to their rights
holders.

## Support

This project is free. If it is useful to you, you can [buy me a coffee on Ko-fi](https://ko-fi.com/xsauroxplayer).
