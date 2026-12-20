#include "oasis/config.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

std::string Config::Trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace((unsigned char)s[a])) ++a;
    size_t b = s.size();
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::string Config::ToLower(const std::string& s) {
    std::string r = s;
    std::transform(r.begin(), r.end(), r.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return r;
}

bool Config::Load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;

    std::string currentSection;
    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty()) continue;
        if (line[0] == ';' || line[0] == '#') continue; // comment

        if (line[0] == '[' && line.back() == ']') {
            currentSection = Trim(line.substr(1, line.size() - 2));
            continue;
        }

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));
        // Strip surrounding quotes if present.
        if (val.size() >= 2 && val.front() == '"' && val.back() == '"')
            val = val.substr(1, val.size() - 2);
        if (!key.empty()) {
            m_data[currentSection][ToLower(key)] = val;
        }
    }
    return true;
}

std::string Config::GetString(const std::string& section,
                              const std::string& key,
                              const std::string& defaultValue) const {
    auto secIt = m_data.find(section);
    if (secIt == m_data.end()) return defaultValue;
    auto keyIt = secIt->second.find(ToLower(key));
    if (keyIt == secIt->second.end()) return defaultValue;
    return keyIt->second;
}

long long Config::GetInt(const std::string& section,
                         const std::string& key,
                         long long defaultValue) const {
    std::string s = GetString(section, key, "");
    if (s.empty()) return defaultValue;
    try {
        size_t pos = 0;
        long long v = std::stoll(s, &pos);
        if (pos == s.size()) return v;
    } catch (...) {}
    return defaultValue;
}

bool Config::GetBool(const std::string& section,
                     const std::string& key,
                     bool defaultValue) const {
    std::string s = ToLower(GetString(section, key, ""));
    if (s == "1" || s == "true" || s == "yes" || s == "on") return true;
    if (s == "0" || s == "false" || s == "no" || s == "off") return false;
    return defaultValue;
}

bool Config::HasSection(const std::string& section) const {
    return m_data.find(section) != m_data.end();
}
