# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build

```bash
# MinGW-w64 (gcc)
gcc -o demo.exe demo.c glass_ui.c -lgdi32 -ldwmapi -lcomctl32 -O2 -Wall -mwindows -municode

# MSVC
cl /nologo /O2 /W3 demo.c glass_ui.c /Fe:demo.exe /link user32.lib gdi32.lib dwmapi.lib comctl32.lib
```

Or run `build.bat` — it auto-detects gcc or cl in PATH.

Compile the library alone (no demo):
```bash
# MinGW
gcc -c glass_ui.c -o glass_ui.o -O2 -Wall
# MSVC
cl /c glass_ui.c
```

There are no tests, linters, or other tooling. The demo app is the test harness.

## Architecture

**`glass_ui.h` / `glass_ui.c`** — Single-header C library providing modern Windows UI effects for Win32 applications. Exposes a flat C API with 10 public functions. Link against `dwmapi.lib`.

Effect rendering uses two different backends:
- **DWM/DWM-composition** for GPU-composited effects (Acrylic, Mica, Blur) — uses `DwmSetWindowAttribute`, `DwmEnableBlurBehindWindow`, and the undocumented `SetWindowCompositionAttribute` with `ACCENT_POLICY` for acrylic
- **CPU box blur** for Frosted Glass (`GlassUI_CreateFrostedBackground`) — captures screen behind the window via `BitBlt`, does a separable horizontal+vertical box blur over the pixel buffer, blends with tint, returns an `HBITMAP` for the caller to use with `UpdateLayeredWindow`

Effects are feature-gated by Windows build number (fetched via `RtlGetVersion` from ntdll to avoid `GetVersionEx` lies):
- Build ≥ 17134 (Win10 1803): Acrylic effects
- Build ≥ 22000 (Win11 21H2): Mica
- Build ≥ 22621 (Win11 22H2): Mica Alt
- Build ≥ 17763 (Win10 1809): Dark mode support

Per-window effect state is tracked via `SetProp`/`GetProp` with atom strings (not a hash table — each window stores its own effect enum).

**`demo.c`** — Interactive Win32 demo app. Single window with:
- 8 clickable buttons and keyboard shortcuts 1-8 to switch effects in real time
- Per-Monitor DPI Awareness v2 support
- Dark mode title bar + rounded corners enabled at startup
- Double-buffered custom painting (all rendering in WM_PAINT via memory DC)
- Rounded-rect card UI with effect info, performance notes, and live C API code snippets

**`build.bat`** — Tries gcc first, falls back to cl, prints manual build commands if neither is found.
