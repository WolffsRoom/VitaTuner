# Advanced Clock Research

Experimental work for the `teste` branch. No additional frequencies are enabled in the current baseline.

## CPU candidates

The [RaanGi/PSVshell implementation](https://github.com/RaanGi/PSVshell/blob/10f67095aa06c61cd264ef0148957e9ed50d2f8f/src/oc.c) and [PSVshell PR #28](https://github.com/Electry/PSVshell/pull/28) provide precedent for intermediate nominal CPU clocks:

| Existing range (MHz) | Candidate clocks (MHz) |
|---|---|
| 111–166 | 126, 147 |
| 166–222 | 181, 209 |
| 222–333 | 251, 292 |
| 333–444 | 389 |
| 444–500 | 468 |

These are community-defined values, not independently measured frequencies on the VitaTuner test device.

Both upstream implementations use the ScePervasive clock selector, but the arguments used for the nominal 500 MHz mode differ. The selector semantics, firmware compatibility and actual clock must be verified before integration. Cached ScePower readback alone is insufficient evidence.

## Validation plan

- [ ] Confirm the firmware and clock selector semantics through read-only inspection.
- [ ] Calibrate CPU cycle measurements against an independent timer at existing frequencies.
- [ ] Prepare an isolated opt-in test with explicit restoration of a known clock on exit.
- [ ] Validate each candidate individually, including throughput, temperature and stability.
- [ ] Check suspend/resume and application transitions.
- [ ] Integrate only validated points into the CPU selector, profile validation and ACE.
- [ ] Verify upstream licensing and retain appropriate attribution.

No experimental clocks at boot or in LiveArea, no voltage changes, and no additional GPU, BUS or XBAR frequencies until supported by evidence.

## References

- [GrapheneCt/PSVshellPlus](https://github.com/GrapheneCt/PSVshellPlus) — VitaTuner's base.
- [Electry/PSVshell](https://github.com/Electry/PSVshell) — clock management reference.
- [RaanGi/PSVshell](https://github.com/RaanGi/PSVshell) — intermediate CPU clock precedent.
- [VitaSDK SceGrab kernel API](https://docs.vitasdk.org/group__SceGrabKernel.html) — GPU selector reference, not proof of new GPU frequencies.
