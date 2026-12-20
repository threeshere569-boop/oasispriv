# THIRD_PARTY.md
# Oasis client patch - third-party libraries
#
# CLEAN-ROOM RULE: Only permissive licenses (MIT/BSD/zlib) are allowed.
# Everything used goes in this file.
#
# Status: NO third-party libraries are used.
# - SHA-256: written from scratch (FIPS 180-4), our own code, no license file needed.
# - INI parsing: written from scratch, our own code.
# - il2cpp access: uses the game's own GameAssembly.dll exports (il2cpp_*), no external library.
# - Hooking: none in Phase 1B (log-only). No hooking library is used anywhere.
#
# If a third-party library is ever added, it must be:
#   1. Approved by the project maintainer first (name + license).
#   2. Licensed under MIT, BSD, or zlib only.
#   3. Listed here with its license and source location.
#   4. Placed under third_party/ (gitignored above).
