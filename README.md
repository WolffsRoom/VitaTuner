<p align="center">
  <img width="373" height="219" alt="VitaTuner Logo" src="https://github.com/user-attachments/assets/f78289a3-a049-4f6b-8480-c0bbf84b3a9a" />
</p>

<p align="center">
  <strong>Native Performance Monitoring, Benchmarking and Adaptive Clock Management</strong><br>
  Designed exclusively for PlayStation Vita.
</p>

<p align="center">
  <em>Fine-tuned performance. Measurable results. A truly native Vita experience.</em>
</p>

<div align="center">
  <img src="https://img.shields.io/badge/STATUS-IN%20DEVELOPMENT-4c9aff?style=for-the-badge" alt="In development">
  <img src="https://img.shields.io/badge/PLATFORM-PS%20VITA-6f42c1?style=for-the-badge&amp;logo=playstation&amp;logoColor=white" alt="PlayStation Vita">
  <img src="https://img.shields.io/badge/INTERFACE-ScePaf-555555?style=for-the-badge" alt="ScePaf">
  <a href="LICENSE"><img src="https://img.shields.io/badge/LICENSE-MIT-2ea44f?style=for-the-badge" alt="MIT license"></a>
</div>

---

<details open>
<summary><b>Overview</b></summary>

- [What This Project Is](#what-this-project-is)
- [Clock Management and Profiles](#clock-management-and-profiles)
- [ACE — Adaptive Clock Engine](#ace--adaptive-clock-engine)
- [Smart Clock Memory](#smart-clock-memory)
- [Native Interface and HUD](#native-interface-and-hud)
- [Benchmarking](#benchmarking)
- [Session History](#session-history)
- [Controls](#controls)

</details>

<details open>
<summary><b>Development</b></summary>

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

> [!NOTE]
> VitaTuner is under active development. This repository currently documents the local development project. Source publication and public packages are pending. There are no public releases yet.

## Clock Management and Profiles

The existing PSVshellPlus kernel framework provides discrete frequency selection and per-process locks. A lock is intended to prevent ordinary system clock requests from overriding the selected frequency while the corresponding application is active.

| Domain | Supported manual states (MHz) | Purpose |
|---|---|---|
| CPU (ARM Cortex-A9) | 41, 83, 111, 166, 222, 333, 444, 500 | Game logic, simulation, CPU-side rendering and system workload |
| GPU (PowerVR ES4) | 41, 55, 83, 111, 166, 222 | Graphics processing |
| XBAR | 83, 111, 166 | Internal interconnect bandwidth |

The nominal 500 MHz CPU state is inherited from the upstream low-level clock implementation; actual or reported frequency can differ from its label. BUS control exists in the inherited kernel interface, but is not exposed as an independent Quick Menu selector in the current design.

### Performance Profiles

| Profile | CPU (MHz) | GPU (MHz) | Behavior |
|---|---:|---:|---|
| Manual | User-selected | User-selected | No adaptive intervention |
| Performance | 500 | 222 | Fixed maximum supported profile clocks |
| Automatic (ACE) | 222–500 | 111–222 | Dynamically seeks efficient clocks within the full adaptive range |
| Autonomy | 222–333 | 111–166 | Adaptation within a lower-frequency range |
| Custom | User-defined limits | User-defined limits | Adaptive or fixed operation; fixed uses the configured minimum |

The adaptive engine currently steps through CPU states 222, 333, 444 and 500 MHz and GPU states 111, 166 and 222 MHz. It does not modify XBAR dynamically. The battery-oriented profile trades some performance headroom for lower allowed frequencies; it does not guarantee the same FPS as Performance mode.

A saved per-game profile takes precedence over the default profile. The Quick Menu can override the current game's mode, and selecting the active preset again returns to Manual. Global clock configuration is managed separately in Settings.

### LiveArea Policy

LiveArea is handled independently of game adaptation. Automatic mode restores a configured baseline rather than interpreting system animations as a game workload. The fallback baseline is 333 MHz CPU / 166 MHz GPU / 111 MHz XBAR.

Performance selects 500/222 MHz, Autonomy applies reduced CPU/GPU limits and Custom uses its configured fixed minimum or adaptive maximum. Manual changes in LiveArea can remain in effect during the current session. Application transitions restore the applicable policy instead of leaving the shell at the last game's reduced clocks.

## ACE — Adaptive Clock Engine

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

To infer 30 FPS, the detector looks for a sustained cadence close to 33.3 ms, rather than simply observing a low frame rate. The current implementation requires 20 consecutive qualifying observations, with the average near 30 FPS, P90 between 31 and 36 ms, at least 85% of intervals near the expected cadence, and CPU peak below 85%.

A clear high-frame-rate observation can select 60 FPS after the initial observation period; otherwise the detector falls back to 60 FPS after 60 valid observations. If a workload previously classified as 30 FPS reaches at least 42 FPS, ACE switches the target to 60 FPS.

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
| Failed probe | Restore the previous clock pair immediately; block the failed axis for 30 valid policy ticks |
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

The indicator represents the controller's current state; it is not a direct measurement of GPU utilization.

## Smart Clock Memory

Smart Clock Memory is an optional optimization layer for ACE. It stores previously observed efficient CPU/GPU pairs for a specific game, mode, FPS target, clock limits and XBAR state.

A record becomes eligible only after at least 30 consecutive stable observations at a reduced frequency pair. The stored record is validated using its configuration, title identifier and checksum.

On the next compatible session, ACE still starts at maximum allowed clocks. After an initial warm-up, it approaches the remembered frequencies one step at a time, validating the result. An unstable trial is rolled back; incompatible or failing records are rejected.

Memory learning and memory-driven trials are suspended while benchmarking. Ordinary ACE control can continue during a benchmark if an adaptive profile is active.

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
| Off | No overlay | — |
| Simple | FPS and selected extra information; always white | Compact |
| Mini | Essential performance, clocks and memory information | Vertical / horizontal |
| Full | Extended CPU, memory, frequency, application and ACE information | Vertical / horizontal |
| DEV | Additional Venezia and battery diagnostics | Vertical / horizontal |

Horizontal layouts organize metrics into columns to use the screen width. Available fields depend on the selected mode and hardware.

The overlay supports four corner positions, opacity, optional metric colors, OLED pixel shifting and a single selectable graph. Color is applied to text glyphs by category rather than changing the entire widget's appearance.

### Graph and Monitoring Data

| Metric | Source / meaning |
|---|---|
| Frame time / FPS history | Recent framebuffer submission intervals |
| CPU load | Sampled CPU utilization, including peak load |
| RAM / CDRAM | Memory partition usage; not a game's private allocation total |
| CPU / GPU clock | System-reported frequency |
| Battery discharge | Current measurement when supported by the device |

Hardware graph samples are collected approximately every 500 ms. The graph renderer is shared between HUD modes to avoid duplicating a large number of native widgets. An unavailable measurement is not equivalent to zero utilization.

### HUD Visibility and Localization

L + D-pad Right or R + Square toggles the HUD without touch input. Optional auto-hide closes the HUD after ten seconds in games and Settings; a manual reveal restarts that interval. Vertical layouts slide toward their side of the screen, and horizontal layouts toward the upper or lower edge. Opening the Quick Menu also reveals the HUD.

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
| L + D-pad Right | Toggle HUD visibility |
| R + Square | Toggle HUD visibility |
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

## Data and Persistence

The project keeps its runtime configuration separate from the original PSVshell/PSVshellPlus data.

```text
ur0:data/VitaTuner/
  settings.bin          HUD and display preferences
  ace.bin               Adaptive profile configuration
  experience.bin        Interface mode and battery/session policy
  global.bin            Global clock profile
  profiles/             Per-title clock profiles
  clock_memory/         Optional learned clock records
  benchmarks/           CSV/JSON exports and latest per-title results
  session_history/      Bounded 25-slot session history
  locales/              External UTF-8 language catalogs
  shell.log             Shell diagnostics
  settings.log          Settings diagnostics
```

Versioned records, validation and temporary-file replacement with backup handling are used for configuration and history persistence. Compatible legacy PSVshellPlus profile records can be imported after validation; existing third-party profile directories should be preserved.

## Advanced Clock Research

The currently supported clock table is inherited from PSVshellPlus and PSVshell. Community research, particularly [RaanGi's PSVshell fork](https://github.com/RaanGi/PSVshell) and [PSVshell PR #28](https://github.com/Electry/PSVshell/pull/28), provides a basis for investigating intermediate CPU states.

| Current range (MHz) | Research candidates (MHz) |
|---|---|
| 111–166 | 126, 147 |
| 166–222 | 181, 209 |
| 222–333 | 251, 292 |
| 333–444 | 389 |
| 444–500 | 468 |

These candidates are **not enabled** in VitaTuner's normal frequency table. The low-level selector arguments used by the two upstream implementations differ, and a cached frequency value is not independent proof of the hardware clock.

The experimental branch will focus on confirming selector semantics, calibrating clock measurements, testing one candidate at a time and checking stability before integrating validated states into ACE. Additional GPU or interconnect states have not been established.

See the [Advanced Clock Research document](https://github.com/WolffsRoom/VitaTuner/blob/teste/Docs/ADVANCED-CLOCK-RESEARCH.md) for the validation plan.

## Current Status and Limitations

| Branch | Purpose |
|---|---|
| [master](https://github.com/WolffsRoom/VitaTuner/tree/master) | Main project documentation and intended development baseline |
| [teste](https://github.com/WolffsRoom/VitaTuner/tree/teste) | Experimental development and clock research |

- The native HUD, colored metrics and automatic hiding have been exercised on physical Vita hardware. The latest local changes still require integration testing.
- Host tests cover core data formats, frame timing, adaptive policy and other isolated logic. Build verification does not establish runtime correctness on a console.
- FPS measures framebuffer submissions, not necessarily unique rendered frames, engine simulation rate or internal GPU execution time.
- The smart target detector cannot guarantee correct classification of every workload. ACE cannot create performance headroom beyond the selected frequency limits.
- Battery readings and sampled utilization are approximate; lowering clock frequency does not imply a proportional battery-life increase.
- Experimental clocks, direct GPU utilization research and broader firmware compatibility remain work in progress.
- No public release, installation package or source build instructions are available yet.

## Credits

### Foundations and System Research

- **[GrapheneCt](https://github.com/GrapheneCt)** — [PSVshellPlus](https://github.com/GrapheneCt/PSVshellPlus), the original clock/profile infrastructure and native integration, and [Vita Development Suite Ext](https://github.com/GrapheneCt/Vita-Development-Suite-Ext).
- **[Electry](https://github.com/Electry)** — [PSVshell](https://github.com/Electry/PSVshell), original HUD layout and clock-control reference.
- **[Yifan Lu](https://github.com/yifanlu)** and [HENkaku contributors](https://github.com/henkaku/henkaku) — Vita system research, taiHEN and native Settings integration references.
- **[RaanGi](https://github.com/RaanGi/PSVshell)** — intermediate CPU frequency research reference; candidate clocks are not incorporated into the current controller.
- **[VitaSDK contributors](https://github.com/vitasdk)** — platform documentation, tooling and the Vita homebrew development ecosystem.

### VitaTuner Development

- **[WolffsRoom](https://github.com/WolffsRoom)** — project development, native interface extensions, Adaptive Clock Engine, Smart Clock Memory, benchmarking, session tracking and hardware integration.

VitaTuner is based on the [MIT-licensed PSVshellPlus](https://github.com/GrapheneCt/PSVshellPlus). The original copyright notice is preserved in [LICENSE](LICENSE). External references are credited separately from incorporated code and retain their respective licenses.
