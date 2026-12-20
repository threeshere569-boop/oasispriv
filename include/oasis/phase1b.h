#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include "oasis/il2cpp.h"

// Phase 1B: log-only probe. Runs inside the proxy DLL worker thread.
// hThisModule: handle to our proxy DLL (to locate oasis.ini / logs next to it).
//
// Safe two-step approach:
//   Step 1: List ALL candidate static string fields by NAME only (no reads).
//           Fields whose NAME matches url/uri/host/server/endpoint/domain/api/auth/ns/address/base/name
//           are written to oasis_candidates.log.
//   Step 2: Read values ONLY for fields on the approved list from oasis.ini.
//           If no approved fields are listed, no values are read (safe mode).
//
// Additional log: oasis_nameserver_shape.log lists fields of NameServerResponse,
// CachedNameServerResponse, and any class they reference, by NAME and TYPE only
// (no value reads). This reveals the JSON shape the client expects from the
// name server (since Rec Room has shut down, no real response can be captured).
//
// Logs to oasis.log:
//   - Proxy DLL load timestamp
//   - il2cpp init steps with timestamps (domain ready, stable assembly count, extra delay)
//   - All il2cpp exports resolved/MISSING
//   - Build guard values (size + SHA-256 of global-metadata.dat)
//   - oasis.ini values echoed
//   - All candidate fields by name (step 1, keyword matches only)
//   - Values only for approved fields (step 2)
//   - EasyAntiCheat is NOT touched
void phase1b_run(const Il2CppApi& api, HMODULE hThisModule);
