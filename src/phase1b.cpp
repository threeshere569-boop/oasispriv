#include "oasis/phase1b.h"
#include "oasis/logger.h"
#include "oasis/config.h"
#include "oasis/sha256.h"
#include <windows.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>

namespace {

std::string ToLower(const std::string& s) {
    std::string r = s;
    std::transform(r.begin(), r.end(), r.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return r;
}

bool ContainsCI(const std::string& haystack, const std::string& needle) {
    auto h = ToLower(haystack);
    auto n = ToLower(needle);
    return h.find(n) != std::string::npos;
}

std::string w2a(const std::wstring& ws) {
    if (ws.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), &out[0], needed, nullptr, nullptr);
    return out;
}

std::wstring ModuleDirectory(HMODULE hModule) {
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(hModule, path, MAX_PATH);
    std::wstring p(path);
    size_t slash = p.find_last_of(L"/\\");
    if (slash != std::wstring::npos) return p.substr(0, slash);
    return L".";
}

// Parse a comma-separated list of "ClassName.FieldName" from oasis.ini.
std::vector<std::string> ParseApprovedFields(const Config& cfg) {
    std::vector<std::string> result;
    std::string raw = cfg.GetString("Scan", "approved_fields", "");
    if (raw.empty()) return result;

    size_t start = 0;
    while (start < raw.size()) {
        size_t comma = raw.find(',', start);
        if (comma == std::string::npos) comma = raw.size();
        std::string item = raw.substr(start, comma - start);
        // Trim whitespace.
        size_t a = 0;
        while (a < item.size() && std::isspace((unsigned char)item[a])) ++a;
        size_t b = item.size();
        while (b > a && std::isspace((unsigned char)item[b - 1])) --b;
        item = item.substr(a, b - a);
        if (!item.empty()) result.push_back(item);
        start = (comma == raw.size()) ? raw.size() : comma + 1;
    }
    return result;
}

} // namespace

void phase1b_run(const Il2CppApi& api, HMODULE hThisModule) {
    // ---- Open secondary log files ----
    std::wstring gameDir = ModuleDirectory(hThisModule);
    Logger::OpenCandidatesLog(gameDir + L"\\oasis_candidates.log");
    Logger::OpenNameserverLog(gameDir + L"\\oasis_nameserver_shape.log");

    // ---- Read oasis.ini config ----
    Config cfg;
    std::string iniPathA = w2a(ModuleDirectory(hThisModule) + L"\\oasis.ini");
    if (cfg.Load(iniPathA)) {
        Logger::Log("INFO", "Loaded oasis.ini: host=%s target_build=%s",
                    cfg.GetString("Oasis", "host", "<none>").c_str(),
                    cfg.GetString("Oasis", "target_build_name", "<none>").c_str());
    } else {
        Logger::Log("WARN", "Could not load oasis.ini at %s", iniPathA.c_str());
    }

    // ---- Read probe mode and startup delay ----
    std::string probeMode = cfg.GetString("Probe", "probe_mode", "exports_only");
    int startupDelaySec = (int)cfg.GetInt("Timing", "startup_delay_seconds", 20);

    Logger::Log("INFO", "Phase 1B probe worker started (log-only, no patching)");
    Logger::Log("INFO", "probe_mode=%s startup_delay_seconds=%d", probeMode.c_str(), startupDelaySec);

    // ---- Build guard values: size + SHA-256 of global-metadata.dat ----
    std::wstring metaPath = gameDir + L"\\RecRoom_Data\\il2cpp_data\\Metadata\\global-metadata.dat";

    uint8_t digest[32] = {0};
    bool hashed = Sha256::HashFile(metaPath.c_str(), digest);

    uint64_t fsize = 0;
    {
        WIN32_FILE_ATTRIBUTE_DATA fad = {0};
        if (GetFileAttributesExW(metaPath.c_str(), GetFileExInfoStandard, &fad)) {
            fsize = ((uint64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
        }
    }

    std::string hex = hashed ? Sha256::ToHex(digest) : "<unreadable>";
    Logger::Log("INFO", "Build guard: global-metadata.dat size=%llu sha256=%s",
                (unsigned long long)fsize, hex.c_str());
    Logger::Log("INFO", "Build guard: expected size=38533696 expected sha256=21373e91d7ba6476e7c2b2dee77b91239e63b68169bcbd93d08d344dcc080ca2");
    bool guardMatch = hashed && (fsize == 38533696) &&
                      (hex == "21373e91d7ba6476e7c2b2dee77b91239e63b68169bcbd93d08d344dcc080ca2");
    Logger::Log("INFO", "Build guard: match=%s", guardMatch ? "YES" : "NO");

    // ---- exports_only mode: do not touch il2cpp at all ----
    if (probeMode == "exports_only") {
        Logger::Log("INFO", "probe_mode=exports_only: not calling any il2cpp functions");
        Logger::Log("INFO", "Waiting %d seconds before any il2cpp contact...", startupDelaySec);
        for (int s = 1; s <= startupDelaySec; ++s) {
            Sleep(1000);
            if (s % 5 == 0 || s == startupDelaySec) {
                Logger::Log("INFO", "  waiting %d/%d s before touching il2cpp", s, startupDelaySec);
            }
        }
        Logger::Log("INFO", "probe_mode=exports_only: il2cpp untouched. Probe complete.");
        return;
    }

    // ---- full mode: wait startup_delay_seconds before touching il2cpp ----
    Logger::Log("INFO", "probe_mode=full: waiting %d seconds before touching il2cpp", startupDelaySec);
    for (int s = 1; s <= startupDelaySec; ++s) {
        Sleep(1000);
        if (s % 5 == 0 || s == startupDelaySec) {
            Logger::Log("INFO", "  waiting %d/%d s before touching il2cpp", s, startupDelaySec);
        }
    }

    // ---- Step-by-step init wait with timestamps ----
    // Poll il2cpp_domain_get() every 500ms, logging each result.
    Logger::Log("INFO", "Calling il2cpp_domain_get() to check VM readiness...");
    void* domain = nullptr;
    int elapsed = 0;
    int pollIntervalMs = 500;
    int timeoutMs = 120000;
    bool domainReady = false;

    while (elapsed < timeoutMs) {
        domain = api.domain_get();
        if (domain) {
            domainReady = true;
            break;
        }
        Logger::Log("INFO", "  il2cpp_domain_get() returned NULL (t=+%dms elapsed)", elapsed);
        Sleep(pollIntervalMs);
        elapsed += pollIntervalMs;
    }

    if (domain) {
        Logger::Log("INFO", "Calling il2cpp_domain_get() -> returned non-null (domain ready)");
    } else {
        Logger::Log("ERROR", "Timed out waiting for il2cpp_domain_get() non-null after %d ms", timeoutMs);
        return;
    }

    // Attach thread and log result.
    Logger::Log("INFO", "Calling il2cpp_thread_attach()...");
    void* attached = api.thread_attach(domain);
    if (attached) {
        Logger::Log("INFO", "Calling il2cpp_thread_attach() -> returned non-null (attached)");
    } else {
        Logger::Log("WARN", "Calling il2cpp_thread_attach() -> returned NULL");
    }

    // ---- Step 1: List ALL candidate static string fields by NAME only (no reads) ----
    std::vector<CandidateField> candidates;
    il2cpp_list_candidate_fields(api, candidates);

    // ---- Step 2: Read values ONLY for approved fields ----
    std::vector<std::string> approved = ParseApprovedFields(cfg);
    il2cpp_read_approved_fields(api, candidates, approved);

    // ---- Nameserver shape scan (name + type only, no value reads) ----
    il2cpp_scan_nameserver_shape(api);

    // ---- URL classification (from approved field values only) ----
    struct KnownUrl {
        const char* url;
        const char* purpose;
    };
    static const KnownUrl knownUrls[] = {
        {"https://ns.rec.net", "Name Server / API host (primary redirect target)"},
        {"https://auth.rec.net", "Authentication"},
        {"https://events.backtrace.io/api/", "Backtrace telemetry (block)"},
        {"https://recroom-dataplane.rudderstack.com/v1/batch", "RudderStack telemetry (block)"},
        {"https://rec.net", "Rec Room web"},
        {"https://rec.net/shop", "Rec Room shop"},
        {"https://rec.net/{0}", "Rec Room API path template"},
        {"https://localhost", "Localhost fallback"},
        {"https://google.com", "Connectivity check"},
    };

    Logger::Log("INFO", "URL classification: see APPROVED FIELD entries above for values.");
    Logger::Log("INFO", "  If no APPROVED FIELD entries appear, no fields were approved for reading.");
    Logger::Log("INFO", "  Add field names to oasis.ini [Scan] approved_fields to enable value reads.");

    // ---- ns.rec.net check ----
    Logger::Log("INFO", "ns.rec.net check: add the containing field to oasis.ini "
                    "[Scan] approved_fields to see its value and determine if "
                    "a field patch is viable.");

    Logger::Log("INFO", "Phase 1B probe complete. No patching was performed.");
}
