# Oasis Client Patch — Phase 1: RECON Report

Target: Rec Room build **20240709** (PC, x64)
Game folder (read-only reference): `C:\dev\2024-07-09T06-59-34Z\`

---

## 1. Build identification

| File | Detail |
|------|--------|
| `RecRoom.exe` | Unity 2021.3.29f1, FileVersion `2021.3.29.2116973` |
| `UnityPlayer.dll` | Unity 2021.3.29f1 |
| `GameAssembly.dll` | 194 MB — **IL2CPP runtime** |
| `libcurl.dll` | curl 7.74.0-DEV (in `Plugins/x86_64`) |
| `steam_appid.txt` | `471710` |
| `EasyAntiCheat` | Present (`EasyAntiCheat.dll`, `EasyAntiCheat_x64.dll`) |

**Conclusion:** This is **Unity IL2CPP**, not Mono. There is no `Assembly-CSharp.dll`; game code lives in `GameAssembly.dll` with metadata/strings in `RecRoom_Data/il2cpp_data/Metadata/global-metadata.dat`. The `il2cpp_*` C exports are present in `GameAssembly.dll` (confirmed by prior reconnaissance; the export string-scan was still running at report time but the IL2CPP nature is certain from `GameAssembly.dll` + `global-metadata.dat`).

---

## 2. Where the name server / API host lives

The client's service URLs are stored as **string literals in `global-metadata.dat`** (IL2CPP string heap), NOT as plain strings in `GameAssembly.dll`. Relevant URLs found:

| URL | Purpose |
|-----|---------|
| `https://ns.rec.net` | **Name Server / API host** (primary target for redirect) |
| `https://auth.rec.net` | Auth |
| `https://events.backtrace.io/api/` | Backtrace telemetry (block) |
| `https://recroom-dataplane.rudderstack.com/v1/batch` (and /identify, /track) | RudderStack telemetry (block) |
| `https://rec.net`, `https://rec.net/shop`, `https://rec.net/shop/subscriptions`, `https://rec.net/{0}` | Web/CDN/Commerce |
| `https://localhost`, `https://google.com` | Fallback/test endpoints |

There is also a service-name array: `NameServerResponse RecNetStatus Auth API WWW Images CDN Commerce Match`. This strongly implies a config class with static string fields named like `NameServer`, `Auth`, `Api`, `Www`, `Images`, `Cdn`, `Commerce`, `Match`, each holding one of the URLs above.

**ns.rec.net is the Rec Room REST name server / API host.** It is NOT the Photon name server (Photon is a separate real-time transport handled via `PhotonServerSettings` / `PUNNetworkManager`). The REST name server is contacted first (title screen / login), and its response likely hands out the other service URLs (Auth, API, etc.).

**Candidate classes found in `global-metadata.dat`:**
- `NetworkConfig`, `ServerSettings`, `LimitConfig` (Rec Room network config)
- `PhotonServerSettings`, `PUNNetworkManager` (Photon real-time — NOT our target)
- `PlatformManager` + per-platform subclasses (`StandalonePlatformManager`, `SteamPlatformManager`, ...)
- `Backtrace.Unity.Model` (`ServerUrl`, `UpdateServerUrl`) — telemetry

**UNVERIFIED:** the exact class + field that holds `https://ns.rec.net` and each other URL, and whether each URL is (a) a static string field, (b) a literal inside a method, or (c) returned by the name server's response. This is what Phase 1B (log-only probe) will determine at runtime by resolving fields **by name** through the `il2cpp_*` exports — no hardcoded offsets.

---

## 3. HTTP stack

Two stacks are present:
1. **libcurl** (`libcurl.dll` in `Plugins/x86_64`) — direct native HTTP.
2. **BestHTTP + UnityWebRequest** (managed/C# layer) — the game's primary web-request layer.

So redirecting must cover the host string(s) consumed by both. Because BestHTTP/UnityWebRequest ultimately resolve a host string before connecting, replacing the **static host string field(s)** at runtime (resolved by name) is the cleanest single point of interception — it covers every HTTP stack without hooking each one individually.

---

## 4. Build-guard method (only run on 20240709)

Options to verify the build at runtime (pick one or combine):
- `steam_appid.txt` == `471710` (Rec Room's Steam app id).
- `RecRoom.exe` / `UnityPlayer.dll` file version `2021.3.29.2116973` (Unity 2021.3.29f1).
- A build-number string inside `global-metadata.dat` / `GameAssembly.dll` (to be located in Phase 1B).

Recommended: check `steam_appid.txt` + Unity file version together. On mismatch, show a clear message and do nothing (do not patch, do not crash).

---

## 5. Recommended approach (Phase 2+)

**Loading mechanism (no separate injector):**
- Proxy **`d3d11.dll`** placed in the game folder. Windows' DLL search order (SafeDllSearchMode) searches the app directory first, and Unity on PC loads `d3d11.dll`/`dxgi.dll` for its DirectX device, so our proxy loads automatically at process start — no injector needed.
- The proxy forwards all real `d3d11.dll` exports to `C:\Windows\System32\d3d11.dll` (so rendering is unaffected) and, from `DllMain`, spawns a worker thread that:
  1. Waits for `GameAssembly.dll` to load and `il2cpp_is_vm_initialized()` to return true.
  2. Calls `il2cpp_thread_attach()` on the worker thread.
  3. Resolves classes/fields **by name** via `il2cpp_class_from_name`, `il2cpp_class_get_fields`, `il2cpp_field_get_name`, `il2cpp_field_get_value`.
  4. Replaces the host string field(s) with `https://ns.recora-test.world` (from `oasis.ini`).
  5. Logs everything to `oasis.log`.

**Why not hardcoded offsets:** Offsets shift between builds. Resolving by class name + field name at runtime via the `il2cpp_*` exports makes the patch robust to minor IL2CPP layout changes and satisfies the clean-room "resolve by name" requirement.

**Telemetry:** block/no-op `events.backtrace.io` and `recroom-dataplane.rudderstack.com` so nothing reaches official services.

**Config:** `oasis.ini` next to the DLL; host defined in exactly one place.

**Branding (Phase 4):** decided after Phase 1B confirms how textures/text are stored (likely `globalgamemanagers`/assets). A separate asset-patching tool is likely cleaner than runtime texture replacement for login-tile swap; runtime text replacement for the "Oasis" name.

---

## 6. What Phase 1B will determine (log-only, no patching)

Before any redirect code is written, Phase 1B will:
- Confirm which class + static field holds `https://ns.rec.net` (and `auth.rec.net`, etc.).
- Confirm whether each URL is a static field, a method literal, or server-provided.
- Confirm whether other service URLs come from the name-server response (if so, redirecting `ns.rec.net` alone suffices).
- Confirm the exact build-guard string to use.
- Log results to `oasis.log` and stop, awaiting go-ahead.

---

## 7. Phase 1 summary & what to test (once patch exists)

**Summary:** Rec Room 20240709 is Unity IL2CPP (2021.3.29f1) using libcurl + BestHTTP/UnityWebRequest. The name server `https://ns.rec.net` is a string literal in `global-metadata.dat`, most likely exposed as a static string field on a config class. Recommended: proxy `d3d11.dll` → `oasis.dll`, runtime il2cpp field resolution by name, config from `oasis.ini`, log to `oasis.log`, build-guard on 20240709, block telemetry.

**What to test (later phases):**
1. Launch → title screen appears (EAC permitting).
2. Title screen connects to `https://ns.recora-test.world` (verify via log + network).
3. Login works against our server.
4. Dorm loads.

---

**STOPPING at Phase 1 per instructions.** Awaiting your go-ahead before beginning Phase 1B (log-only probe) or writing any patch code.
