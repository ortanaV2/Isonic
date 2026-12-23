#!/usr/bin/env bash
# Run this in MSYS2 UCRT64 after compiling with: mingw32-make
# Usage: bash package_windows.sh [version]
# Example: bash package_windows.sh v1.0.0
set -e

VERSION=${1:-"dev"}
NAME="isonic-windows-x64-${VERSION}"
DIST="dist/${NAME}"

# Make packaging robust when launched from usr/bin/bash instead of a UCRT64
# login shell. ldd resolves MinGW DLLs through PATH.
if [ -d /ucrt64/bin ]; then
    export PATH="/ucrt64/bin:${PATH}"
fi

echo ">>> Packaging Isonic for Windows: ${NAME}"

# Clean and create output directory
rm -rf "${DIST}"
mkdir -p "${DIST}"

# Copy executable
if [ ! -f "isonic.exe" ]; then
    echo "ERROR: isonic.exe not found. Run 'mingw32-make' first."
    exit 1
fi
cp isonic.exe "${DIST}/"

# Copy all DLLs a binary needs (filter out Windows system DLLs)
collect_dlls() {
    local deps dll
    deps=$(ldd "$1")
    if grep -q "not found" <<< "$deps"; then
        echo "ERROR: $1 has unresolved DLLs:"
        grep "not found" <<< "$deps"
        exit 1
    fi
    while read -r dll; do
        if [ -f "$dll" ]; then
            echo "  + $(basename "$dll")"
            cp "$dll" "${DIST}/"
        fi
    done < <(grep -iv "/c/windows" <<< "$deps" | awk '{print $3}')
}

echo ">>> Collecting DLLs via ldd..."
collect_dlls isonic.exe

# MSYS2's SDL2.dll is sdl2-compat, which loads SDL3.dll at runtime via
# LoadLibrary. ldd can't see that, so SDL3.dll and its own dependencies have
# to be collected explicitly - without them isonic.exe won't start.
SDL3_DLL=/ucrt64/bin/SDL3.dll
if [ ! -f "$SDL3_DLL" ]; then
    echo "ERROR: $SDL3_DLL not found. Install mingw-w64-ucrt-x86_64-sdl2-compat."
    exit 1
fi
echo "  + SDL3.dll"
cp "$SDL3_DLL" "${DIST}/"
collect_dlls "$SDL3_DLL"

# Create ZIP archive
echo ">>> Creating archive..."
mkdir -p dist
cd dist
zip -r "${NAME}.zip" "${NAME}/"
cd ..

echo ""
echo "Done! Package ready: dist/${NAME}.zip"
echo "Contents:"
ls "${DIST}/"
