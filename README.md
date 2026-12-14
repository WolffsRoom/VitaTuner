<p align="center">
  <img width="373" height="219" alt="VitaTuner Logo" src="assets/VitaTunerLogo.svg" />
</p>

<p align="center">
  <strong>Native Performance Monitoring, Benchmarking and Adaptive Clock Management</strong><br>
  Designed exclusively for PlayStation Vita.
</p>


<div align="center">
  <img src="https://img.shields.io/badge/STATUS-ALPHA-4c9aff?style=for-the-badge" alt="Alpha development">
  <img src="https://img.shields.io/badge/DEVELOPMENT-v0.64-8a63d2?style=for-the-badge" alt="v0.64 development build">
  <img src="https://img.shields.io/badge/PLATFORM-PS%20VITA-6f42c1?style=for-the-badge" alt="PlayStation Vita">
  <img src="https://img.shields.io/badge/INTERFACE-ScePaf-555555?style=for-the-badge" alt="ScePaf">
  <a href="LICENSE"><img src="https://img.shields.io/badge/LICENSE-MIT-2ea44f?style=for-the-badge" alt="MIT license"></a>
</div>

---

<details open>
<summary><b>Overview</b></summary>

- [What This Project Is](#what-this-project-is)
- [Development Preview: v0.64](#development-preview-v064)
- [VitaTuner Companion App](#vitatuner-companion-app)
- [Clock Management and Profiles](#clock-management-and-profiles)
- [ACE: Adaptive Clock Engine](#ace-adaptive-clock-engine)
- [Smart Clock Memory](#smart-clock-memory)
- [Native Interface and HUD](#native-interface-and-hud)
- [Benchmarking](#benchmarking)
- [Session History](#session-history)
- [Controls](#controls)

</details>

<details open>
<summary><b>Development</b></summary>

- [Installation](#installation)
- [Plugin file structure](#plugin-file-structure)
- [Alpha 2 changelog](Docs/CHANGELOG.md)
- [Alpha testing guide](Docs/TESTING.md)
- [Public baseline build instructions](Docs/BUILD.md)
- [Source provenance](Docs/PROVENANCE.md)
- [Architecture](#architecture)
- [Data and Persistence](#data-and-persistence)
- [Advanced Clock Research](#advanced-clock-research)
- [Current Status and Limitations](#current-status-and-limitations)
- [Credits](#credits)

</details>

---

## What This Project Is

**VitaTuner** is a system-level performance management plugin for PlayStation Vita, developed by [Wolff's Room](https://github.com/WolffsRoom) and built on [PSVshellPlus](https://github.com/GrapheneCt/PSVshellPlus).

The project extends the original clock control and monitoring framework into an integrated performance toolkit. Rather than requiring the user to run every game at maximum frequencies, VitaTuner can observe frame delivery, test lower CPU/GPU clock states and recover performance when the workload increases.

The interface uses **ScePaf**, Sony's native PlayStation Application Framework, directly inside the system Quick Menu and Settings application. No separate companion application is required for core clock control. The development companion app adds installation, diagnostics and detailed benchmark analysis.

## Development Preview: v0.64

> [!IMPORTANT]
> VitaTuner is in alpha development. **v0.64 is the latest local development build**, not a published GitHub release. The public source on master still reflects the v0.46.2 Alpha 2 baseline. This README documents the current development direction as well as the existing architecture. The older alpha tags have been removed. A new public package will require a separate release.

The latest development cycle focuses on reducing the native overlay's resource footprint, improving readability and moving detailed analysis into the dedicated application.

| Version | Development milestone |
|---|---|
| v0.47 to v0.52 | Refined HUD visibility, memory graphs, frame pacing policy, native companion app, Roboto typography and installation workflow |
| v0.53 to v0.58 | Experimental capture investigation, dual horizontal graphs, pacing colors, meters, contextual notices and corrected RGBA rendering |
| v0.59 | Persistent dual-graph selection, battery current range and transactional uninstaller |
| v0.60 to v0.61 | Consistent dashboard layout and corrected glyph alignment |
| v0.62 | HUD page lifecycle and resource retirement during foreground transitions |
| v0.63 | Native text shadows and dedicated read-only benchmark history |
| v0.64 | Native GXM 3D workload, benchmark telemetry fixes, clearer diagnostics, game names and directional controls in history |

## VitaTuner Companion App

The native-resolution Vita2D application complements the ScePaf plugin. Core clock controls remain available in the system Quick Menu and Settings. Installation, diagnostics and detailed benchmark analysis use a separate application to avoid adding complex graphical pages to the system interface.

| Section | Purpose |
|---|---|
| Installation | Review conflicts, verify 24 bundled components, create transactional backups, install or repair and optionally verify after reboot |
| Diagnostics | Installed-file integrity, running Shell and Kernel response, clock readback and available telemetry |
| ACE Benchmark | Controlled comparison of ACE Auto with two fixed clock profiles using a native 3D scene |
| Previews | Nine bundled HUD, Quick Menu and Settings screenshots |
| Settings | Open the native Settings application, then select System > VitaTuner |
| Details | Open the [VitaTuner project page](https://wolffsroom.github.io/WolffsStore/WolffsRoom/VitaTuner/) in the integrated browser |
| Uninstall | Review and remove owned plugin entries, binaries and data with explicit confirmation |
| Benchmark History | Browse game and controlled ACE results, charts and recorded metrics |

The interface features Roboto glyph atlases at 16, 18 and 21 pixels, a left-aligned **VitaTuner** title with italic *by Wolff's Room*, aligned PlayStation button prompts and a subtle rotating gear watermark. Square switches the companion UI between English and Brazilian Portuguese.

The development installer retains the original LiveArea artwork and supports installation and removal without deleting unrelated plugins. Uninstallation removes VitaTuner's own data, including saved benchmark records, after confirmation. Configuration and plugin backups are retained separately.

### Development validation

The v0.58 overlay was confirmed functional during physical testing. Later development builds have passed native compilation, host-side policy and parser tests and package integrity checks. The v0.64 installer contains the updated Shell and the v0.63 shadow resource, with all 24 embedded components verified.

The latest GXM workload, full controlled comparison, shadow performance and LiveArea resource retirement still require retail validation. Earlier physical RE4 observations near 30 FPS were not a controlled power comparison. No battery-saving percentage is claimed.

[Installation and recovery](Docs/INSTALLATION.md) | [Testing guide](Docs/TESTING.md) | [Report a bug](https://github.com/WolffsRoom/VitaTuner/issues) | [Releases](https://github.com/WolffsRoom/VitaTuner/releases)

---

## Clock Management and Profiles

The clock research and core policy below describe the established Alpha 2 baseline. Development refinements are identified where relevant.

The existing PSVshellPlus kernel framework provides discrete frequency selection and per-process locks. A lock is intended to prevent ordinary system clock requests from overriding the selected frequency while the corresponding application is active.

| Domain | Conventional manual states (MHz) | Purpose |
|---|---|---|
| CPU (ARM Cortex-A9) | 41, 83, 111, 166, 222, 333, 444, 500 | Game logic, simulation, CPU-side rendering and system workload |
| GPU (PowerVR ES4) | 41, 55, 83, 111, 166, 222 | Graphics processing |
| XBAR | 83, 111, 166 | Internal interconnect bandwidth |

The nominal 500 MHz CPU state is inherited from the upstream low-level clock implementation. Actual or reported frequency can differ from its label. BUS control exists in the inherited kernel interface, but is not exposed as an independent Quick Menu selector in the current design.

### Performance Profiles

| Profile | CPU (MHz) | GPU (MHz) | Behavior |
|---|---:|---:|---|
| Manual | User-selected | User-selected | No adaptive intervention |
| Performance | 500 | 222 | Fixed maximum supported profile clocks |
| Automatic (ACE) | 222–500 | 111–222 | Dynamically seeks efficient clocks within the full adaptive range |
| Autonomy | 222–333 | 111–166 | Adaptation within a lower-frequency range |
| Custom | User-defined limits | User-defined limits | Adaptive or fixed operation. Fixed uses the configured minimum |

The conventional adaptive engine steps through CPU states 222, 333, 444 and 500 MHz and GPU states 111, 166 and 222 MHz. Extended adds CPU 245, 285, 310, 360, 385 and 420 MHz. GPU 133 and 190 MHz are retained as research points only and are temporarily unavailable during gameplay. These are rounded nominal labels derived from throughput, not independently measured absolute MHz. It does not modify XBAR dynamically. The battery-oriented profile trades some performance headroom for lower allowed frequencies. It does not guarantee the same FPS as Performance mode.

A saved per-game profile takes precedence over the default profile. The Quick Menu can override the current game's mode, and selecting the active preset again returns to Manual. Global clock configuration is managed separately in Settings. Disabling it preserves its stored frequencies. Individual application profiles remain intact.

### Extended manual and adaptive clocks

Opt in under Settings > VitaTuner > ACE > Experimental CPU clocks (ACE / Manual). These points are not enabled by default.

| Domain | Extended ladder (nominal MHz) |
|---|---|
| CPU | 222, 245, 285, 310, 333, 360, 385, 420, 444, 500 |
| GPU | 111, 166, 222 (conventional only) |

For Manual, choose Manual in a running game and use CPU arrows in Complete Quick Menu. The temporary experimental pair locks both domains and is not saved as a startup profile. Unlocking, changing modes, leaving the game or suspend releases it and attempts restoration of the preceding configuration. Standard frequencies outside the extended ranges remain available. Manual Extended awaits physical validation.

### LiveArea Policy

The Alpha 2 stability baseline uses system-managed clocks in LiveArea and system apps. In the development build, LiveArea follows the enabled Global profile while other system apps retain system-managed behavior. Game-specific locks and adaptive state do not carry over to LiveArea.

Application handoff releases the previous game locks, hides HUD sampling and waits two seconds for a stable foreground identity before applying a game profile. Explicit conventional manual changes remain possible, but non-game clock locking is disabled in this pilot.

## ACE: Adaptive Clock Engine

ACE is VitaTuner's adaptive frequency controller. Its purpose is to maintain an estimated frame-rate target while avoiding unnecessary CPU and GPU frequency overhead.

It is a feedback controller, not an FPS unlocker, a scheduler replacement or a direct GPU-utilization meter. It cannot force a game to reach a target that exceeds the available hardware or the game's internal limit.

### Frame Sampling

The kernel observes successful framebuffer submissions for the active display target, storing intervals in a bounded 240-sample ring. The SceShell component retrieves a timestamped snapshot approximately once per second.

ACE evaluates up to the latest 60 intervals. Missing, stale or unsuitable samples are not treated as evidence that a frequency reduction is safe.

For a window of N frame intervals:

```text
Average FPS = N × 1,000,000 / sum(frame intervals in microseconds)
Frame budget = 1,000,000 / target FPS
P90 frame time = 90th-percentile interval within the sample window
```

| Target | Frame budget | Interpretation |
|---|---:|---|
| 30 FPS | 33.33 ms | Common frame-limited Vita workloads |
| 60 FPS | 16.67 ms | Higher refresh-rate workloads |

Average FPS alone can hide uneven frame delivery. ACE also checks the upper end of the frame-time distribution and peak CPU load. CPU utilization is a heuristic for selecting which clock to raise, not proof of the underlying bottleneck.

### Smart FPS Target

Adaptive profiles start at their configured maximum frequencies and infer the target automatically. There is no separate manual ACE target switch in the current design.

To infer 30 FPS, the detector examines a sustained frame-delivery cadence at the active profile ceiling, outside a clock-reduction trial. The current criteria are 28.5–31.5 FPS, P90 between 30 and 39 ms, at least 70% of intervals between 29 and 38 ms, at least 30 intervals, and CPU peak below 90%. Twelve consecutive qualifying observations establish an initial 30 FPS target. Twenty can correct a previous 60 FPS classification.

Five consecutive windows at 45 FPS or higher with P90 at or below 26 ms establish 60 FPS. After 60 valid observations, 60 FPS may be used as a provisional fallback if no qualifying 30 FPS sequence is in progress. Missing or discontinuous samples reset the consecutive evidence. The target remains revisable. During initial inference the overlay indicates Detecting rather than claiming a confirmed 60 FPS target.

This is a conservative heuristic, not a way to read the game's internal frame limiter. A slow 60 FPS game, a capped menu or a cutscene can complicate classification.

### Adaptive Control Loop

```mermaid
flowchart TD
    A[Start at profile limits] --> B[Sample FPS and frame timing]
    B --> C{Target inferred?}
    C -- No --> B
    C -- Yes --> D{Performance condition}
    D -- Stable --> E[Try one lower CPU or GPU state]
    E --> F{Reduction holds?}
    F -- Yes --> B
    F -- No --> G[Restore previous clocks and block failed axis temporarily]
    G --> B
    D -- Sustained shortfall --> H[Increase one clock within profile limits]
    H --> B
    D -- Intermediate --> B
```

The current controller uses two frame-delivery thresholds to avoid reacting to every small fluctuation.

| Condition | Current policy |
|---|---|
| Stable sample | FPS ≥ 97% of target and P90 ≤ 115% of frame budget |
| Poor sample | FPS below 94% of target or P90 above 125% of frame budget |
| Reduction | Change one clock domain after a sustained stable period |
| Probe confirmation | Four good samples confirm a reduction |
| Failed probe | Restore the previous clock pair immediately, then block the failed transition for 30, 60 or 120 valid policy ticks |
| Recovery | Two poor samples and cooldown permitting trigger an upward step |
| Cooldown | Short delays between changes prevent rapid oscillation |

ACE alternates between CPU and GPU reduction attempts, tests the result, and respects the configured limits. When performance falls, peak CPU utilization and the previous adjustment axis help determine which domain to raise first. The engine does not indiscriminately increase both clocks.

Clock application is checked against the returned system state. When an application or profile changes, ACE restores the relevant previous state and releases its ownership rather than carrying the old game's adaptive state into a new context.

### Battery Policy

The battery policy changes how aggressively the controller attempts lower frequencies. It is distinct from the performance profile, which sets the allowed frequency range.

| Policy | Stable observations before a reduction |
|---|---:|
| Performance | 10 |
| Balanced | 6 |
| Battery Saver | 4 |

External power takes precedence and uses the more conservative 10-observation interval. A low battery level (20% or less) accelerates reduction attempts for non-Performance policies. These are policy-tick counts, normally about one second apart, not exact wall-clock guarantees.

### ACE Status Indicator

| Status | Meaning |
|---|---|
| Fixed | A non-adaptive preset is active |
| Detecting | Collecting usable observations to estimate the FPS target |
| Stable | Maintaining the current frequency pair |
| Optimizing | Testing a lower clock |
| Boosting | Recovering performance after an observed shortfall |
| Memory | Validating a previously learned frequency pair |

The indicator represents the controller's current state. It is not a direct measurement of GPU utilization.

### Extended Recovery and Adaptive Steps (v0.45)

After three missing telemetry ticks at an experimental point, ACE restores a verified conventional ceiling. It can requalify after 20 consecutive stable observations (FPS at least 94% of target, P90 at most 125% of budget). At most two attempts per foreground session, each limited to 90 processed ticks. Driver and physical register failures remain hard blocks. An unexpected reboot with an active experimental guard disables the opt-in.

When cadence is stable (FPS at least 99%, P90 at most 105%, CPU peak at most 65%, six good observations), the controller can probe up to two lower levels on one axis, with an approximately 25% reduction cap and no previous failure on that axis. Poor performance restores the prior pair. A severe shortfall selects the next conventional upward point. These are bounded heuristic probes, not GPU utilization measurements.

## Smart Clock Memory

Smart Clock Memory is an optional optimization layer for ACE. It stores previously observed efficient CPU/GPU pairs for a specific game, mode, FPS target, clock limits and XBAR state.

A record becomes eligible only after at least 30 consecutive stable observations at a reduced frequency pair. The stored record is validated using its configuration, title identifier and checksum.

On the next compatible session, ACE still starts at maximum allowed clocks. After an initial warm-up, it approaches the remembered frequencies one step at a time, validating the result. An unstable trial is rolled back. Incompatible or failing records are rejected.

Memory learning and memory-driven trials are suspended while benchmarking and in Extended sessions. Ordinary ACE control can continue during a benchmark if an adaptive profile is active.

This avoids treating a previously successful setting as a universal safe clock for every scene in a game.

## Native Interface and HUD

### Quick Menu

The menu is integrated with the native system overlay and uses conditional ScePaf templates, so simplified modes do not instantiate controls they do not need.

| Interface mode | Available controls |
|---|---|
| Simple | Performance profile buttons |
| Advanced | Profiles, HUD mode, orientation, position and graph |
| Complete | All of the above, manual frequencies, locks, CAS, profile save/delete and benchmark controls |

### HUD Layouts

| HUD mode | Information level | Orientation |
|---|---|---|
| Off | No overlay | Not applicable |
| Simple | FPS and selected extra information. Always white | Compact |
| Mini | Essential performance, clocks and memory information | Vertical / horizontal |
| Full | Extended CPU, memory, frequency, application and ACE information | Vertical / horizontal |
| DEV | Additional Venezia and battery diagnostics | Vertical / horizontal |

Horizontal layouts organize metrics into columns to use the screen width. Available fields depend on the selected mode and hardware.

The overlay supports four corner positions, opacity, optional metric colors, OLED pixel shifting and automatic hiding. The development HUD includes native black text shadows across all modes, including graph captions and meter values, using the existing ScePaf text styles rather than duplicate widgets. Color is applied to text glyphs by category.

Horizontal Full and DEV also reuse an existing text row for short ACE, profile, benchmark and manual-clock notices. Notifications do not force a hidden HUD to appear.

### Adaptive Graph Rendering

Each metric uses a representation appropriate to its data, reusing one native graph scene.

| Metric | Representation |
|---|---|
| Frame time | Temporal trace of grouped peak intervals and target guide |
| FPS history | Consecutive samples and target guide |
| CPU cores | Four vertical utilization bars, individual values and average/max |
| RAM / CDRAM | Capacity bars based on actual partition totals |
| CPU / GPU clock | Step plots of sampled frequency, with current ACE state when optimizing or boosting |
| Battery discharge | Temporal trace, with missing or charging values shown as gaps |
| CPU history | Temporal trace of peak utilization |
| Venezia | Eight utilization bars for codec-engine processors, not GPU usage |
| Meters (horizontal) | CPU peak, RAM, CDRAM, observed battery current range and CPU/GPU clock indicators |
| FPS + Frame time (horizontal) | Two synchronized panels with target and long-frame information |

The development renderer reuses one graph scene and at most 60 graphical planes. Single and dual layouts share those resources. RAM and CDRAM have separate capacity bars, with warning colors at 80% and 90%. Frame-time colors distinguish stable delivery, variation and long intervals. Missing samples are not plotted. Direct PowerVR GPU utilization is not measured. CPU/GPU meter values represent clock frequencies, not GPU load.

In horizontal mode, enable the graph and select **Show two graphs?** to display FPS and frame time together. Turning the checkbox off restores the last single graph type. Meters is a separate selectable graph type. The dual preference is saved independently from the existing HUD preference format. Battery min/max values are observed discharge current while Meters is active in a game, not whole-session measurements.

### HUD Visibility and Localization

L + Select toggles HUD visibility in the development build. Optional auto-hide closes the overlay after ten seconds, and a manual reveal restarts the timer. Opening the Quick Menu does not intentionally reveal a hidden HUD. The normal slide animation lasts up to 700 ms and reverses from its current position.

The v0.62 lifecycle change removes persistent cached HUD instances. A single HUD is created on demand for a stable foreground game. On leaving a game or locking the console, visible pages slide out over approximately 180 ms, stop updating and are closed together with the shared graph. New pages cannot open while earlier owned pages remain pending closure. The companion app, LiveArea and system apps do not instantiate the gameplay HUD in the v0.64 design.

This is intended to reduce resource competition with LiveArea. Missing startup frames were reported on physical hardware, but the cause and the effectiveness of this mitigation have not been established. The resource plugin and Quick Menu remain resident. ACE and controlled benchmark sampling are independent of the HUD's visibility.

The controller shortcut uses non-consuming input polling. The foreground application may also receive the original button combination.

The native interface includes 20 language catalogs with English fallback.

## Benchmarking

Start or stop a benchmark from the Complete Quick Menu while a game is active. Unlike the short rolling HUD window, the benchmark accumulates accepted frame intervals over the measurement session using a bounded 512-bucket histogram.

| Result | Calculation / interpretation |
|---|---|
| Average FPS | Accepted frame intervals divided by their accumulated duration |
| 1% Low | FPS derived from the mean duration of the slowest 1% of intervals |
| 0.1% Low | Same calculation for the slowest 0.1% |
| Min / max frame time | Shortest and longest accepted intervals |
| Stutter count | Intervals exceeding 1.5 times the selected benchmark frame budget |
| Duration / frames | Accumulated accepted frame time and interval count |
| CPU/GPU range and memory peak | Approximately one-second hardware samples |
| Battery start / end | Battery percentage at the measurement endpoints, when available |

Low-percentile results are histogram-based estimates. At least 100 or 1,000 samples are required for 1% or 0.1% Low, respectively. Duplicate timestamps are ignored and gaps exceeding two seconds are counted as discontinuities rather than ordinary frames.

The graph/benchmark target can be selected independently of ACE's inferred target. Native Settings retains the existing game result pages. CSV and JSON exports retain the recorded data for external analysis. Benchmark deletion operates on the selected title's benchmark records, not game saves or frequency profiles.

### Controlled ACE Benchmark (development v0.64)

The dedicated app replaces the original 2D workload with an indexed 3D scene using GXM directly through the existing Vita2D context. It uses precompiled vertex and fragment shaders and does not require a runtime shader compiler or VitaGL.

| Workload | Implementation |
|---|---|
| Geometry | 48 animated spheres and tori, 36,864 model triangles |
| Rendering | Perspective projection, hardware depth testing, per-pixel lighting |
| CPU | Repeatable computation alongside the graphical workload |
| Profiles | ACE Auto, CPU 500 / GPU 222 MHz, CPU 333 / GPU 166 MHz |
| Target | 30 FPS |
| Protocol | Six mirrored rounds, each with 10 seconds of warm-up and 30 seconds of measurement |
| Safety | Foreground request lease, battery and thermal checks, clock locks and verified readback, restoration attempt on stop |

The test takes about four minutes of workload time, excluding transitions. Before starting, disconnect external power, ensure at least 25% battery and keep brightness, volume and radio conditions consistent. Experimental clock paths are disabled for this comparison. Register telemetry is optional when unavailable, while valid physical clock mismatches still block fixed profiles. The application measures its own frame timing independently of kernel HUD sampling.

The output includes average FPS, 1% low, P90/P95 frame time, long-frame counts, sampled clocks and current/power where coverage is sufficient. Failed rounds retain their diagnostic status. A precise error code and translated message identify common preflight, communication, clock, thermal and rendering failures.

### Benchmark History (development v0.63 and v0.64)

The dedicated application opens up to 64 recent records per category without changing clocks or modifying saved results.

| Game benchmarks | Controlled ACE benchmarks |
|---|---|
| Game name and Title ID from installed metadata | Three-profile FPS and 1% low comparison |
| Average FPS, 1% low, 0.1% low and target | P95 frame time and long-frame counts |
| Minimum/maximum frame intervals and stutters | Per-round mean and peak frame time by second |
| RAM and CDRAM peaks, clock ranges | CPU/GPU clock averages, current and power |
| Battery endpoints, duration, frames and discontinuities | Completion status and workload version |

Game names are resolved from available SFO metadata and shown with the Title ID in parentheses. The ID remains available when a game has been removed. The application distinguishes legacy 2D results from GXM 3D records. Incomplete tests are marked, and old game exports containing only aggregate statistics do not receive invented time-series data.

Game records are read from `ur0:data/VitaTuner/benchmarks`. Controlled tests are stored in `ux0:data/VitaTuner/ControlledBench`. Power and current averages require sufficient valid telemetry (at least 80% coverage). The synthetic workload is not a substitute for game-specific performance or battery testing.

For meaningful comparisons, use the same workload version, game scene, route, duration, target and background conditions. Higher average FPS alone does not establish smoother frame pacing or better efficiency.

## Session History

Optional session tracking records foreground gameplay duration, sampled average FPS and average discharge current when valid measurements are available. A fixed 25-slot history retains the most recent individual sessions instead of accumulating an unbounded list.

Records are checkpointed periodically and on game exit. The tracking interval and application transitions affect the precision of the duration. This feature is intended for practical comparisons, not billing-grade playtime or laboratory energy measurements.

## Controls

| Control | Action |
|---|---|
| Hold PS button | Open Quick Menu |
| Select a performance preset | Activate that preset |
| Select the active preset again | Return to Manual |
| L + Select | Toggle HUD visibility |
| Settings > System > VitaTuner | Configure defaults, HUD, policies and history |
| History: Up / Down | Select record |
| History: Left / Right | Change view |
| History: Cross | Switch game / ACE records |
| History: Triangle | Refresh records |
| Companion: Square | Switch English / Portuguese |
| Companion: Circle | Back |

---

## Architecture

VitaTuner consists of three cooperating native modules and a shared data layer.

```mermaid
flowchart TD
    A[Game / system display] --> B[Kernel plugin]
    B -->|Frame snapshots and telemetry| C[SceShell plugin]
    C -->|Clock requests and locks| B
    C --> D[Quick Menu and HUD]
    E[Settings plugin] --> F[Validated configuration and records]
    F --> C
    C --> F
    C --> H[Benchmark records]
    H --> I[Companion app: history and charts]
    I -->|Bounded controlled test requests| C
    B --> G[Clock and display services]
```

| Component | Implementation | Responsibility |
|---|---|---|
| Kernel plugin | `PSVshellPlus_Kernel/` | Clock hooks, process locks, frame sampling, benchmark accumulator and controller shortcuts |
| Shell plugin | `PSVshellPlus_Shell/` | Native ScePaf overlay, HUD lifecycle, profile transitions, ACE, benchmark export and session history |
| Settings plugin | `PSVshellPlus_Settings/` | Native Settings XML, configuration registry hooks and history pages |
| Shared | `Shared/` | Clock policy, record validation, frame statistics, preferences and persistence helpers |
| Resources | RCO / localization catalogs | Native layouts, textures and translated strings |
| Companion app | `Tools/Installer/` | Installation, diagnostics, controlled workloads and read-only history (latest features in development) |
| Validation | `Tests/`, `Tools/` | Host-side policy tests, ARM build, FSELF and RCO verification |

The local implementation is written in C/C++ using taiHEN, ScePaf, Vita Development Suite Ext and the Vita development toolchain. The kernel and user modules communicate through explicit exported interfaces. The proprietary Sony SDK and extracted firmware resources are not included in this repository.

## Installation

The self-contained VPK and manual ZIP are the two installation methods used by the project. The latest development package is named **VitaTuner-Installer-v0.64.vpk**, but is not yet available as a public release. Do not install GitHub source archives as VPK packages.

For the development installer, install the VPK with VitaShell, open VitaTuner, select Installation, then review the configuration and known conflicts. The installer verifies 24 components, backs up the active configuration and replaces owned files transactionally. Triangle toggles optional post-reboot verification. Confirm the installation and restart the console to load the matching plugins. The Uninstall section provides a separate two-step removal workflow. Keep a safe recovery method and backup before testing.

Manual installation uses three modules in ur0:tai and the native resource plus language catalogs in ur0:data/VitaTuner. Merge the following entries into the active taiHEN configuration, preserving other entries:

```text
*KERNEL
ur0:tai/VitaTuner_Kernel.skprx
*main
ur0:tai/VitaTuner_Shell.suprx
*NPXS10015
ur0:tai/VitaTuner_Settings.suprx
```

See the [installation and recovery guide for the Alpha 2 baseline](Docs/INSTALLATION.md). Check [GitHub Releases](https://github.com/WolffsRoom/VitaTuner/releases) for public packages when they become available.

## Plugin file structure

| Component | Role |
|---|---|
| VitaTuner_Kernel.skprx | Privileged clock control and telemetry |
| VitaTuner_Shell.suprx | HUD, Quick Menu, adaptive policy, sessions and profiles |
| VitaTuner_Settings.suprx | Native Settings integration |
| psvshell_plugin.rco | Native ScePaf UI resource |
| locales/*.tsv | 20 language catalogs |

See [Plugin structure](Docs/PLUGIN-STRUCTURE.md) for the installed paths, runtime files and development tree.

## Data and Persistence

Configuration lives in ur0:data/VitaTuner. The installer preserves existing HUD preferences, ACE and global settings, profile records, session history, learned clock memory and diagnostic logs. Experimental Manual pairs are temporary. The power-session CSV retains nominal and physical clock observations, FPS, P90, recovery state, battery current and invalid-sample reasons.

## Advanced Clock Research

Physical Clock Lab results disproved API aliases as additional hardware clock states. The direct ARM divider and GPU selector experiments then confirmed distinct configurations. The v0.43 suite completed 81 stages, 972 ARM timings and 405 GPU samples. All tested restores were verified, with no GL errors. The v0.44 RE4 pilot confirmed 147 physical clock snapshots, including 42 samples at nominal CPU420/GPU190 averaging 29.97 FPS. No controlled battery comparison was possible.

See [Advanced clock research](Docs/ADVANCED-CLOCK-RESEARCH.md) and [Changelog](Docs/CHANGELOG.md). Nominal Extended labels are relative estimates. No evidence establishes CPU above nominal 500 MHz or GPU above 222 MHz.

## Current Status and Limitations

- **master** contains the v0.46.2 Alpha 2 public source baseline and updated v0.64 development documentation. The v0.64 source and VPK are still local development work. This documentation update does not publish a new release.
- Native compilation, shader compilation, policy tests, history parser tests, UI alignment tests and VPK integrity checks passed for the latest development package. Retail validation of the new 3D workload, full six-round comparison, clock restoration, shadows and LiveArea lifecycle is still pending.
- The LiveArea startup-frame issue has not been conclusively resolved. Resource retirement is a mitigation rather than proof of the cause.
- Graph visibility in screen recordings remains an open investigation. The experimental capture-specific composition path is disabled in the current build.
- FPS measures framebuffer submissions in the plugin, not necessarily unique frames or GPU execution time. Smart FPS Target remains heuristic. Direct GPU busy utilization is not implemented.
- Battery autonomy gains require comparable unplugged gameplay and valid power telemetry. The old 2D and new 3D benchmark workloads cannot be compared directly.
- Intermediate GPU clocks remain disabled in games. Experimental CPU clocks can still cause instability. Restoration is best effort and cannot be guaranteed during a driver hang.

## Credits

### Foundations and System Research

- **[GrapheneCt](https://github.com/GrapheneCt)**: [PSVshellPlus](https://github.com/GrapheneCt/PSVshellPlus), the original clock/profile infrastructure and native integration, and [Vita Development Suite Ext](https://github.com/GrapheneCt/Vita-Development-Suite-Ext).
- **[Electry](https://github.com/Electry)**: [PSVshell](https://github.com/Electry/PSVshell), original HUD layout and clock-control reference.
- **[Yifan Lu](https://github.com/yifanlu)** and [HENkaku contributors](https://github.com/henkaku/henkaku): Vita system research, taiHEN and native Settings integration references.
- **[RaanGi](https://github.com/RaanGi/PSVshell)**: intermediate CPU frequency research reference. Reference for intermediate clock research, current points use independently validated driver configurations.
- **[VitaSDK contributors](https://github.com/vitasdk)**: platform documentation, tooling and the Vita homebrew development ecosystem.

### VitaTuner Development

- **[WolffsRoom](https://github.com/WolffsRoom)**: project development, native interface extensions, Adaptive Clock Engine, Smart Clock Memory, benchmarking, session tracking and hardware integration.

### Special Thanks

A special thank you to **[Catchuru Preto](https://www.youtube.com/@catchurupreto8603)**, my Brazilian friend, for helping refine the idea behind VitaTuner and explore the capabilities and limitations of the PS Vita hardware. His insights and discussions helped shape the project.

The VitaTuner logo takes visual inspiration from RivaTuner.

Lock-screen page identification research reference: [Engram](https://github.com/chazzarchibald-ops/engram-vita). No Engram plugin is required.

VitaTuner is based on the [MIT-licensed PSVshellPlus](https://github.com/GrapheneCt/PSVshellPlus). The original copyright notice is preserved in [LICENSE](LICENSE). External references are credited separately from incorporated code and retain their respective licenses.
