# Advanced clock research

Retail observations: requests 126/147, 181/209, 251/292, 389 reused the conventional ARM register pairs for 166, 222, 333, 444. Request 468 rejected. Nominal 500 selected ARM 15 with zero divisor register and about 12.55% throughput improvement versus 444. PMU disabled, so absolute MHz are not established.

v0.43 tested 12 direct ARM selector/divisor pairs in three bracketed repetitions (972 timings, same core). Six selected for Extended: 7/4 (nominal 245), 7/2 (285), 7/1 (310), 14/3 (360), 14/2 (385), 14/1 (420). Rounded from throughput estimates. GPU selectors 3,4,5,6,7 had 405 samples in total with CPU444/BUS222/XBAR111. Selector 4 improved fill/texture throughput by about 18% versus 111, selector 6 by about 13% versus 166. Nominal labels 133 and 190 based on inverse-time interpolation, not absolute measurement. No GL errors and direct restorations verified. No evidence of >500 CPU or >222 GPU.

v0.44 in-game RE4: extended 29.27 FPS / median P90 35.83 ms (147 samples), conventional 29.28 FPS / 35.32 ms (220 samples in a later segment). All extended physical mappings verified. 42 samples at nominal CPU420/GPU190 sustained 29.97 FPS. Fallback triggered by three missing telemetry ticks. Different scene segments and no valid discharge readings: not a controlled efficiency comparison.

v0.45 adds controlled recovery, faster bounded stepping, detailed diagnostics, and Manual Extended. Driver or register mismatch continues to block experimental use for the session. No raw PLL or voltage writes. No sustained stability or measured battery gain established. GPU utilization research remains separate. See changelog and installation for the current status.

## Stability follow-up (v0.46.2)

A reported GPU crash during experimental ACE gameplay was confirmed by a game-process graphics dump. No page fault was indicated by the captured BIF/MMU fields. The dump alone cannot establish the clock transition as the cause. Intermediate GPU selectors are temporarily disabled in gameplay while conventional GPU states and optional ARM Extended remain available. The developer validation interface retains research points but should not be used during stability isolation. No measured battery-life improvement or proven long-term stability is claimed.
