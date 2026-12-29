# RetroLaunch architecture

## Native executable model

`RetroLaunch.exe` is a 32-bit C99 Win32 application. Its UI thread creates and owns the main window. Worker queues perform filesystem, network, extraction, Java discovery, and process operations.

## Core modules

| Module | Responsibility |
|---|---|
| `platform` | Storage paths, UTF-8/UTF-16 boundaries, secure randomness, timed operations |
| `profiles` | Profile validation, offline UUID, profile persistence |
| `minecraft` | Manifest/version metadata, rules, argument substitution |
| `download` | HTTPS download, cache validation, ZIP safety |
| `java` | Java discovery, architecture and major-version checks |
| `f2f` | Identity, codes, Noise, KCP, UDP, loopback proxies |
| `ui` | Native Win32 UI and localization |

## Threading

Only the UI thread touches window state. Worker operations return bounded result records. The application uses Win32 events and critical sections; no Vista-only synchronization API is required.

## Storage

Portable mode is rooted beside the executable and never silently falls back to AppData. Installed mode stores mutable data under `APPDATA`.

## Handoff layout

The public integration header is `include/retrolaunch.h`. Each implementation
area also has a local interface header:

- `src/platform/platform.h`
- `src/profiles/profile.h`
- `src/minecraft/minecraft.h`
- `src/download/download.h`
- `src/java/java.h`
- `src/ui/ui.h`
- `src/f2f/f2f.h`

Tests are separated into `tests/unit`, `tests/integration`, and
`tests/fixtures`. Production modules must not contain test-only behavior.
