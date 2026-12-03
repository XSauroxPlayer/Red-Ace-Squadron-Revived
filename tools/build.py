"""Builds the game folder from the Red Ace Squadron 1.09 installer, without running it.

Usage: python tools/build.py [--src sr-squadron-pro-demo-v01.exe | --src "Red Ace Squadron.rar" | --src installed\\folder]
                             [--out game]

The installer (NSIS, "sr-squadron-pro-demo-v01.exe", 17 MB, client acenet_client_release.exe 1.09) is opened with
7-Zip, also from inside the RAR it came in. Like the installer, the sounds (sound\\*.l3, MP3) are decompressed to
.wav with the game's own mpconv2.exe. Left out: the installer's plug-in folder, the uninstaller, the license manager
srkey.exe (1.09 needs no key), the converter and the .l3 sources once converted, and the error log shipped with it.
The port's own files (ddraw.dll, RedAceSquadronRevived.ini) are copied by build.bat / tools/make_dist.ps1.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE = 'acenet_client_release.exe'
EXE_MD5 = '33037eb0681408dcbb59c8115642c926'   # 1.09, PE time stamp 0x49f85dc7 (menus say "v1.10 Pro")
INSTALLER = 'sr-squadron-pro-demo-v01.exe'
SKIP_DIRS = {'game', 'dist', 'scratch', 'decomp', 'ghidra_project', 'wrapper', '.git'}
LEFT_OUT = {'$pluginsdir', 'uninstall.exe', 'srkey.exe', 'sopwitherrorlog.txt'}
SEVEN_ZIP = Path(os.environ.get('ProgramFiles', r'C:\Program Files')) / '7-Zip' / '7z.exe'


def default_source():
    """the installer, or a RAR holding it, anywhere in the project folder (outside our own folders)"""
    found = [p for p in ROOT.rglob('*') if p.is_file() and not SKIP_DIRS & {d.lower() for d in p.relative_to(ROOT).parts}
             and (p.name.lower() == INSTALLER or p.suffix.lower() == '.rar')]
    found.sort(key=lambda p: (p.suffix.lower() == '.rar', len(p.parts)))
    return found[0] if found else None


def seven_zip(*args):
    if not SEVEN_ZIP.is_file():
        sys.exit(f'7-Zip not found: {SEVEN_ZIP}')
    subprocess.run([str(SEVEN_ZIP), *args], check=True, stdout=subprocess.DEVNULL)


def unpack(src, tmp):
    """The installed files: from a folder as it is, from the installer or a RAR holding it through 7-Zip."""
    if src.is_dir():
        return src
    if src.suffix.lower() == '.rar':
        seven_zip('e', '-y', f'-o{tmp / "rar"}', str(src), f'-i!*{INSTALLER}', '-r')
        found = list((tmp / 'rar').glob(INSTALLER))
        if not found:
            sys.exit(f'{src}: no {INSTALLER} inside')
        src = found[0]
    seven_zip('x', '-y', f'-o{tmp / "game"}', str(src))
    return tmp / 'game'


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--src', type=Path, help=f'{INSTALLER}, the RAR holding it, or an installed game folder')
    ap.add_argument('--out', type=Path, default=ROOT / 'game', help='the game folder to write')
    args = ap.parse_args()

    src = args.src or default_source()
    if not src or not src.exists():
        sys.exit(f'installer not found: give it with --src ({INSTALLER})')
    if args.out.exists():
        sys.exit(f'{args.out} exists: remove it first')

    with tempfile.TemporaryDirectory(dir=ROOT / 'scratch' if (ROOT / 'scratch').is_dir() else None) as t:
        files = unpack(src, Path(t))
        exe = files / EXE
        if not exe.is_file():
            sys.exit(f'{src}: {EXE} not found')
        md5 = hashlib.md5(exe.read_bytes()).hexdigest()
        if md5 != EXE_MD5:
            sys.exit(f'{exe}: not Red Ace Squadron 1.09 (MD5 {md5})')

        shutil.copytree(files, args.out, ignore=lambda d, names: [n for n in names if n.lower() in LEFT_OUT])

    # what the installer does after copying: the sounds from MP3 (.l3) to .wav, with the game's own converter
    sound = args.out / 'sound'
    subprocess.run([str(args.out / 'mpconv2.exe'), '-dir', 'sound', '-decompress'], cwd=args.out, check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    sources = list(sound.glob('*.l3'))
    missing = [f.name for f in sources if not f.with_suffix('.wav').is_file()]
    if missing:
        sys.exit(f'mpconv2 did not convert: {", ".join(missing)}')
    for f in sources:
        f.unlink()
    (args.out / 'mpconv2.exe').unlink()

    all_files = [f for f in args.out.rglob('*') if f.is_file()]
    size = sum(f.stat().st_size for f in all_files)
    print(f'{args.out}: {len(all_files)} files, {size / 2**20:.0f} MB ({len(sources)} sounds converted)')


if __name__ == '__main__':
    main()
