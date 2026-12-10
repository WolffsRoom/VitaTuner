<p align="center">
  <img width="373" height="219" alt="VitaTuner Logo" src="assets/VitaTunerLogo.svg" />
</p>

<p align="center">
  <strong>Native Performance Monitoring, Benchmarking and Adaptive Clock Management</strong><br>
  Designed exclusively for PlayStation Vita.
</p>


<div align="center">
  <img src="https://img.shields.io/badge/STATUS-v0.46.2%20ALPHA%202-4c9aff?style=for-the-badge" alt="v0.46.2 Alpha 2">
  <img src="https://img.shields.io/badge/DEVELOPMENT-v0.51-8a63d2?style=for-the-badge" alt="v0.51 development build">
  <img src="https://img.shields.io/badge/PLATFORM-PS%20VITA-6f42c1?style=for-the-badge" alt="PlayStation Vita">
  <img src="https://img.shields.io/badge/INTERFACE-ScePaf-555555?style=for-the-badge" alt="ScePaf">
  <a href="LICENSE"><img src="https://img.shields.io/badge/LICENSE-MIT-2ea44f?style=for-the-badge" alt="MIT license"></a>
</div>

---

<details open>
<summary><b>Overview</b></summary>

- [What This Project Is](#what-this-project-is)
- [Development Preview: v0.51](#development-preview-v051)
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
- [Changelog](Docs/CHANGELOG.md)
- [Alpha testing guide](Docs/TESTING.md)
- [Build instructions](Docs/BUILD.md)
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

The interface uses **ScePaf**, Sony's native PlayStation Application Framework, directly inside the system Quick Menu and Settings application. No separate companion application is required for the core functionality.

## Alpha testing

> [!WARNING]
> **v0.46.2 Alpha 2** replaces the previous Alpha 1. This is a stability-focused test build, not a stable release. A GPU crash and LiveArea rendering/launch problems were reported in the earlier alpha. The new build temporarily disables intermediate GPU clocks in games, reduces clock-transition and HUD overhead, and adds a redesigned installer with optional post-reboot verification. The fixes and new installer workflow still require physical validation. Start with conventional clocks.

| Download | Installation |
|---|---|
| [VitaTuner Installer VPK](https://github.com/WolffsRoom/VitaTuner/releases/download/v0.46.2-alpha.2/VitaTuner-Installer-v0.46.2.vpk) | Recommended: review conflicts, optionally enable verification with Triangle, press X to install and reboot |
| [Manual ZIP](https://github.com/WolffsRoom/VitaTuner/releases/download/v0.46.2-alpha.2/VitaTuner-v0.46.2-manual.zip) | Copy files and merge the active taiHEN configuration manually |
| [SHA-256 checksums](https://github.com/WolffsRoom/VitaTuner/releases/download/v0.46.2-alpha.2/VitaTuner-v0.46.2-alpha.2-SHA256SUMS.txt) | Verify the two installation packages |

[Release notes](https://github.com/WolffsRoom/VitaTuner/releases/tag/v0.46.2-alpha.2) · [Installation and recovery](Docs/INSTALLATION.md) · [Testing guide](Docs/TESTING.md) · [Report a bug](https://github.com/WolffsRoom/VitaTuner/issues)

The public Alpha 2 source is available on master, including the three plugin modules, installer, validation application, shared policies and localization. See [Building VitaTuner](Docs/BUILD.md). Use the named VPK or manual ZIP to install, not GitHub's source archives.

## Development Preview: v0.51

> [!NOTE]
> The latest **local development build is v0.51**. The downloadable public alpha and matching source on master remain **v0.46.2 Alpha 2**. The following changes describe work in progress, not features already included in the public download. The new build has passed package and compilation checks; retail testing is still required.

### VitaTuner companion application

The redesigned Vita2D application brings installation, diagnostics and controlled benchmarking together in a native-resolution interface inspired by RivaTuner Statistics Server.

| Section | Purpose |
|---|---|
| Installation | Graphical configuration review, conflict detection, transactional backups, real installation progress and reboot confirmation |
| Diagnostics | Installed-file integrity, running Shell/Kernel response, clock readback, CPU and frame history, battery telemetry |
| ACE Benchmark | Controlled comparison of the actual ACE policy against two fixed clock pairs |
| Previews | Nine bundled HUD, Quick Menu and Settings screenshots |
| Settings | Opens the native Settings application after installation verification; select System > VitaTuner manually |
| Details | Opens the [VitaTuner project page](https://wolffsroom.github.io/WolffsStore/WolffsRoom/VitaTuner/) using the Vita's integrated web browser modal |

The v0.51 interface features a larger, size-calibrated font, a **VitaTuner** title with an italic *by Wolff's Room* signature, graphic PlayStation button prompts and a subtle rotating gear watermark. Square switches the companion UI between English and Brazilian Portuguese without changing the system language.

### HUD and clock management improvements

- One-line horizontal Simple HUD: FPS, frame time, four CPU core loads and peak, CPU/GPU/XBAR clocks, RAM, CDRAM and optional battery percentage.
- Optional category-based colors and a selectable graph beneath the text row.
- RAM and CDRAM consolidated into one memory graph with independent capacity bars.
- L + Select is the only HUD visibility shortcut. Opening the PS Quick Menu no longer intentionally reveals a hidden HUD.
- LiveArea follows the enabled Global clock profile; system apps retain system-managed behavior.
- Revised conventional manual GPU clock handling and removal of the experimental frequency laboratory from normal Settings and Quick Menu navigation.
- Existing intermediate CPU states are retained. GPU utilization is **not** available; Venezia counters refer to media processors, not PowerVR 3D activity.

### Frame pacing and controlled ACE benchmark

The development ACE policy evaluates P95 frame time and the proportion of long frames in addition to FPS and P90. This is intended to avoid unnecessary clock reductions when average FPS is acceptable but frame delivery is uneven.

The companion benchmark runs a repeatable silent synthetic CPU/GPU workload at a 30 FPS cap. It compares **ACE Auto**, **500 MHz CPU / 222 MHz GPU**, and **333 MHz CPU / 166 MHz GPU** in two mirrored passes, with 10 seconds of warm-up and 30 seconds of measurement per round.

Measured output includes FPS, 1% low, P90/P95, long-frame counts, sampled frequencies, current, voltage and estimated power when telemetry is valid. Brightness and radio conditions are confirmed manually. Battery, charger, temperature, volume and relevant clock conditions are monitored. Results are exported to ux0:data/VitaTuner/ControlledBench/. A bounded foreground test lease and explicit stop request are designed to restore prior clocks and locks at the end of a round.

This synthetic comparison is not a game benchmark. No battery-saving claim is made without a complete valid run and comparable conditions.

### Validation status

A previous physical RE4 session logged approximately 26 minutes of adaptive gameplay near the 30 FPS target, with substantial use of intermediate CPU states. It was not a controlled power comparison. The newer installer UI, HUD refinements, controlled comparison workflow, and updated LiveArea artwork still require physical validation. v0.51 changes the companion interface only; its plugin payloads and timed benchmark workload are identical to v0.50.

---

## Clock Management and Profiles

The following technical reference describes the currently published Alpha 2 unless explicitly labeled as development.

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

LiveArea and system apps use system-managed clocks in this stability build. VitaTuner does not automatically apply game clocks or locks there.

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

The overlay supports four corner positions, opacity, optional metric colors, OLED pixel shifting and a single selectable graph. Color is applied to text glyphs by category rather than changing the entire widget's appearance.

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

Hardware samples are collected approximately every 500 ms. Conventional clocks use system readback. Extended labels identify verified selector/divisor pairs with rounded nominal estimates. The existing 60 graphic planes are shared by all modes. Only eight small core text labels were added. The renderer caches unchanged geometry and colors. Venezia counter sampling is shared with DEV. The native graph system has been exercised on retail hardware. In v0.46.2 HUD updates are capped at 10 Hz and paused during foreground transitions. New stability changes await physical validation.

### HUD Visibility and Localization

L + Select or R + Start toggles the HUD without touch input. Optional auto-hide closes the HUD after ten seconds in games and Settings. A manual reveal restarts that interval. Vertical layouts slide toward their side of the screen, and horizontal layouts toward the upper or lower edge. Opening the Quick Menu also reveals the HUD. In v0.45 the HUD and graphs hide on the native lock screen and return after unlocking, unless HUD is Off. The selected layout, position, and preferences are preserved.

The full slide animation lasts 700 ms. Reversing the direction starts from the current position.

The controller shortcut uses non-consuming input polling, so the foreground application may also receive the original button combination.

The interface includes 20 language catalogs with English fallback. Settings descriptions explain the adaptive engine, clock locks, graphs, profiles and other options.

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

The graph/benchmark target can be selected independently of ACE's inferred target. The latest two results for each game are available for comparison in Settings, with individual metric rows and textual FPS indicators. CSV and JSON exports retain the recorded data for external analysis. Benchmark deletion operates on the selected title's benchmark records, not game saves or frequency profiles.

For meaningful comparisons, use the same game scene, route, duration, target and background conditions. A higher average FPS alone does not demonstrate smoother frame pacing or better battery efficiency.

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
| R + Start | Toggle HUD visibility |
| Settings > VitaTuner | Configure defaults, HUD, policies and history |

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
    B --> G[Clock and display services]
```

| Component | Implementation | Responsibility |
|---|---|---|
| Kernel plugin | `PSVshellPlus_Kernel/` | Clock hooks, process locks, frame sampling, benchmark accumulator and controller shortcuts |
| Shell plugin | `PSVshellPlus_Shell/` | Native ScePaf overlay, HUD lifecycle, profile transitions, ACE, benchmark export and session history |
| Settings plugin | `PSVshellPlus_Settings/` | Native Settings XML, configuration registry hooks and history pages |
| Shared | `Shared/` | Clock policy, record validation, frame statistics, preferences and persistence helpers |
| Resources | RCO / localization catalogs | Native layouts, textures and translated strings |
| Validation | `Tests/`, `Tools/` | Host-side policy tests, ARM build, FSELF and RCO verification |

The local implementation is written in C/C++ using taiHEN, ScePaf, Vita Development Suite Ext and the Vita development toolchain. The kernel and user modules communicate through explicit exported interfaces. The proprietary Sony SDK and extracted firmware resources are not included in this repository.

## Installation

Two optional methods: a self-contained **VitaTuner-Installer-v0.46.2.vpk** or the **VitaTuner-v0.46.2-manual.zip** package. The VPK installer checks the active taiHEN configuration, previews known clock-plugin conflicts, backs up existing files, verifies 24 components and comments only recognized competing entries. The installer uses a larger 16 x 16 terminal font, color-coded steps and a real progress bar. Triangle toggles optional post-reboot verification, X installs and requests a reboot, Square checks files, Circle exits. No third-party files are deleted.

Manual installation uses three modules in ur0:tai and the native resource plus language catalogs in ur0:data/VitaTuner. Merge the following entries into the active taiHEN configuration, preserving other entries:

```text
*KERNEL
ur0:tai/VitaTuner_Kernel.skprx
*main
ur0:tai/VitaTuner_Shell.suprx
*NPXS10015
ur0:tai/VitaTuner_Settings.suprx
```

See [the complete installation and recovery guide](Docs/INSTALLATION.md). Both packages are available from the [v0.46.2 Alpha 2 pre-release](https://github.com/WolffsRoom/VitaTuner/releases/tag/v0.46.2-alpha.2).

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

- **master** contains the public Alpha 2 source and documentation, plus the separately labeled development preview above.
- v0.46.2 host tests and build verification passed. The LiveArea/GPU stability changes, new installer layout, cold reset and one-shot post-reboot reopening still need physical validation.
- FPS measures framebuffer submissions, not necessarily unique frames or internal GPU execution time.
- Smart FPS Target is heuristic. Direct GPU busy utilization is not implemented.
- Battery autonomy gains require comparable, unplugged gameplay and valid current data.
- Intermediate GPU clocks are disabled in games pending investigation. Experimental CPU clocks can still freeze the console. Restoration is best effort, not guaranteed during a driver hang.
- The current public pre-release is v0.46.2 Alpha 2. Source is available on master and the matching release tag. The v0.51 local development build has not been published as a release or merged into the public source. Use the named release packages for installation.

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
