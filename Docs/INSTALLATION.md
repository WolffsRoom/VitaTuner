# Installation

**Two optional methods.** Use matching v0.46.2 files, on a taiHEN-enabled PlayStation Vita. The experimental build is compiled but not yet validated on physical hardware. Back up your existing data and configuration. Do not mix versions. Download the matching VPK or manual ZIP from [v0.46.2 Alpha 2](https://github.com/WolffsRoom/VitaTuner/releases/tag/v0.46.2-alpha.2). Do not use the automatically generated GitHub source archives as installation packages.

## Option A: VPK installer (recommended)

1. Transfer VitaTuner-Installer-v0.46.2.vpk to the Vita and install it with VitaShell.
2. Open VitaTuner Installer from LiveArea. It identifies the active configuration (ux0:tai/config.txt if present, otherwise ur0:tai/config.txt), validates all 24 bundled files, and lists recognized conflicting clock plugins.
3. Optionally press Triangle to enable the one-time post-reboot verification (off by default). Press X to confirm or Circle to cancel. The installer backs up the current configuration and any files it will replace, stages and verifies the new files, and commits the configuration last.
4. After SUCCESS, the installer syncs storage and requests a cold reset following a five-second countdown. If synchronization or reset fails, reboot manually. Installing the VPK alone is not sufficient: run the installer.
5. Hold PS to open Quick Menu. Use Settings > VitaTuner to customize the HUD and ACE.
6. Start testing with conventional clocks first. Enable the experimental option only if you accept the possibility of a freeze. Test Manual Extended and ACE separately.

The installer comments active entries for known PSVshell, PSVshellPlus, PSVshellPlusNew, LOLIcon and lolita500/lolita444 filenames. It does not delete other plugins. Unknown renamed competitors cannot be identified automatically; disable them manually if necessary. Other Quick Menu and status-bar tweaks are preserved, but may still have compatibility issues. The installer preserves existing settings, profiles, logs and unrelated taiHEN entries. It does not install the validation/benchmark VPK.

### Optional post-reboot verification

If enabled, unlock the Vita after reboot and wait in LiveArea. The matching Shell consumes a one-time request, writes a verification result and attempts to reopen the installer once. It waits at least ten seconds and does not intentionally launch over a game or visible lock screen. If reopening fails, open the installer yourself and press Square. There is no permanent auto-start entry.

The report checks the 24 installed files, active configuration, Shell startup, kernel clock queries, CPU telemetry and physical register readback. It does not apply experimental clocks. Settings integration, HUD and gameplay must still be checked manually. A basic pass is not proof of stability. If runtime results are missing, inspect shell.log for INSTALL_VERIFY events. An incomplete claim needs investigation before another automatic check can be scheduled.

## Option B: manual ZIP

Extract VitaTuner-v0.46.2-manual.zip. Copy the three modules to ur0:tai/ and the resource and locales to ur0:data/VitaTuner/. Merge the following entries into the corresponding existing sections of the active configuration. Do not replace config.txt wholesale.

    *KERNEL
    ur0:tai/VitaTuner_Kernel.skprx
    *main
    ur0:tai/VitaTuner_Shell.suprx
    *NPXS10015
    ur0:tai/VitaTuner_Settings.suprx

Comment competing clock plugins with #, preserve other entries, then reboot. Existing settings and profiles are not part of the manual ZIP.

## Recovery / uninstall

The installer creates ur0:data/VitaTuner/installer-backups/<id>/manifest.txt and numbered .bak files. The manifest maps each backup to its original path and marks whether it existed. On a reported failure, rollback is attempted. If interrupted, do not assume rollback completed: restore config and existing files from the matching backup, remove only VitaTuner files marked ABSENT if rolling back a fresh install, and reboot. Temporary .vtnew/.vtold files may remain after interruption. If a boot problem occurs, use your taiHEN plugin-bypass/recovery procedure and restore the previous config. To uninstall, comment the three VitaTuner entries, restore competing entries only if wanted, and reboot. Keep data unless deliberately removing it. Do not delete other plugins. Recovery from a power loss or system hang is not guaranteed.

## Experimental clocks

Settings > VitaTuner > ACE > Experimental CPU clocks (ACE / Manual). Default off on fresh install. Intermediate GPU clocks are unavailable in this stability build. For ACE, open a game and select an adaptive profile. For Manual, select Manual and use CPU arrows in Complete Quick Menu while a game is running (CPU 222–500 and GPU 111–222). Temporary experimental pair locks both domains. Saving an experimental profile is blocked. Changing modes or unlocking attempts to restore the preceding configuration. Foreground handoff and resume release ownership and return experimental ARM to a conventional anchor where possible. Nominal extended MHz labels are rounded throughput estimates. Experimental modes may freeze; an unexpected reboot during a guarded session disables the option. No clocks above nominal 500 CPU or 222 GPU.
