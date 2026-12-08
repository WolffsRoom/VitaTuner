# Alpha 2 testing guide

This is a system-plugin pre-release, intended for testers familiar with VitaShell, taiHEN and recovery. It is not a recommendation to overclock beyond the supported nominal 500 MHz CPU and 222 MHz GPU limits. The experimental values are rounded throughput estimates, not measured absolute clock frequencies.

## Test checklist

- Test the VPK with optional verification disabled and enabled separately. Confirm backup creation, progress, successful reboot and one-shot reopening after unlock. If it does not reopen, use Square for verification manually.
- Install using either the VPK or manual ZIP. Confirm a successful reboot, native Settings entry, Quick Menu and normal HUD. Verify that existing profiles and unrelated plugins are preserved.
- Check the Minimal, Complete and DEV HUD layouts, graphs, gestures, lock screen and unlock. The HUD should hide on the lock screen and return after unlocking when enabled.
- Repeat LiveArea bubble launches and returns, first with HUD off, then with HUD and graphs enabled. Check startup artwork and responsiveness.
- Run a game using conventional Manual, then adaptive ACE. Check frame rate, frametime and game transitions.
- Optionally enable Experimental CPU clocks (ACE / Manual). In a game, test temporary manual points and verify that exiting or changing modes restores normal operation. Then test adaptive Extended separately. If the system freezes, restart and stop experimental testing until the logs can be reviewed.
- For power comparisons, replay the same route with the same target, brightness, sound, wireless settings and battery conditions. Unplug external power. Record at least five to ten minutes per mode. The new power diagnostics identify unavailable current samples. No battery-life improvement has been established.

## Bug reports

Open an issue at https://github.com/WolffsRoom/VitaTuner/issues with the exact build, PS Vita model, firmware, taiHEN setup, relevant plugins, title ID, mode, selected clocks, expected and observed behavior, and reproduction steps. State whether Extended was enabled. If possible attach relevant portions of ur0:data/VitaTuner/shell.log and settings.log, a matching power_sessions CSV, or an installer backup manifest when reporting an installation issue. Redact personal or sensitive details and paths before sharing. Do not post full unrelated configuration or secrets. For a boot failure, follow the recovery procedure in INSTALLATION.md.

Prior physical results are documented in ADVANCED-CLOCK-RESEARCH.md. v0.46.2 compiled successfully and host policy, protocol and config-edit tests passed. Physical testing remains pending. Intermediate GPU clocks are disabled in gameplay. Do not run direct GPU selector research during the stability test. There is no claim of broad firmware compatibility, direct GPU busy percentage or sustained experimental stability.
