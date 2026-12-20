# Oasis Client Patch — Phase 1B (log-only probe)

**Project:** oasis-client
**Target:** Rec Room build 20240709 (PC, x64, Unity IL2CPP)
**Phase:** 1B — recon/log-only, no patching

## What this phase does

Builds a log-only proxy DLL (`version.dll`) that:

1. Loads automatically when Rec Room starts (placed in the game folder as `version.dll`).
2. Provides thunks for all 17 `version.dll` exports, forwarding calls to the real
   `C:\Windows\System32\version.dll` loaded at runtime via `LoadLibrary`.
   No `.def` forwarding (which could resolve back to our own DLL).
3. In `DllMain`, checks if the host process is `RecRoom.exe`. If not, acts as a
   transparent proxy only (no probe).
4. From `DllMain`, logs the proxy DLL load timestamp, then spawns a worker thread.
5. The worker thread resolves all `il2cpp_*` exports **by name** from `GameAssembly.dll`
   (no hardcoded offsets), waits for il2cpp init step-by-step, attaches the thread,
   then runs the probe.
6. Uses a **safe two-step scan**: Step 1 lists all static string fields by NAME only
   (no reads, no class initialization risk). Step 2 reads values ONLY for fields
   listed in `oasis.ini [Scan] approved_fields`.
7. Logs to `oasis.log` next to the DLL.
8. Does **not** patch, hook, or redirect anything. EasyAntiCheat is not touched.

## Repository layout

```
oasis-client/
├── CMakeLists.txt            # CMake build (x64, Release)
├── .github/workflows/build.yml  # GitHub Actions CI
├── oasis.ini                 # Configuration (host, build guard, scan fields, logging)
├── oasis.log.example         # EXAMPLE: fake/sample data only, not real output
├── README.md                 # This file
├── deploy.bat                # Build + copy DLL + ini to game folder (Windows)
├── push.bat                  # Git commit + push to GitHub (Windows, plain git)
├── .gitignore                # Never commit game files or build output
├── THIRD_PARTY.md            # No third-party libraries used
├── PHASE1B_REPORT.md         # Full Phase 1B report
├── PHASE1_RECON_REPORT.md    # Phase 1 report (retained)
├── include/oasis/            # Public headers
│   ├── config.h
│   ├── il2cpp.h
│   ├── logger.h
│   ├── phase1b.h
│   └── sha256.h
└── src/                      # Implementation
    ├── dllmain.cpp           # DLL entry + version.dll thunks + worker thread
    ├── phase1b.cpp           # Log-only probe logic
    ├── il2cpp.cpp            # il2cpp export resolution + two-step scan
    ├── logger.cpp            # Timestamped file logger
    ├── config.cpp            # INI reader
    └── sha256.cpp            # SHA-256 (FIPS 180-4, from scratch)
```

## Build guard (build 20240709)

`oasis.ini` records the **size** and **SHA-256** of
`RecRoom_Data/il2cpp_data/Metadata/global-metadata.dat`:

- Size: `38533696`
- SHA-256: `21373e91d7ba6476e7c2b2dee77b91239e63b68169bcbd93d08d344dcc080ca2`

In Phase 1B these are logged only. Enforcement happens in Phase 3.

## Safe two-step scan

Step 1 lists ALL static string fields by name (no reads). Step 2 reads values
ONLY for fields in `oasis.ini [Scan] approved_fields`. Leave it empty for safe mode.

Example `oasis.ini`:
```ini
[Scan]
approved_fields = RecRoom.RecNet.NameServerConfig.NameServer
```

## Building

### Option 1: GitHub Actions (recommended — no VS install needed)
Push to the repo; `.github/workflows/build.yml` builds on `windows-latest` and
uploads `version.dll` + `oasis.ini` as artifacts.

### Option 2: Local (Visual Studio 2022 + C++ workload, x64)
```
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Output: `build/bin/Release/version.dll`

## Deploying

1. Copy `version.dll` and `oasis.ini` into the Rec Room game folder (next to `RecRoom.exe`).
2. Launch Rec Room. Check `oasis.log` next to the DLL.

Use `deploy.bat` to build and copy in one step.

## What to test (Phase 1B)

- Rec Room launches and reaches the title screen (no crash from our proxy).
- `oasis.log` is created next to the DLL with timestamps and export resolution.
- The log shows il2cpp init steps with timestamps.
- The log lists all matching static string fields (all classes, name-only).
- The log shows build-guard size + SHA-256 values.
- EasyAntiCheat is NOT disabled or touched (we don't interact with it).
- If you launch a non-RecRoom exe with version.dll present, it acts as a transparent proxy.

## After Phase 1B

Stop and await review of `oasis.log` and `PHASE1B_REPORT.md` before proceeding to Phase 2
(redirect the name server to `https://ns.recora-test.world`).
