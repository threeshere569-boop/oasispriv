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
    // ---- Proxy DLL load timestamp (already logged in DllMain at t=start) ----
    Logger::Log("INFO", "Phase 1B probe worker started (log-only, no patching)");

    // ---- Open secondary log files ----
    std::wstring gameDir = ModuleDirectory(hThisModule);
    Logger::OpenCandidatesLog(gameDir + L"\\oasis_candidates.log");
    Logger::OpenNameserverLog(gameDir + L"\\oasis_nameserver_shape.log");

    // ---- il2cpp init wait (step-by-step with timestamps) ----
    if (!il2cpp_wait_for_ready(api, 120000, 1000)) {
        Logger::Log("ERROR", "il2cpp not ready within timeout; aborting probe");
        return;
    }

    // Attach this worker thread to the il2cpp domain.
    if (!il2cpp_attach_thread(api)) {
        Logger::Log("WARN", "il2cpp_thread_attach returned nullptr");
    }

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

    // ---- Load oasis.ini (log-only: just read and echo values) ----
    Config cfg;
    std::string iniPathA = w2a(ModuleDirectory(hThisModule) + L"\\oasis.ini");
    if (cfg.Load(iniPathA)) {
        Logger::Log("INFO", "Loaded oasis.ini: host=%s target_build=%s",
                    cfg.GetString("Oasis", "host", "<none>").c_str(),
                    cfg.GetString("Oasis", "target_build_name", "<none>").c_str());
    } else {
        Logger::Log("WARN", "Could not load oasis.ini at %s", iniPathA.c_str());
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
    // Since we only read approved fields, we can only classify URLs that appear
    // in those fields. If no fields are approved, we report "not read (safe mode)".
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
