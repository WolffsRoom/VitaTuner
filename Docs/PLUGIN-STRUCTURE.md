# Plugin structure

| File or directory | Role |
|---|---|
| ur0:tai/VitaTuner_Kernel.skprx | Kernel module, clock locks, standard clock APIs, frame submissions, CPU/memory/battery sampling, restricted driver access and physical register checks |
| ur0:tai/VitaTuner_Shell.suprx | SceShell integration, HUD, Quick Menu, native graphs, profile handling, ACE and Manual Extended, session and benchmark processing |
| ur0:tai/VitaTuner_Settings.suprx | Native Settings integration in NPXS10015, configuration and localized option labels |
| ur0:data/VitaTuner/psvshell_plugin.rco | Native ScePaf widget and style resource shared by Quick Menu and HUD |
| ur0:data/VitaTuner/locales/*.tsv | 20 language catalogs |
| ur0:data/VitaTuner/settings.bin | Runtime HUD and graph preferences |
| ur0:data/VitaTuner/ace.bin | ACE configuration and conventional range limits |
| ur0:data/VitaTuner/ace_experimental.bin | Experimental opt-in switch |
| ur0:data/VitaTuner/ace_experimental.guard | Recovery marker while a direct experimental clock is active |
| ur0:data/VitaTuner/global.bin | Global/default profile policy |
| ur0:data/VitaTuner/experience.bin | Smart target, battery policy and related experience settings |
| ur0:data/VitaTuner/clock_memory.bin | Learned stable clock history |
| ur0:data/VitaTuner/profiles/ | Per-title conventional profile records |
| ur0:data/VitaTuner/power_sessions/ | CSV gameplay metrics and power diagnostics |
| ur0:data/VitaTuner/clock_lab_series/ | Raw clock validation series |
| ur0:data/VitaTuner/shell.log and settings.log | Diagnostic events |
| ur0:data/VitaTuner/installer.verify.request, .claim, .receipt, .result | Optional versioned one-shot verification records, consumed without a persistent auto-launch entry |
| ur0:data/VitaTuner/installer-backups/ | Verified installer backups and restore manifest |
| ux0:data/VitaTuner/GpuBench/ | Optional Validation app journals and benchmark CSVs |

## Development structure

PSVshellPlus_Kernel/ contains privileged clock control and telemetry. PSVshellPlus_Shell/ contains native UI, tracker, profile and policy integration. PSVshellPlus_Settings/ contains the native settings module and XML. Shared/ contains common data formats, ACE, recovery, hardware point maps, benchmarks and preferences. Localization/ contains catalogs. Tools/Installer/ builds the self-contained VPK and tests the config editor. Tools/GpuBench/ builds the separate optional Validation app. Tools/ includes host analysis and build helpers. Tests/ contains host policy and data tests. Docs/ contains architecture, changelog, provenance and research. Installable binaries are distributed in the Alpha pre-release. The current source tree is available on master. See [BUILD.md](BUILD.md) for build instructions and dependencies.
