#include "oasis/il2cpp.h"
#include "oasis/logger.h"
#include <windows.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>
#include <set>
#include <unordered_set>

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

// Resolve an export by name, logging "resolved" or "MISSING".
template <typename T>
T ResolveExport(HMODULE module, const char* name) {
    FARPROC proc = GetProcAddress(module, name);
    if (proc) {
        Logger::Log("INFO", "il2cpp export resolved: %s", name);
    } else {
        Logger::Log("WARN", "il2cpp export MISSING: %s", name);
    }
    return reinterpret_cast<T>(proc);
}

// Read a managed Il2CppString* into UTF-8 using il2cpp_string_chars + il2cpp_string_length.
std::string il2cpp_string_to_utf8_impl(const Il2CppApi& api, void* str) {
    if (!str || !api.string_chars || !api.string_length) return {};
    const uint16_t* chars = api.string_chars(str);
    if (!chars) return {};
    uint32_t len = api.string_length(str);
    if (len == 0) return {};

    int needed = WideCharToMultiByte(CP_UTF8, 0, chars, (int)len, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out;
    out.resize(needed);
    WideCharToMultiByte(CP_UTF8, 0, chars, (int)len, &out[0], needed, nullptr, nullptr);
    return out;
}

bool field_is_string_impl(const Il2CppApi& api, void* field) {
    if (!api.field_get_type || !api.type_get_type) return false;
    void* typeDesc = api.field_get_type(field);
    if (!typeDesc) return false;
    void* typeEnumPtr = api.type_get_type(typeDesc);
    if (!typeEnumPtr) return false;
    int fieldType = (int)(intptr_t)typeEnumPtr;
    return fieldType == IL2CPP_TYPE_STRING;
}

bool il2cpp_read_static_string_impl(const Il2CppApi& api, void* field, std::string& out_value) {
    out_value.clear();
    if (!api.field_static_get_value) {
        if (!api.field_get_value) return false;
        void* value = api.field_get_value(field, nullptr);
        if (!value) return false;
        out_value = il2cpp_string_to_utf8_impl(api, value);
        return true;
    }
    void* value = api.field_static_get_value(field);
    if (!value) {
        out_value = "<null>";
        return true;
    }
    out_value = il2cpp_string_to_utf8_impl(api, value);
    return true;
}

// Check if a field name matches candidate keywords:
// url, uri, host, server, endpoint, domain, api, auth, ns, address, base, name
bool field_name_matches_candidate_keywords(const std::string& fieldName) {
    static const char* keywords[] = {
        "url", "uri", "host", "server", "endpoint", "domain",
        "api", "auth", "ns", "address", "base", "name", nullptr
    };
    std::string lower = ToLower(fieldName);
    for (int i = 0; keywords[i] != nullptr; ++i) {
        if (lower.find(keywords[i]) != std::string::npos)
            return true;
    }
    return false;
}

// Get a human-readable type name for a field's Il2CppType.
std::string field_type_name(const Il2CppApi& api, void* field) {
    if (!api.field_get_type || !api.type_get_type) return "<unknown>";
    void* typeDesc = api.field_get_type(field);
    if (!typeDesc) return "<unknown>";
    void* typeEnumPtr = api.type_get_type(typeDesc);
    if (!typeEnumPtr) return "<unknown>";
    int fieldType = (int)(intptr_t)typeEnumPtr;

    switch (fieldType) {
        case IL2CPP_TYPE_VOID: return "void";
        case IL2CPP_TYPE_BOOLEAN: return "bool";
        case IL2CPP_TYPE_CHAR: return "char";
        case IL2CPP_TYPE_I1: return "int8";
        case IL2CPP_TYPE_U1: return "uint8";
        case IL2CPP_TYPE_I2: return "int16";
        case IL2CPP_TYPE_U2: return "uint16";
        case IL2CPP_TYPE_I4: return "int32";
        case IL2CPP_TYPE_U4: return "uint32";
        case IL2CPP_TYPE_I8: return "int64";
        case IL2CPP_TYPE_U8: return "uint64";
        case IL2CPP_TYPE_R4: return "float";
        case IL2CPP_TYPE_R8: return "double";
        case IL2CPP_TYPE_STRING: return "string";
        case IL2CPP_TYPE_CLASS: return "class";
        case IL2CPP_TYPE_SZARRAY: return "array";
        case IL2CPP_TYPE_PTR: return "ptr";
        default: return "type_" + std::to_string(fieldType);
    }
}

} // namespace

bool il2cpp_load(Il2CppApi& api, const std::wstring& gameAssemblyPath) {
    HMODULE h = LoadLibraryW(gameAssemblyPath.c_str());
    if (!h) {
        h = GetModuleHandleW(gameAssemblyPath.c_str());
        if (!h) {
            Logger::Log("ERROR", "Could not load or find GameAssembly.dll");
            return false;
        }
    }
    Logger::Log("INFO", "Loaded GameAssembly.dll: %ls", gameAssemblyPath.c_str());

    // Resolve every export we need, logging each as resolved or MISSING.
    api.domain_get = ResolveExport<il2cpp_domain_get_t>(h, "il2cpp_domain_get");
    api.is_vm_initialized = ResolveExport<il2cpp_is_vm_initialized_t>(h, "il2cpp_is_vm_initialized");
    api.has_is_vm_initialized = (api.is_vm_initialized != nullptr);
    api.thread_attach = ResolveExport<il2cpp_thread_attach_t>(h, "il2cpp_thread_attach");
    api.thread_detach = ResolveExport<il2cpp_thread_detach_t>(h, "il2cpp_thread_detach");
    api.domain_get_assemblies = ResolveExport<il2cpp_domain_get_assemblies_t>(h, "il2cpp_domain_get_assemblies");
    api.assembly_get_image = ResolveExport<il2cpp_assembly_get_image_t>(h, "il2cpp_assembly_get_image");
    api.image_get_class_count = ResolveExport<il2cpp_image_get_class_count_t>(h, "il2cpp_image_get_class_count");
    api.image_get_class = ResolveExport<il2cpp_image_get_class_t>(h, "il2cpp_image_get_class");
    api.class_from_name = ResolveExport<il2cpp_class_from_name_t>(h, "il2cpp_class_from_name");
    api.class_get_name = ResolveExport<il2cpp_class_get_name_t>(h, "il2cpp_class_get_name");
    api.class_get_namespace = ResolveExport<il2cpp_class_get_namespace_t>(h, "il2cpp_class_get_namespace");
    api.class_get_fields = ResolveExport<il2cpp_class_get_fields_t>(h, "il2cpp_class_get_fields");
    api.field_get_value = ResolveExport<il2cpp_field_get_value_t>(h, "il2cpp_field_get_value");
    api.field_set_value = ResolveExport<il2cpp_field_set_value_t>(h, "il2cpp_field_set_value");
    api.field_static_get_value = ResolveExport<il2cpp_field_static_get_value_t>(h, "il2cpp_field_static_get_value");
    api.field_static_set_value = ResolveExport<il2cpp_field_static_set_value_t>(h, "il2cpp_field_static_set_value");
    api.field_get_name = ResolveExport<il2cpp_field_get_name_t>(h, "il2cpp_field_get_name");
    api.field_get_type = ResolveExport<il2cpp_field_get_type_t>(h, "il2cpp_field_get_type");
    api.type_get_type = ResolveExport<il2cpp_type_get_type_t>(h, "il2cpp_type_get_type");
    api.string_new = ResolveExport<il2cpp_string_new_t>(h, "il2cpp_string_new");
    api.string_chars = ResolveExport<il2cpp_string_chars_t>(h, "il2cpp_string_chars");
    api.string_length = ResolveExport<il2cpp_string_length_t>(h, "il2cpp_string_length");

    // Required exports (all except is_vm_initialized which is missing in this build).
    bool requiredOk = true;
    if (!api.domain_get || !api.thread_attach ||
        !api.domain_get_assemblies || !api.assembly_get_image ||
        !api.image_get_class_count || !api.image_get_class ||
        !api.class_from_name || !api.class_get_name || !api.class_get_namespace ||
        !api.class_get_fields || !api.field_get_name || !api.field_get_type ||
        !api.type_get_type || !api.string_chars || !api.string_length) {
        requiredOk = false;
    }

    if (!api.field_static_get_value) {
        Logger::Log("WARN", "il2cpp_field_static_get_value is MISSING - will fall back to il2cpp_field_get_value");
    }

    return requiredOk;
}

// Wait for il2cpp to be ready.
// Steps:
//   1. domain_get() returns non-null
//   2. domain_get_assemblies() returns stable non-zero count (two consecutive polls agree)
//   3. extra delay
bool il2cpp_wait_for_ready(const Il2CppApi& api, int timeout_ms, int extra_delay_ms) {
    if (!api.domain_get || !api.domain_get_assemblies || !api.assembly_get_image ||
        !api.image_get_class_count || !api.image_get_class) {
        Logger::Log("ERROR", "Missing required exports for init wait");
        return false;
    }

    void* domain = nullptr;
    int elapsed = 0;
    size_t last_count = 0;
    bool stable = false;

    // Steps 1+2: wait for domain and stable non-zero assembly count.
    while (elapsed < timeout_ms) {
        domain = api.domain_get();
        if (domain) {
            size_t count = 0;
            void** assemblies = reinterpret_cast<void**>(api.domain_get_assemblies(domain, &count));
            if (assemblies && count > 0) {
                if (count == last_count && last_count > 0) {
                    stable = true;
                    break;
                }
                last_count = count;
            }
        }
        Sleep(200);
        elapsed += 200;
    }

    if (!stable) {
        Logger::Log("ERROR", "Timed out waiting for stable assembly count after %d ms", timeout_ms);
        return false;
    }
    Logger::Log("INFO", "il2cpp init step 1/3: domain ready, %zu assemblies (stable)", last_count);

    // Step 3: extra delay.
    if (extra_delay_ms > 0) {
        Logger::Log("INFO", "il2cpp init step 2/3: waiting extra %d ms", extra_delay_ms);
        Sleep(extra_delay_ms);
    }
    Logger::Log("INFO", "il2cpp init step 3/3: ready");

    return true;
}

void* il2cpp_attach_thread(const Il2CppApi& api) {
    void* domain = api.domain_get();
    return api.thread_attach(domain);
}

std::string il2cpp_string_to_utf8(const Il2CppApi& api, void* str) {
    return il2cpp_string_to_utf8_impl(api, str);
}

bool field_is_string(const Il2CppApi& api, void* field) {
    return field_is_string_impl(api, field);
}

bool il2cpp_read_static_string(const Il2CppApi& api, void* field, std::string& out_value) {
    return il2cpp_read_static_string_impl(api, field, out_value);
}

// Step 1 of safe two-step approach: list candidate fields by NAME only (no reads).
void il2cpp_list_candidate_fields(const Il2CppApi& api,
                                  std::vector<CandidateField>& out_candidates) {
    HMODULE h = GetModuleHandleW(L"GameAssembly.dll");
    if (!h) return;

    if (!api.image_get_class_count || !api.image_get_class) {
        Logger::Log("ERROR", "Cannot scan classes: il2cpp_image_get_class_count/class missing");
        return;
    }

    void* domain = api.domain_get();
    if (!domain) {
        Logger::Log("ERROR", "Cannot get domain");
        return;
    }

    size_t assemblyCount = 0;
    void** assemblies = reinterpret_cast<void**>(api.domain_get_assemblies(domain, &assemblyCount));
    if (!assemblies) {
        Logger::Log("ERROR", "domain_get_assemblies returned null");
        return;
    }

    Logger::Log("INFO", "Scanning %zu assemblies for static string fields (name-only, no reads)",
                assemblyCount);

    size_t totalClasses = 0;
    size_t totalStringFields = 0;
    size_t totalMatches = 0;

    for (size_t i = 0; i < assemblyCount; ++i) {
        void* image = api.assembly_get_image(assemblies[i]);
        if (!image) continue;

        size_t classCount = api.image_get_class_count(image);
        totalClasses += classCount;

        for (size_t ci = 0; ci < classCount; ++ci) {
            void* klass = api.image_get_class(image, ci);
            if (!klass) continue;

            const char* klassName = api.class_get_name ? api.class_get_name(klass) : nullptr;
            const char* klassNs = api.class_get_namespace ? api.class_get_namespace(klass) : nullptr;
            if (!klassName) continue;

            std::string fullClassName = (klassNs ? klassNs : "") + std::string(".") + klassName;

            // Enumerate fields.
            void* iter = nullptr;
            while (true) {
                void* field = api.class_get_fields(klass, &iter);
                if (!field) break;

                const char* fname = api.field_get_name(field);
                if (!fname) continue;

                // Only log string fields (by type check, no value read).
                if (!field_is_string(api, field)) continue;

                CandidateField cf;
                cf.class_namespace = klassNs ? klassNs : "";
                cf.class_name = klassName;
                cf.field_name = fname;
                cf.full_name = fullClassName + "." + fname;
                cf.name_matches_candidate_keywords = field_name_matches_candidate_keywords(fname);

                out_candidates.push_back(cf);
                totalStringFields++;
                if (cf.name_matches_candidate_keywords) totalMatches++;
            }
        }
    }

    Logger::Log("INFO", "Scanned %zu classes, found %zu static string fields (name-only), %zu match candidate keywords",
                totalClasses, totalStringFields, totalMatches);

    // Log all candidate fields to oasis_candidates.log (only keyword matches).
    for (const auto& cf : out_candidates) {
        if (cf.name_matches_candidate_keywords) {
            std::string entry = cf.class_namespace.empty()
                ? cf.class_name + "." + cf.field_name
                : cf.class_namespace + "." + cf.class_name + "." + cf.field_name;
            Logger::LogCandidate(entry);
        }
    }
}

// Step 2 of safe two-step approach: read values only for approved fields.
void il2cpp_read_approved_fields(const Il2CppApi& api,
                                 const std::vector<CandidateField>& candidates,
                                 const std::vector<std::string>& approved_full_names) {
    if (approved_full_names.empty()) {
        Logger::Log("INFO", "No approved fields for reading - skipping value reads (safe mode)");
        return;
    }

    Logger::Log("INFO", "Reading values for %zu approved fields", approved_full_names.size());

    HMODULE h = GetModuleHandleW(L"GameAssembly.dll");
    if (!h) return;

    if (!api.image_get_class_count || !api.image_get_class) return;

    void* domain = api.domain_get();
    if (!domain) return;

    size_t assemblyCount = 0;
    void** assemblies = reinterpret_cast<void**>(api.domain_get_assemblies(domain, &assemblyCount));
    if (!assemblies) return;

    // Build a lookup set for approved names.
    std::unordered_set<std::string> approvedLower;
    for (const auto& name : approved_full_names) {
        approvedLower.insert(ToLower(name));
    }

    for (size_t i = 0; i < assemblyCount; ++i) {
        void* image = api.assembly_get_image(assemblies[i]);
        if (!image) continue;

        size_t classCount = api.image_get_class_count(image);
        for (size_t ci = 0; ci < classCount; ++ci) {
            void* klass = api.image_get_class(image, ci);
            if (!klass) continue;

            const char* klassName = api.class_get_name ? api.class_get_name(klass) : nullptr;
            const char* klassNs = api.class_get_namespace ? api.class_get_namespace(klass) : nullptr;
            if (!klassName) continue;

            std::string fullClassName = (klassNs ? klassNs : "") + std::string(".") + klassName;

            void* iter = nullptr;
            while (true) {
                void* field = api.class_get_fields(klass, &iter);
                if (!field) break;

                const char* fname = api.field_get_name(field);
                if (!fname) continue;

                if (!field_is_string(api, field)) continue;

                std::string fullName = fullClassName + "." + fname;
                std::string fullNameLower = ToLower(fullName);

                if (approvedLower.find(fullNameLower) == approvedLower.end()) continue;

                std::string value;
                bool ok = il2cpp_read_static_string(api, field, value);
                if (ok) {
                    std::string display = value.empty() ? "<empty>" : value;
                    if (display.size() > 200) display = display.substr(0, 200) + "...";
                    Logger::Log("INFO", "  APPROVED FIELD: %s = %s", fullName.c_str(), display.c_str());
                } else {
                    Logger::Log("INFO", "  APPROVED FIELD: %s = <read error>", fullName.c_str());
                }
            }
        }
    }
}

// Scan nameserver shape: for classes NameServerResponse, CachedNameServerResponse,
// and any class they reference via fields, list fields by NAME and TYPE only
// (no value reads). Writes to oasis_nameserver_shape.log.
void il2cpp_scan_nameserver_shape(const Il2CppApi& api) {
    if (!Logger::IsNameserverOpen()) return;

    HMODULE h = GetModuleHandleW(L"GameAssembly.dll");
    if (!h) return;

    if (!api.image_get_class_count || !api.image_get_class ||
        !api.class_get_name || !api.class_get_namespace ||
        !api.class_get_fields || !api.field_get_name ||
        !api.field_get_type || !api.type_get_type) {
        Logger::Log("ERROR", "Missing exports for nameserver shape scan");
        return;
    }

    void* domain = api.domain_get();
    if (!domain) return;

    size_t assemblyCount = 0;
    void** assemblies = reinterpret_cast<void**>(api.domain_get_assemblies(domain, &assemblyCount));
    if (!assemblies) return;

    // Find target classes: NameServerResponse, CachedNameServerResponse
    std::vector<void*> targetKlasses;
    std::vector<std::string> targetClassNames;

    for (size_t i = 0; i < assemblyCount; ++i) {
        void* image = api.assembly_get_image(assemblies[i]);
        if (!image) continue;

        size_t classCount = api.image_get_class_count(image);
        for (size_t ci = 0; ci < classCount; ++ci) {
            void* klass = api.image_get_class(image, ci);
            if (!klass) continue;

            const char* klassName = api.class_get_name(klass);
            const char* klassNs = api.class_get_namespace(klass);
            if (!klassName) continue;

            std::string lowerName = ToLower(klassName);
            if (lowerName == "nameserverresponse" ||
                lowerName == "cachednameserverresponse") {
                targetKlasses.push_back(klass);
                targetClassNames.push_back(
                    (klassNs ? klassNs : "") + std::string(".") + klassName);
            }
        }
    }

    if (targetKlasses.empty()) {
        Logger::LogNameserverEntry("No NameServerResponse or CachedNameServerResponse classes found");
        return;
    }

    // Collect referenced class names (field types that are CLASS type)
    std::unordered_set<std::string> referencedClasses;
    std::vector<NameserverShapeEntry> entries;

    for (size_t ti = 0; ti < targetKlasses.size(); ++ti) {
        void* klass = targetKlasses[ti];
        const char* klassName = api.class_get_name(klass);
        const char* klassNs = api.class_get_namespace(klass);
        std::string owningClass = (klassNs ? klassNs : "") + std::string(".") + klassName;

        Logger::LogNameserverEntry("CLASS: " + owningClass + " (target)");

        void* iter = nullptr;
        while (true) {
            void* field = api.class_get_fields(klass, &iter);
            if (!field) break;

            const char* fname = api.field_get_name(field);
            if (!fname) continue;

            std::string typeName = field_type_name(api, field);
            bool isString = field_is_string(api, field);

            // Get field type info for class reference detection
            void* typeDesc = api.field_get_type(field);
            bool isClassRef = false;
            if (typeDesc && api.type_get_type) {
                void* typeEnumPtr = api.type_get_type(typeDesc);
                if (typeEnumPtr) {
                    int ft = (int)(intptr_t)typeEnumPtr;
                    isClassRef = (ft == IL2CPP_TYPE_CLASS || ft == IL2CPP_TYPE_SZARRAY);
                }
            }

            NameserverShapeEntry entry;
            entry.owning_class = owningClass;
            entry.field_name = fname;
            entry.field_type = typeName;
            entry.is_static = true; // best effort
            entries.push_back(entry);

            if (isClassRef && !isString) {
                // The type name might be a class name - track it for follow-up
                // (we can't resolve the actual class without more IL2CPP APIs)
                referencedClasses.insert(typeName);
            }
        }
    }

    // Write all entries to the log
    for (const auto& entry : entries) {
        std::string line = entry.owning_class + " | " + entry.field_name +
                           " | " + entry.field_type +
                           " | static=" + (entry.is_static ? "true" : "false");
        Logger::LogNameserverEntry(line);
    }

    // Log referenced classes for follow-up
    if (!referencedClasses.empty()) {
        Logger::LogNameserverEntry("--- Referenced class types (for manual follow-up) ---");
        for (const auto& rc : referencedClasses) {
            Logger::LogNameserverEntry("REFERENCED_TYPE: " + rc);
        }
    }

    Logger::Log("INFO", "Nameserver shape scan: %zu target classes, %zu fields, %zu referenced types",
                targetKlasses.size(), entries.size(), referencedClasses.size());
}
