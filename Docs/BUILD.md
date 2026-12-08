# Building VitaTuner

The current source snapshot corresponds to the v0.45 development implementation used for Alpha 1. It includes the kernel, shell and native Settings modules, shared policies, RCO XML/textures, localization catalogs, installer and GPU validation application. Build dependencies and generated artifacts are not committed.

## Plugin modules and native resources (Windows)

The tested build path is the Python driver in Tools/build_dev.py. It uses:

- Python 3.
- A lawfully available PS Vita SDK 3.570 with the SNC compiler and linker.
- [Vita Development Suite Ext](https://github.com/GrapheneCt/Vita-Development-Suite-Ext), with its SDK extension directories and RCO compiler. The development setup used revision fe47f5cc1fc88fe7a2bd62192c4e775e4db1d231 as a reference. Install the required headers, stubs and tools separately.
- Compatible vita-unmake-fself and vita-make-fself utilities for packaging and ELF round-trip verification.

Run from the repository root, replacing the example paths with your local paths:

```powershell
python Tools/build_dev.py --sdk "C:/path/to/sdk" --ext "C:/path/to/vdsuite-ext/sdk" --unmake "C:/path/to/vita-unmake-fself.exe" --make "C:/path/to/vita-make-fself.exe"
```

If --ext is omitted the script uses _deps/vdsuite-ext/sdk. The script compiles all three modules, generates the kernel export stub from lib.emd, links and verifies ARM ELF/FSELF segments, and builds the RCO from the checked-in XML and texture sources.

Outputs:

- _build/snc/VitaTuner_Kernel.skprx
- _build/snc/VitaTuner_Shell.suprx
- _build/snc/VitaTuner_Settings.suprx
- _build/rco/psvshell_plugin.rco

The upstream Visual Studio solution and project files are retained for reference. The Python build driver is the verified path for the current three-module architecture. The legacy project files alone are not a complete VitaTuner build workflow.

## Installer VPK and GPU Validation app (VitaSDK)

Install [VitaSDK](https://vitasdk.org/) and CMake in a supported build environment such as Linux or WSL. The installer also requires the debugScreen sample provided by the VitaSDK distribution, and the GPU validation app requires compatible VitaGL and its linked dependencies. Use the appropriate licenses and install these separately. The main plugin modules use the native SNC/VDSuite build above, not VitaSDK alone.

After building the plugin modules, generate the 24-file payload and CRC manifest:

```bash
python3 Tools/Installer/prepare_payload.py
cmake -S Tools/Installer -B _build/installer -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake"
cmake --build _build/installer
```

The payload generator reads the locally built modules and RCO plus all 20 language catalogs. It produces Tools/Installer/payload/ and payload.h. Do not edit the generated manifest by hand. The resulting VPK is in _build/installer/.

Optional GPU Validation app (for developers, not required for VitaTuner):

```bash
cmake -S Tools/GpuBench -B _build/gpubench -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake"
cmake --build _build/gpubench
```

Set VITASDK and add its bin directory to PATH before running these commands. The validation app is experimental and requires matching plugin protocol support. See Tools/GpuBench/README.md.

## Host tests

Run from the repository root, with assertions enabled:

```bash
mkdir -p _build/host
gcc -std=c11 -O2 Tests/test_frametime.c -o _build/host/test_frametime
_build/host/test_frametime
gcc -std=c11 -O2 Tools/Installer/test_config.c -o _build/host/test_config
_build/host/test_config
```

## Verification and release notes

For this source publication, the host tests, all three module builds, ARM ELF/FSELF round-trip checks, RCO build and both VPK builds succeeded from the public working tree using separately installed local dependencies. The RCO matched the Alpha 1 artifact byte-for-byte. Rebuilt module containers differ in hashes from the previously published binaries, including build-path metadata and module fingerprints. A bit-for-bit reproducible build is not established.

The published Alpha 1 installer and manual ZIP have not been replaced. The original release tag was created before the source publication, so its automatically generated GitHub source archives contain the earlier documentation snapshot. Use the master branch to obtain the current source. Physical testing of v0.45 remains pending. See TESTING.md and INSTALLATION.md.

Proprietary SDKs, external dependency trees, local diagnostics, console backups and build outputs are intentionally excluded. Original PSVshellPlus and HENkaku MIT notices are preserved in LICENSE and Docs/HENkaku-LICENSE.txt. See PROVENANCE.md for attribution.
