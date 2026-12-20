# Oasis Client Patch — Phase 1B Report (log-only probe)

**Target:** Rec Room build 20240709 (PC, x64, Unity IL2CPP)
**Phase:** 1B — recon/log-only, no patching
**Status:** Source code written under `C:\dev\oasis-client\`. Code has NOT been built or run locally (no Visual Studio on this machine). Awaiting your build + real logs.

---

## TERMINOLOGY (important)

- **"Confirmed in file"**: Determined by inspecting the real game files (GameAssembly.dll, global-metadata.dat, version.dll, boot.config, Screen.bat) using byte scans / PE parsing / direct file reads. NOT runtime-tested.
- **"Tested at runtime"**: Has NOT been done. Will be confirmed when you build, deploy, and run the game, then send me the logs.

Nothing in this report is claimed as "tested at runtime" yet.

---

## 1. What was built

A log-only proxy DLL source tree (`oasis-client/`) that:

- Is built as `version.dll` and deployed to the game folder as `version.dll`.
- Provides thunks for all 17 `version.dll` exports, forwarding calls to the real
  `C:\Windows\System32\version.dll` loaded at runtime via `LoadLibrary`.
  No `.def` forwarding (which could resolve back to our own proxy DLL).
- In `DllMain`, checks if the host process is `RecRoom.exe`. If not, acts as a
  transparent proxy only (no probe).
- From `DllMain`, logs the proxy DLL load timestamp, then spawns a worker thread.
- The worker thread resolves all `il2cpp_*` exports **by name** from `GameAssembly.dll`
  (no hardcoded offsets), logs each as "resolved" or "MISSING", then runs the probe
  with a **startup delay** before touching any il2cpp function.
- Uses a **safe two-step scan**: Step 1 lists all static string fields by NAME only
  (no reads, no class initialization risk). Step 2 reads values ONLY for fields
  listed in `oasis.ini [Scan] approved_fields`.
- Writes three log files next to the DLL:
  - `oasis.log` — main log (size-capped at 10MB, rotates to .1)
  - `oasis_candidates.log` — fields whose NAME matches url/uri/host/server/endpoint/domain/api/auth/ns/address/base/name, no values
  - `oasis_nameserver_shape.log` — NameServerResponse/CachedNameServerResponse fields by NAME+TYPE only
- **Does not patch, hook, or redirect anything.** EasyAntiCheat is not touched.

Files written (all new, clean-room, no third-party libraries):

| File | Purpose |
|------|---------|
| `CMakeLists.txt` | x64 Release CMake build (outputs `version.dll`) |
| `.github/workflows/build.yml` | GitHub Actions CI (windows-latest, x64, Release) |
| `oasis.ini` | Config: host, build-guard, scan fields, startup delay, probe mode |
| `oasis.log.example` | **FAKE/sample data only** — not real output |
| `OasisScreen.bat` | Non-VR launcher (+forcemode:screen) |
| `OasisVR.bat` | VR/default launcher (no flags) |
| `README.md` | Instructions |
| `deploy.bat` | Build + copy DLL + ini + launchers to game folder |
| `push.bat` | Git commit + push (Windows, plain git) |
| `.gitignore` | Never commit game files or build output |
| `THIRD_PARTY.md` | No third-party libraries used |
| `PHASE1B_REPORT.md` | This report |
| `PHASE1_RECON_REPORT.md` | Phase 1 report (retained) |
| `include/oasis/{config,il2cpp,logger,phase1b,sha256}.h` | Headers |
| `src/dllmain.cpp` | DLL entry + version.dll thunks + worker thread + RecRoom.exe check |
| `src/phase1b.cpp` | Log-only probe logic (with startup delay + exports_only mode) |
| `src/il2cpp.cpp` | il2cpp export resolution + class/field introspection (two-step scan) |
| `src/logger.cpp` | Timestamped file logger with rotation + PID/TID + candidate/nameserver logs |
| `src/config.cpp` | INI reader |
| `src/sha256.cpp` | SHA-256 (FIPS 180-4, from scratch) |

**THIRD_PARTY.md:** No third-party libraries used. SHA-256, INI parsing, and il2cpp access are all from scratch.

---

## 2. Build guard (build 20240709) — CONFIRMED IN FILE

`steam_appid.txt` (`471710`) and the Unity version (`2021.3.29f1`) are shared across all Rec Room builds, so they cannot identify 20240709.

**Replacement:** size + SHA-256 of `RecRoom_Data/il2cpp_data/Metadata/global-metadata.dat`, computed from the real game file:

| Property | Value | Status |
|----------|-------|--------|
| File | `RecRoom_Data/il2cpp_data/Metadata/global-metadata.dat` | Confirmed in file |
| Size | `38533696` bytes | Confirmed in file |
| SHA-256 | `21373e91d7ba6476e7c2b2dee77b91239e63b68169bcbd93d08d344dcc080ca2` | Confirmed in file |

These live in `oasis.ini` under `[Oasis]`:
- `target_global_metadata_size = 38533696`
- `target_global_metadata_sha256 = 21373e91d7ba6476e7c2b2dee77b91239e63b68169bcbd93d08d344dcc080ca2`

In Phase 1B the DLL **logs** these values on startup (and prints whether they match). It does not enforce them yet — enforcement happens in Phase 3.

---

## 3. il2cpp exports — resolution status (confirmed in file)

Byte scan of `GameAssembly.dll` confirmed the following exports (addresses are file offsets, not runtime addresses):

| Export | Status | Address | Notes |
|--------|--------|---------|-------|
| `il2cpp_domain_get` | FOUND | `0A68D700` | Required |
| `il2cpp_is_vm_initialized` | **MISSING** | — | Not present in this build |
| `il2cpp_thread_attach` | FOUND | `0A68E4BB` | Required |
| `il2cpp_thread_detach` | FOUND | `0A68E4E6` | Required |
| `il2cpp_domain_get_assemblies` | FOUND | `0A68D712` | Required |
| `il2cpp_assembly_get_image` | FOUND | `0A68CFFB` | Required |
| `il2cpp_image_get_class_count` | FOUND | `0A68DBDF` | Required |
| `il2cpp_image_get_class` | FOUND | `0A68DBC8` | Required |
| `il2cpp_class_from_name` | FOUND | `0A68D0C2` | Required |
| `il2cpp_class_get_name` | FOUND | `0A68D291` | Required |
| `il2cpp_class_get_namespace` | FOUND | `0A68D2A7` | Required |
| `il2cpp_class_get_fields` | FOUND | `0A68D1F4` | Required |
| `il2cpp_field_get_value` | FOUND | `0A68D7C1` | Required (fallback) |
| `il2cpp_field_set_value` | FOUND | `0A68D829` | Required |
| `il2cpp_field_static_get_value` | FOUND | `0A68D85E` | Required |
| `il2cpp_field_static_set_value` | FOUND | `0A68D87C` | Required |
| `il2cpp_field_get_name` | FOUND | `0A68D765` | Required |
| `il2cpp_field_get_type` | FOUND | `0A68D7AB` | Required |
| `il2cpp_type_get_type` | FOUND | `0A68E657` | Required |
| `il2cpp_string_new` | FOUND | `0A68E461` | Required |
| `il2cpp_string_chars` | FOUND | `0A68E409` | Required |
| `il2cpp_string_length` | FOUND | `0A68E44C` | Required |

**Missing export handling:** `il2cpp_is_vm_initialized` is MISSING. The code handles this:
- `Il2CppApi.has_is_vm_initialized` flag tracks availability
- `il2cpp_wait_for_ready()` falls back to polling `il2cpp_domain_get()` for non-null
- `is_vm_initialized` is NOT in the required-exports list; `domain_get()` is required instead

---

## 4. Startup delay — SAFETY FIX (new)

**Problem:** The crash happened right after the export list was logged, before any wait/scan line appeared. The probe was calling il2cpp functions (`il2cpp_domain_get` polling, `il2cpp_thread_attach`) during game startup when the GC was not ready for our thread ("Collecting from unknown thread").

**Fix:** A `startup_delay_seconds` setting (default **20**) in `oasis.ini [Timing]`:

```
[Timing]
startup_delay_seconds = 20
```

After resolving exports, the DLL sleeps for this many seconds **before calling any il2cpp function**. It logs progress every 5 seconds. This gives the game's GC time to initialize.

---

## 5. Poll every 500ms with logging — SAFETY FIX (new)

Instead of a tight loop, the probe now polls `il2cpp_domain_get()` every **500ms** and logs each result:

```
[INFO] Calling il2cpp_domain_get() to check VM readiness...
[INFO]   il2cpp_domain_get() returned NULL (t=+500ms elapsed)
[INFO]   il2cpp_domain_get() returned NULL (t=+1000ms elapsed)
[INFO] Calling il2cpp_domain_get() -> returned non-null (domain ready)
[INFO] Calling il2cpp_thread_attach()...
[INFO] Calling il2cpp_thread_attach() -> returned non-null (attached)
```

Each line is flushed immediately so you can see exactly where it stops.

---

## 6. PID/TID on every line — SAFETY FIX (new)

Every log line now includes `[PID:TID]` so multiple launches can be distinguished:

```
[14:32:01.042] [INFO] [1234:5678] Proxy DLL loaded (version.dll proxy) for RecRoom.exe (t=+0.000s)
```

---

## 7. probe_mode=exports_only — SAFETY FIX (new)

**Default mode for the next test.** Set in `oasis.ini [Probe]`:

```
[Probe]
probe_mode = exports_only
```

In this mode:
1. Resolve and log all il2cpp exports
2. Wait `startup_delay_seconds` (default 20s)
3. Log that il2cpp is untouched
4. Do nothing else — no domain_get, no thread_attach, no scanning

This confirms the game runs fine with just the proxy DLL loaded, before enabling any il2cpp interaction.

To run the full scan, set `probe_mode = full`.

---

## 8. Static field reads — safe two-step approach (from earlier)

### Does `il2cpp_field_static_get_value` initialize the class?

**Status: UNKNOWN.** I previously stated this was "confirmed in IL2CPP source" but I have NOT actually read the IL2CPP source code. That claim was incorrect. The correct status is:

- **Unknown** whether `il2cpp_field_static_get_value` runs static constructors in this build.
- This is why the safe two-step approach is used: Step 1 reads NO values (zero risk), Step 2 only reads values for fields you explicitly approve.

### Detecting "class not initialized" without hardcoded offsets

There is no public il2cpp API to check whether a class has been initialized without accessing internal struct offsets (which we avoid). Therefore:

- `il2cpp_field_static_get_value` returning `<null>` could mean either:
  (a) the field's value is null, or
  (b) the class hasn't been initialized yet
- We **cannot** distinguish these two cases without hardcoded offsets

### Safe two-step approach

**Step 1 (name-only, no reads):** `il2cpp_list_candidate_fields()` scans ALL classes in ALL images and logs every static string field by NAME only (e.g., `RecRoom.RecNet.NameServerConfig.NameServer`). No values are read. No classes are initialized. Fields whose name matches candidate keywords (url, uri, host, server, endpoint, domain, api, auth, ns, address, base, name) are also written to `oasis_candidates.log`.

**Step 2 (approved reads only):** `il2cpp_read_approved_fields()` reads values ONLY for fields listed in `oasis.ini [Scan] approved_fields` (comma-separated `ClassName.FieldName`). If the list is empty, no values are read.

**Configuration in `oasis.ini`:**
```ini
[Scan]
approved_fields = RecRoom.RecNet.NameServerConfig.NameServer, RecRoom.RecNet.NameServerConfig.AuthServer
```

Leave `approved_fields` empty for safe mode (no reads at all).

---

## 9. Nameserver shape scan (name + type only, no value reads)

**Purpose:** Rec Room's official servers are shut down, so no real name server response can be captured. Instead, the scan lists fields of `NameServerResponse`, `CachedNameServerResponse`, and any class they reference via fields, by NAME and TYPE only. This reveals the JSON shape the client expects from the name server.

**Output:** `oasis_nameserver_shape.log` contains entries like:
```
CLASS: RecRoom.RecNet.NameServerResponse
RecRoom.RecNet.NameServerResponse | status | string | static=true
RecRoom.RecNet.NameServerResponse | token | string | static=true
...
--- Referenced class types (for manual follow-up) ---
REFERENCED_TYPE: SomeOtherClass
```

---

## 10. Proxy — version.dll (not d3d11.dll) (confirmed in file)

### version.dll exports (confirmed in file via PE parsing of C:\Windows\System32\version.dll)

| Ordinal | Export |
|---------|--------|
| 1 | GetFileVersionInfoA |
| 2 | GetFileVersionInfoByHandle |
| 3 | GetFileVersionInfoExA |
| 4 | GetFileVersionInfoExW |
| 5 | GetFileVersionInfoSizeA |
| 6 | GetFileVersionInfoSizeExA |
| 7 | GetFileVersionInfoSizeExW |
| 8 | GetFileVersionInfoSizeW |
| 9 | GetFileVersionInfoW |
| 10 | VerFindFileA |
| 11 | VerFindFileW |
| 12 | VerInstallFileA |
| 13 | VerInstallFileW |
| 14 | VerLanguageNameA |
| 15 | VerLanguageNameW |
| 16 | VerQueryValueA |
| 17 | VerQueryValueW |

### Proxy design

- The proxy DLL is named `version.dll` (CMake `OUTPUT_NAME version`).
- Thunks for all 17 exports are written directly in `dllmain.cpp`.
- Each thunk loads the real `version.dll` from `GetSystemDirectoryW() + "\\version.dll"` via `LoadLibraryW` at first call, resolves the export via `GetProcAddress`, and forwards the call.
- No `.def` file is used (avoids .def forwarding resolving back to our own proxy DLL).
- `d3d11.dll` is completely out of the build (no d3d11.def, no proxy.cpp).

### RecRoom.exe host check

In `DllMain`, `IsRecRoomExe()` checks `GetModuleFileNameW(nullptr, ...)` and compares the filename to `RecRoom.exe`. If the host is NOT RecRoom.exe, the DLL acts as a transparent proxy only — no probe worker is started.

---

## 9. Log files

| Log file | Contents | Size cap |
|----------|----------|----------|
| `oasis.log` | Main probe log: timestamps, exports, build guard, init steps, candidate counts, approved field values | 10 MB (rotates to .1) |
| `oasis_candidates.log` | Static string fields whose NAME matches url/uri/host/server/endpoint/domain/api/auth/ns/address/base/name. Format: `Namespace.Class.Field` (no values) | None (append-only) |
| `oasis_nameserver_shape.log` | NameServerResponse/CachedNameServerResponse fields by NAME+TYPE only, plus referenced types | None (append-only) |

---

## 10. EasyAntiCheat

**Not touched, hooked, or disabled.** Out of scope per the instructions. Confirmed present in game folder but not interacted with.

---

## 11. Build — GitHub Actions (not yet tested)

- `.github/workflows/build.yml`: windows-latest, x64, Release, uses `actions/checkout@v4` and `actions/upload-artifact@v4` only (windows-latest has cmake and VS pre-installed)
- Uploads `version.dll`, `oasis.ini`, `OasisScreen.bat`, `OasisVR.bat` as artifacts from `staging/`
- `deploy.bat`: local build + copy (requires Visual Studio 2022 + C++ workload)
- `push.bat`: git commit + push (Windows, plain git)

**This PC does not have Visual Studio/cmake installed**, so the build has NOT been tested locally.

---

## 12. Launchers (not yet runtime-tested)

| Launcher | Mode | Command | Status |
|----------|------|---------|--------|
| `OasisScreen.bat` | Flat monitor, non-VR | `start RecRoom.exe +forcemode:screen` | Not tested at runtime |
| `OasisVR.bat` | Normal/VR default | `start RecRoom.exe` (no flags) | Not tested at runtime |

Both launchers:
- Are deployed to the game folder by `deploy.bat`
- Use `%~dp0` for paths (no absolute paths)
- Check that `version.dll` and `oasis.ini` exist next to `RecRoom.exe` before launching
- `cd` to the game folder, then start `RecRoom.exe` directly (not through Steam or EAC launcher)
- Print the mode being started and note that `oasis.log` will be next to `version.dll`
- Do NOT disable, patch, spoof, or work around EasyAntiCheat
- Use `goto` labels instead of parenthesized `if` blocks (avoids `. was unexpected` batch syntax error)
- Have `pause` on every error branch so the window stays open

**The `+forcemode:screen` flag was found in the existing `Screen.bat` in the game folder** (confirmed in file). The VR mode uses no additional flag (game defaults to VR with OpenVR pre-init from boot.config). Neither launch mode has been tested at runtime.

---

## 13. What to test (when you build and deploy)

1. **Deploy:** Run `deploy.bat` (or download artifacts from GitHub Actions) to copy `version.dll` + `oasis.ini` + `OasisScreen.bat` + `OasisVR.bat` to the game folder.
2. **Launch:** Use `OasisScreen.bat` or `OasisVR.bat`. Rec Room starts and reaches the title screen without crashing from our proxy.
3. **Logs created:** `oasis.log`, `oasis_candidates.log`, `oasis_nameserver_shape.log` appear next to `version.dll`.
4. **Export resolution:** `oasis.log` lists every il2cpp export as "resolved" or "MISSING".
5. **Build guard:** `oasis.log` prints size and SHA-256 of `global-metadata.dat` (match=YES for this build).
6. **Startup delay:** `oasis.log` shows "waiting X/20 s before touching il2cpp" lines.
7. **Init wait:** `oasis.log` shows each il2cpp_domain_get poll result every 500ms.
8. **Candidate fields:** `oasis_candidates.log` lists fields whose names match keywords; `oasis.log` lists all static string fields by name.
9. **Nameserver shape:** `oasis_nameserver_shape.log` shows NameServerResponse/CachedNameServerResponse fields by name+type.
10. **EAC:** EasyAntiCheat runs normally (we don't interact with it).
11. **Non-RecRoom hosts:** If another exe loads `version.dll`, it acts as a transparent proxy only.

---

## 14. Next step (Phase 2) — awaits your go-ahead

After reviewing the real `oasis.log`, `oasis_candidates.log`, and `oasis_nameserver_shape.log`, Phase 2 will:
- Add the `ns.rec.net`-containing field to `approved_fields` in `oasis.ini`
- Read its value to confirm it's `https://ns.rec.net`
- Replace it with `https://ns.recora-test.world` at runtime
- Confirm title screen → login → dorm loads against your server

**STOPPING at Phase 1B.** No patch code has been activated. Awaiting your build, real logs, and go-ahead before Phase 2.
