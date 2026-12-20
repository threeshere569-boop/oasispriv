#pragma once

#include <string>
#include <unordered_map>

// Minimal INI reader: sections [Section], keys = values.
// Values are looked up by section + key.
class Config {
public:
    // Load an INI file. Returns false if the file cannot be opened.
    bool Load(const std::string& path);

    // Get a string value. Returns defaultValue if not found.
    std::string GetString(const std::string& section,
                          const std::string& key,
                          const std::string& defaultValue) const;

    // Get an integer value. Returns defaultValue if not found or not parseable.
    long long GetInt(const std::string& section,
                     const std::string& key,
                     long long defaultValue) const;

    // Get a boolean value (1/true/yes/on = true). Returns defaultValue if not found.
    bool GetBool(const std::string& section,
                 const std::string& key,
                 bool defaultValue) const;

    bool HasSection(const std::string& section) const;

private:
    // section -> (key -> value)
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> m_data;

    static std::string Trim(const std::string& s);
    static std::string ToLower(const std::string& s);
};
