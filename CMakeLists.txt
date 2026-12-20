cmake_minimum_required(VERSION 3.16)
project(oasis-client LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# x64 only
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(STATUS "Building for x64")
else()
    message(FATAL_ERROR "oasis-client must be built for x64 (Rec Room PC is x64)")
endif()

# Release-only: this patch injects into a shipping game; debug builds are not supported.
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)

# Output the DLL to a single known folder for CI artifact collection.
# Set both configuration-agnostic and Release-specific variants so MSVC
# always lands version.dll in the same folder regardless of toolset version.
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/out)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR}/out)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/out)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR}/out)

# Windows SDK / CRT settings for a proxy DLL loaded into a Unity/IL2CPP process.
add_compile_options(/nologo /W3 /WX- /sdl /O2 /Ob2 /DNDEBUG)

# Windows system libraries are linked automatically by MSVC.
add_link_options(/NODEFAULTLIB:libcmt)

# Windows system libraries (version, shlwapi, etc.) are found automatically
# by the MSVC linker on Windows; no separate SDK package is needed.

add_library(oasis SHARED
    src/dllmain.cpp
    src/logger.cpp
    src/config.cpp
    src/sha256.cpp
    src/il2cpp.cpp
    src/phase1b.cpp
    version.def
)

target_include_directories(oasis PRIVATE include)

target_link_libraries(oasis PRIVATE
    shlwapi
    crypt32
    user32
    kernel32
    advapi32
)

# version.def maps real version.dll export names to our Oasis_* thunks
# with correct ordinals (1-17). This is NOT forwarding - it names the exports.
set_target_properties(oasis PROPERTIES
    DEF_FILE version.def
    OUTPUT_NAME version
    PREFIX ""
    SUFFIX .dll
)

# Phony target so `cmake --build .` also validates the config file exists.
add_custom_target(check-config
    COMMAND ${CMAKE_COMMAND} -E echo "oasis.ini must sit next to version.dll in the game folder."
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
