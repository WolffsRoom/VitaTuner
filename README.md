<h1 align="center">VitaTuner</h1>

<p align="center">
  <em>Native performance monitoring, benchmarking and adaptive clock management for PlayStation Vita.</em>
</p>

<div align="center">
  <img src="https://img.shields.io/badge/STATUS-IN%20DEVELOPMENT-4c9aff?style=for-the-badge" alt="In development">
  <img src="https://img.shields.io/badge/PLATFORM-PS%20VITA-6f42c1?style=for-the-badge&amp;logo=playstation&amp;logoColor=white" alt="PlayStation Vita">
  <a href="LICENSE"><img src="https://img.shields.io/badge/LICENSE-MIT-2ea44f?style=for-the-badge" alt="MIT license"></a>
</div>

---

<details open>
<summary><b>Overview</b></summary>

- [What This Project Is](#what-this-project-is)
- [Features](#features)
- [Controls](#controls)

</details>

<details open>
<summary><b>Development</b></summary>

- [Architecture](#architecture)
- [Current Status](#current-status)
- [Credits](#credits)

</details>

---

## What This Project Is

**VitaTuner** is a performance management plugin for PlayStation Vita, developed by [Wolff's Room](https://github.com/WolffsRoom) and based on [PSVshellPlus](https://github.com/GrapheneCt/PSVshellPlus).

It extends the original clock-control and monitoring framework with native ScePaf interfaces, adaptive frequency management, configurable overlays and per-game performance analysis. Its controls are integrated into the system Quick Menu and Settings application.

## Features

### Performance Management

- Independent CPU, GPU (ES4) and XBAR clock controls and per-process clock locks.
- Manual, Performance, Automatic, Autonomy and Custom profiles.
- **ACE (Adaptive Clock Engine):** adjusts CPU and GPU clocks according to frame timing and workload, with automatic 30/60 FPS target estimation.
- Smart Clock Memory, per-game profiles and independent LiveArea clock policy.

### Native Interface and Monitoring

- Native Quick Menu and Settings integration, with Simple, Advanced and Complete interface modes.
- Simple, Mini, Full and DEV HUDs; horizontal and vertical layouts for Mini, Full and DEV.
- FPS, frame time, CPU load, frequencies, memory, Venezia and battery metrics.
- Selectable real-time graph, optional colored data, opacity, OLED pixel shifting and manual or automatic HUD hiding.
- 20 language catalogs selected according to the system language.

### Benchmarking

- Average FPS, estimated 1% and 0.1% lows, frame-time statistics and stutter counts.
- Per-game benchmark results, comparison with the previous run and CSV/JSON export.
- Session history limited to the latest 25 sessions, with playtime, performance and discharge-current statistics when available.

## Controls

| Control | Action |
|---|---|
| Hold PS button | Open the system Quick Menu |
| L + D-pad Right | Toggle HUD visibility |
| R + Square | Toggle HUD visibility |
| System Settings > VitaTuner | Configure profiles, HUD and benchmark history |

The HUD can also hide automatically after 10 seconds in games and Settings. The Simple HUD remains white regardless of the color setting.

## Architecture

| Component | Responsibility |
|---|---|
| Kernel plugin | Clock control, process locks, frame sampling and benchmark collection |
| SceShell plugin | Quick Menu, HUD rendering, ACE and session tracking |
| Settings plugin | Native configuration and performance history |
| Shared code | Profile formats, adaptive policy, metrics and persistence |

Implemented in C/C++ using ScePaf, taiHEN, RCO resources and the Vita development toolchain. Runtime data is stored in `ur0:data/VitaTuner/`. The proprietary Sony SDK is not distributed with the project.

## Current Status

> [!NOTE]
> VitaTuner is under active development. No public release is available yet. Features are subject to real-hardware validation.

- [master](https://github.com/WolffsRoom/VitaTuner/tree/master): main development baseline.
- [teste](https://github.com/WolffsRoom/VitaTuner/tree/teste): experimental development, including intermediate CPU clock research.

FPS and frame time are based on framebuffer submissions; they do not necessarily represent internal engine or GPU rendering times. Experimental clock values require independent measurement and hardware stability tests before integration.

## Credits

- **[GrapheneCt](https://github.com/GrapheneCt)** - original [PSVshellPlus](https://github.com/GrapheneCt/PSVshellPlus), ScePaf research and [Vita Development Suite Ext](https://github.com/GrapheneCt/Vita-Development-Suite-Ext).
- **[Electry](https://github.com/Electry)** - [PSVshell](https://github.com/Electry/PSVshell), original HUD and clock-control references.
- **[Yifan Lu](https://github.com/yifanlu)** and the [HENkaku](https://github.com/henkaku/henkaku) contributors - Vita system research and taiHEN.
- **[RaanGi](https://github.com/RaanGi/PSVshell)** - intermediate CPU clock research reference.
- **[VitaSDK contributors](https://github.com/vitasdk)** - Vita development ecosystem and platform documentation.
- **[WolffsRoom](https://github.com/WolffsRoom)** - VitaTuner development, native interface extensions, ACE, benchmarking and integration.

VitaTuner is based on MIT-licensed PSVshellPlus. Original copyright and third-party notices are retained.

