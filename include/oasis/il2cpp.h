#pragma once

#include <cstdint>
#include <string>
#include <vector>

// All il2cpp_* exports we resolve by name from GameAssembly.dll.
// Resolving by name avoids hardcoded offsets.
// Status: "confirmed in file" = export name found in GameAssembly.dll by byte scan.
//         "tested at runtime" = not yet; will be confirmed when you run the game.

// VM / domain
typedef void* (*il2cpp_domain_get_t)();
typedef int (*il2cpp_is_vm_initialized_t)();           // MISSING in this build
typedef void* (*il2cpp_thread_attach_t)(void* domain);
typedef void (*il2cpp_thread_detach_t)(void* thread);

// Assembly / image enumeration
typedef void* (*il2cpp_domain_get_assemblies_t)(void* domain, size_t* size);
typedef void* (*il2cpp_assembly_get_image_t)(void* assembly);
typedef size_t (*il2cpp_image_get_class_count_t)(void* image);
typedef void* (*il2cpp_image_get_class_t)(void* image, size_t index);

// Class introspection
typedef void* (*il2cpp_class_from_name_t)(void* image, const char* namespace_, const char* name);
typedef const char* (*il2cpp_class_get_name_t)(void* klass);
typedef const char* (*il2cpp_class_get_namespace_t)(void* klass);
typedef void* (*il2cpp_class_get_fields_t)(void* klass, void** iterator);

// Field introspection
typedef void* (*il2cpp_field_get_value_t)(void* field, void* instance);
typedef void (*il2cpp_field_set_value_t)(void* field, void* instance, void* value);
typedef void* (*il2cpp_field_static_get_value_t)(void* field);
typedef void (*il2cpp_field_static_set_value_t)(void* field, void* value);
typedef const char* (*il2cpp_field_get_name_t)(void* field);
typedef int (*il2cpp_field_get_type_t)(void* field);

// Type introspection
typedef void* (*il2cpp_type_get_type_t)(void* type);

// Strings
typedef void* (*il2cpp_string_new_t)(const char* str);
typedef const uint16_t* (*il2cpp_string_chars_t)(void* str);
typedef uint32_t (*il2cpp_string_length_t)(void* str);

// IL2CPP_TYPE_* enum values (confirmed in IL2CPP source, not runtime-tested)
enum Il2CppTypeEnum {
    IL2CPP_TYPE_END = 0x00,
    IL2CPP_TYPE_VOID = 0x01,
    IL2CPP_TYPE_BOOLEAN = 0x02,
    IL2CPP_TYPE_CHAR = 0x03,
    IL2CPP_TYPE_I1 = 0x04,
    IL2CPP_TYPE_U1 = 0x05,
    IL2CPP_TYPE_I2 = 0x06,
    IL2CPP_TYPE_U2 = 0x07,
    IL2CPP_TYPE_I4 = 0x08,
    IL2CPP_TYPE_U4 = 0x09,
    IL2CPP_TYPE_I8 = 0x0a,
    IL2CPP_TYPE_U8 = 0x0b,
    IL2CPP_TYPE_R4 = 0x0c,
    IL2CPP_TYPE_R8 = 0x0d,
    IL2CPP_TYPE_STRING = 0x0e,
    IL2CPP_TYPE_PTR = 0x0f,
    IL2CPP_TYPE_BYREF = 0x10,
    IL2CPP_TYPE_VALUETYPE = 0x11,
    IL2CPP_TYPE_CLASS = 0x12,
    IL2CPP_TYPE_ARRAY = 0x14,
    IL2CPP_TYPE_SZARRAY = 0x1d,
};

// A candidate static string field found by NAME only (no value read).
struct CandidateField {
    std::string class_namespace;
    std::string class_name;
    std::string field_name;
    std::string full_name;   // "Namespace.ClassName.FieldName"
    bool name_matches_candidate_keywords;  // true if field name matches url/uri/host/...
};

// Nameserver shape entry: a field of NameServerResponse/CachedNameServerResponse
// or a class they reference, by NAME and TYPE only (no value reads).
struct NameserverShapeEntry {
    std::string owning_class;    // "Namespace.ClassName"
    std::string field_name;
    std::string field_type;      // IL2CPP type name (e.g. "string", "int32", "ClassName")
    bool is_static;
};

// The IL2CPP runtime interface. All members populated by resolving GetProcAddress
// on GameAssembly.dll at startup. Each export is logged as "resolved" or "MISSING".
struct Il2CppApi {
    il2cpp_domain_get_t domain_get = nullptr;
    il2cpp_is_vm_initialized_t is_vm_initialized = nullptr;  // MISSING in this build
    bool has_is_vm_initialized = false;
    il2cpp_thread_attach_t thread_attach = nullptr;
    il2cpp_thread_detach_t thread_detach = nullptr;
    il2cpp_domain_get_assemblies_t domain_get_assemblies = nullptr;
    il2cpp_assembly_get_image_t assembly_get_image = nullptr;
    il2cpp_image_get_class_count_t image_get_class_count = nullptr;
    il2cpp_image_get_class_t image_get_class = nullptr;
    il2cpp_class_from_name_t class_from_name = nullptr;
    il2cpp_class_get_name_t class_get_name = nullptr;
    il2cpp_class_get_namespace_t class_get_namespace = nullptr;
    il2cpp_class_get_fields_t class_get_fields = nullptr;
    il2cpp_field_get_value_t field_get_value = nullptr;
    il2cpp_field_set_value_t field_set_value = nullptr;
    il2cpp_field_static_get_value_t field_static_get_value = nullptr;
    il2cpp_field_static_set_value_t field_static_set_value = nullptr;
    il2cpp_field_get_name_t field_get_name = nullptr;
    il2cpp_field_get_type_t field_get_type = nullptr;
    il2cpp_type_get_type_t type_get_type = nullptr;
    il2cpp_string_new_t string_new = nullptr;
    il2cpp_string_chars_t string_chars = nullptr;
    il2cpp_string_length_t string_length = nullptr;
};

// Load GameAssembly.dll and resolve all il2cpp_* exports by name.
// Logs each export as "resolved" or "MISSING".
bool il2cpp_load(Il2CppApi& api, const std::wstring& gameAssemblyPath);

// Wait for il2cpp to be ready:
//  1. domain_get() returns non-null
//  2. domain_get_assemblies() returns stable non-zero count (two consecutive polls agree)
//  3. short extra delay
// Logs each step with timestamps. Returns false on timeout.
bool il2cpp_wait_for_ready(const Il2CppApi& api, int timeout_ms = 120000, int extra_delay_ms = 1000);

// Attach the current thread to the il2cpp domain.
void* il2cpp_attach_thread(const Il2CppApi& api);

// Read a managed Il2CppString* into a UTF-8 std::string using
// il2cpp_string_chars + il2cpp_string_length (confirmed in file).
std::string il2cpp_string_to_utf8(const Il2CppApi& api, void* str);

// Check if a field's type is IL2CPP_TYPE_STRING (0x0E) (confirmed in file).
bool field_is_string(const Il2CppApi& api, void* field);

// Read a static string field's current value via il2cpp_field_static_get_value.
// Returns true if the read was attempted (even if value is null), false on error.
// NOTE: Whether this runs static constructors is UNKNOWN (not verified from source).
bool il2cpp_read_static_string(const Il2CppApi& api, void* field, std::string& out_value);

// Check if a field name matches candidate keywords:
// url, uri, host, server, endpoint, domain, api, auth, ns, address, base, name
bool field_name_matches_candidate_keywords(const std::string& fieldName);

// Get a human-readable type name for a field's Il2CppType.
std::string field_type_name(const Il2CppApi& api, void* field);

// Scan ALL classes in ALL images. For each static string field, log the class
// and field NAME only (no value read). Writes matches to oasis_candidates.log.
// Returns the list of candidate fields.
// This is step 1 of the safe two-step approach.
void il2cpp_list_candidate_fields(const Il2CppApi& api,
                                  std::vector<CandidateField>& out_candidates);

// Read values only for fields on the approved list (by full_name).
void il2cpp_read_approved_fields(const Il2CppApi& api,
                                 const std::vector<CandidateField>& candidates,
                                 const std::vector<std::string>& approved_full_names);

// Scan nameserver shape: for classes NameServerResponse, CachedNameServerResponse,
// and any class they reference via fields, list fields by NAME and TYPE only
// (no value reads). Writes to oasis_nameserver_shape.log.
void il2cpp_scan_nameserver_shape(const Il2CppApi& api);
