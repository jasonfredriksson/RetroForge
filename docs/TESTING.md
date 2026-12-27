# Testing RetroForge

RetroForge is a native C++ / raylib desktop application. It does not ship a
web UI, so browser tools such as Playwright are the wrong fit: they cannot
drive a GLFW window, a CRT shader, or OS metric APIs.

The project uses two layers instead.

## Unit tests

`retroforge_tests` covers logic that does not need a window:

- percent clamping, network-rate formatting, uptime strings, disk labels
- `dashboard.cfg` parse / serialize
- anomaly rules (CPU, RAM, network spike)
- Linux `/proc` parsers and virtual-filesystem filtering
- command-line flags

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

CTest also runs a `docs` check that confirms every `screenshots/*.png` path in the README exists, that the speed-test caption mentions estimated upload, and that the bundled VGA font is present.

```bash
ctest --test-dir build --output-on-failure -R docs
```

On Windows with Visual Studio generators:

```cmd
ctest --test-dir build -C Release --output-on-failure -R unit
ctest --test-dir build -C Release --output-on-failure -R docs
```

## Smoke test

`--smoke` opens a hidden window, loads the font and CRT shader, renders a
fixed number of live-monitoring frames, and exits. That catches startup
failures that unit tests cannot see. CI also passes `--require-vga` so a
missing or unloadable `VGA.ttf` fails the job instead of silently using
the fallback font.

Linux CI runs the smoke test under Xvfb, a virtual framebuffer, because
GitHub-hosted Linux runners have no physical display:

```bash
xvfb-run -a ./build/RetroForge --smoke --frames 60
```

GitHub-hosted Windows runners have no GPU, and the inbox `opengl32.dll`
only exposes OpenGL 1.1. CI copies Mesa's llvmpipe `opengl32.dll` next to
`RetroForge.exe` so the same hidden-window smoke test can create a GL 3.3
context:

```cmd
.\build\Release\RetroForge.exe --smoke --frames 60
```

Optional: `--screenshot path.png` writes the last frame.

## Why not Playwright

Playwright automates browsers. RetroForge renders with OpenGL through
raylib. A virtual display plus the in-process smoke mode exercises the
same startup path a user hits, without pretending the app is a web page.
