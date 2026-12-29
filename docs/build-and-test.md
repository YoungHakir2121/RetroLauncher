# Build and Test

## Host-independent checks

```sh
make clean
make test
python3 -m py_compile tools/verify-pe.py tools/verify-instruction-set.py
```

## Windows cross-build

The exact pinned i686 MinGW-w64/MSVCRT toolchain is not available locally.
When the environment provides it, run:

```sh
tools/build-launcher.sh
```

The script requires `i686-w64-mingw32-gcc` and writes `build/RetroLaunch.exe`.
It then runs the PE and decoder-aware instruction audits.

## NSIS installer

On Windows with a pinned NSIS toolchain:

```bat
tools\build-installer.bat
```

This produces `dist\RetroLaunch-Setup-1.0.0.exe` when `build\RetroLaunch.exe`
exists. Installer and uninstaller validation on real Windows remains pending.
