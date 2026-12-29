# plasma-menubar-stats

KDE Plasma 6 system monitor panel applet featuring a macOS-style menu-bar telemetry layout styled natively with the active Plasma panel and Kirigami theme.

## Features

- **Panel compact widget**: Stacked `CPU` and `GPU` live percentages adapting to horizontal/vertical Plasma panels.
- **CPU history**: Live frequency (`GHz`), CPU package temperature (`coretemp` / ACPI `hwmon`), 80-bar stacked `User` / `System` utilization graph, and split legend.
- **Per-core rings**: Circular utilization rings grouped automatically by Intel hybrid topology (`Performance Cores` / `Efficiency Cores` via `/sys/devices/cpu_core/cpus` & `/sys/devices/cpu_atom/cpus` or `cpuinfo_max_freq` tiers) or homogeneous `CPU Cores`, with scrollable overflow for high-core-count CPUs.
- **Top 5 processes**: CPU-sorted process list with icon theme resolution via Freedesktop `.desktop` entries; process scanning pauses automatically while the panel popup is collapsed.
- **Intel GPU gauges (sysfs)**: Reads Intel `i915` and `xe` DRM sysfs (`/sys/class/drm/card*`, vendor `0x8086`) without root privileges—utilization (`gpu_busy_percent` or `rc6_residency_ms` / `gtidle/idle_residency_ms`), discrete VRAM (`MEM`), DRM `hwmon` temperature (`TMP`), and clock frequency (`GHZ`). Unavailable hardware sensors are shown explicitly as `—`.
- **Load & Uptime**: 1m / 5m / 15m load averages (`/proc/loadavg`) and human-readable uptime (`/proc/uptime`).
- **Quick actions**: Native Plasma toolbar buttons launching System Monitor (`plasma-systemmonitor`), Konsole, Info Center (`kinfocenter`), System Settings (`systemsettings`), and applet configuration.
- **Fail-fast service handling**: If mandatory `/proc` telemetry files cannot be opened or parsed, polling halts immediately and the applet displays a stopped-service diagnostic instead of stale/fabricated values or crashing `plasmashell`.

## Build Dependencies

- CMake >= 3.22
- C++20 compiler (GCC / Clang)
- Qt 6 (`Core`, `Gui`, `Qml`, `Quick`; `Test` and `QuickTest` when `BUILD_TESTING=ON`)
- KDE Plasma 6 runtime (`plasmashell`, `Kirigami`, `PlasmaCore`, `Plasmoid`)
- Optional: `extra-cmake-modules` (ECM) for automatic KDE install directories

## Build & Install (KDE Plasma 6)

System-wide installation (recommended so `plasmashell` discovers the Qt 6 QML plugin automatically):

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
plasmashell --replace &
```

User-level installation without root requires adding the local QML directory to `QML_IMPORT_PATH` in your Plasma session environment (e.g. `~/.config/environment.d/plasma-menubar-stats.conf`):

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
```

Then add `Menubar Stats` to any Plasma panel via **Edit Mode → Add Widgets**.

## Configuration

Right-click the widget → **Configure Menubar Stats** (or click the gear icon in the popup footer):

- Update interval (`250–10000 ms`, default `1000 ms`)
- CPU history bar count (`30–120`, default `80`)
- Temperature unit (`C` / `F`)
- Show Intel GPU in panel / Show Intel GPU section in popup
- Normalize process CPU% to total system capacity vs per-core Irix %
- Intel GPU device index (`-1` for automatic selection)

Environment variables `PLASMA_MENUBAR_STATS_PROC_ROOT` (default `/proc`) and `PLASMA_MENUBAR_STATS_SYS_ROOT` (default `/sys`) can override kernel telemetry paths for containerized/host-mounted monitoring.

## Testing

```bash
cmake -B build -G Ninja -DBUILD_TESTING=ON
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```
