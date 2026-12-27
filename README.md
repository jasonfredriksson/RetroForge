# RetroForge

A retro CRT-style system monitoring dashboard built with C++ and raylib. Green-phosphor visuals, live system metrics, an embedded terminal, network diagnostics, anomaly detection, and a CPU stress tester in a single desktop executable.

## Screenshots

| | |
|---|---|
| ![Dashboard](screenshots/Print1.png) | ![Control Panel](screenshots/print2.png) |
| *Live dashboard — real-time CPU, RAM, disk, network and system log* | *Control panel menu overlay* |
| ![Network Diagnostics](screenshots/print3.png) | ![Speed Test](screenshots/print4.png) |
| *Network diagnostics — all adapters with live traffic* | *Speed test complete — measured download and ping, estimated upload* |
| ![System Info](screenshots/print5.png) | ![Widget Customization](screenshots/print6.png) |
| *System information — CPU, RAM, GPU, storage and OS details* | *Widget customization — toggle any panel on or off* |
| ![Color Themes](screenshots/print7.png) | ![Terminal](screenshots/print8.png) |
| *Color theme selector — Green Phosphor, Amber, Cyan, White, Red Alert* | *Embedded multi-tab terminal* |

These screenshots were captured from a current live build with `resources/fonts/VGA.ttf` and the CRT shader loaded.

---

## Features

### Visuals
- **CRT shader** — scanlines, barrel distortion, phosphor glow, vignette, and subtle flicker
- **Color themes** — Green Phosphor, Amber, White, Cyan, Red Alert
- **VGA font** — PxPlus IBM VGA 8x16, with automatic fallback to raylib's default font

### System Monitoring
- **Live CPU, RAM, and disk usage** from Windows, Linux, and macOS APIs
- **Multi-drive disk monitoring**
- **Network throughput** in KB/s or MB/s, sampled live in both simulated and live modes
- **Process count, hostname, and uptime**
- **Simulated mode** for demo use; CPU and RAM stay gated until live monitoring is enabled

### Anomaly Detector
Watches live metrics and raises a red alert when:
- **CPU** stays above 90% for 3+ consecutive seconds
- **RAM** exceeds 95%
- **Network** spikes 10× its 30-second rolling baseline

### CPU Stress Test
Press **F5** in live monitoring mode to load every CPU core for 30 seconds. Press **F5** again to stop early.

### Network Diagnostics
Internet speed test against `speed.cloudflare.com`. Download and ping are measured; upload is estimated from the download result. Press **S** to append a line to `speedtest_results.txt`.

### Embedded Terminal
Multi-tab terminal (up to 4 tabs) for simple one-shot commands. `cd` changes the tab directory.
> Interactive programs (`python`, `ssh`, and similar) are not supported.

### Customizable Widgets
Toggle panels from the Customize menu. Settings persist in `dashboard.cfg` next to the executable.

---

## Download

There is no published GitHub Release yet. Build from source using the steps below. Windows is the primary desktop target; Linux and macOS are supported from the same tree.

---

## Building from Source

### Requirements
- CMake 3.16+
- C++17 compiler (MSVC 2019+, GCC 10+, Clang 12+)
- raylib 5.x, **or** network access so CMake can fetch raylib 5.5 automatically
- On Linux: OpenGL / X11 development packages (`libgl1-mesa-dev`, `libx11-dev`, `libxrandr-dev`, `libxi-dev`, `libxinerama-dev`, `libxcursor-dev`, `libxkbcommon-dev`)

### Windows

```cmd
mkdir build
cd build
cmake .. -A x64
cmake --build . --config Release
.\Release\RetroForge.exe
```

A static vcpkg build still works if you prefer it:

```cmd
vcpkg install raylib:x64-windows-static
cmake .. -A x64 ^
  -DVCPKG_TARGET_TRIPLET=x64-windows-static ^
  -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake
cmake --build . --config Release
```

Keep `resources\` next to `RetroForge.exe`. The build copies that folder automatically.

### Linux

```bash
sudo apt-get install -y cmake g++ \
  libgl1-mesa-dev libx11-dev libxrandr-dev libxi-dev \
  libxinerama-dev libxcursor-dev libxkbcommon-dev

mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)
./RetroForge
```

If `libraylib-dev` is installed, CMake uses it. Otherwise the first configure downloads raylib 5.5.

### macOS

```bash
brew install cmake
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(sysctl -n hw.logicalcpu)
./RetroForge
```

---

## Keyboard Controls

| Key | Action |
|-----|--------|
| `TAB` | Open / close menu |
| `↑ / ↓` | Navigate menu |
| `ENTER` | Select menu item |
| `ESC` | Back / close overlay |
| `SPACE` | Toggle the selected widget |
| `F5` | Start / stop CPU stress test (live mode only) |
| `F11` | Toggle borderless fullscreen |
| `Ctrl+Esc` | Quit |
| `Ctrl+T` | New terminal tab |
| `Ctrl+W` | Close terminal tab |
| `Ctrl+Tab` | Switch terminal tab |
| `S` | Save the last speed-test result |

On first launch, **ENTER** starts theme setup and **ESC** skips it.

---

## Command line

```text
RetroForge --help
RetroForge --live
RetroForge --smoke --frames 60 --require-vga
RetroForge --smoke --frames 60 --screenshot smoke.png
```

`--smoke` is the headless/CI startup check. `--require-vga` fails that check if `VGA.ttf` did not load. See [docs/TESTING.md](docs/TESTING.md).

---

## Testing

This is a native desktop app, so the suite is C++ unit tests plus a hidden-window smoke test. Playwright is not used because there is no web component.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure -R unit
ctest --test-dir build --output-on-failure -R docs
xvfb-run -a ./build/RetroForge --smoke --frames 60 --require-vga   # Linux without a display
```

GitHub Actions builds and tests Windows and Linux on every push and pull request. Windows CI uses Mesa llvmpipe because hosted runners have no GPU.

---

## Project Structure

```
RetroForge/
├── main.cpp                  # Entry point, input, smoke-test mode
├── dashboard.cpp / .h        # Widget rendering, stats, anomaly detection
├── ui_menus.cpp / .h         # Onboarding, color theme, widget menus
├── ui_text.cpp / .h          # Font-aware Draw/Measure helpers
├── resources.cpp / .h        # Font, shader, and resource path loading
├── format.cpp / .h           # Display formatting helpers
├── anomaly.cpp / .h          # Anomaly rules
├── config.cpp / .h           # Settings persistence
├── config_io.cpp / .h        # dashboard.cfg parse / serialize
├── metrics_parse.cpp / .h    # Linux /proc parsers
├── system_monitor.cpp        # Windows metrics
├── system_monitor_posix.cpp  # Linux/macOS metrics
├── speedtest.cpp / .h        # Internet speed test
├── stress_test.cpp / .h      # CPU stress test
├── terminal.cpp / .h         # Multi-tab terminal
├── theme.cpp / .h            # Color themes
├── app_cli.cpp / .h          # Command-line flags
├── tests/test_main.cpp       # Unit tests
├── tests/check_readme.cmake  # README image and caption check
├── docs/TESTING.md           # Test strategy
├── screenshots/              # README gallery captures
├── CMakeLists.txt
└── resources/
    ├── shaders/crt.fsh
    └── fonts/
        ├── VGA.ttf           # PxPlus IBM VGA 8x16
        ├── FONT-NOTICE.txt
        └── FONT-LICENSE.txt
```

---

## Font license

`VGA.ttf` is PxPlus IBM VGA 8x16 from The Ultimate Oldschool PC Font Pack by VileR, licensed under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). See `resources/fonts/FONT-NOTICE.txt`. If the file is missing, RetroForge falls back to the default raylib font.

---

## License

MIT — do whatever you want with it.
