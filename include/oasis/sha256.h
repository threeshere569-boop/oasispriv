#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// SHA-256 implementation (FIPS 180-4), written from scratch. No third-party code.
class Sha256 {
public:
    Sha256();

    void Update(const uint8_t* data, size_t len);
    void Update(const std::string& s);
    void Finalize(uint8_t digest[32]);

    // Convenience: hash a whole file. Returns true on success.
    // On failure, digest is unchanged and false is returned.
    static bool HashFile(const wchar_t* path, uint8_t digest[32]);

    // Convert a 32-byte digest to a lowercase hex string.
    static std::string ToHex(const uint8_t digest[32]);

private:
    uint64_t m_total;
    uint8_t m_buffer[64];
    size_t m_buffer_len;
    uint32_t m_h[8];

    void Transform(const uint8_t* block);
};
