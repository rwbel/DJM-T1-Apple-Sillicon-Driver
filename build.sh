#!/bin/bash
#===----------------------------------------------------------------------===//
# Build script for DJM-T1 DriverKit Driver (macOS 27, Apple Silicon arm64e)
# Replaces: DJM-T1 Audio Driver v1.2.0 (KEXT, x86_64)
#===----------------------------------------------------------------------===//

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"
SRC_DIR="${SCRIPT_DIR}"

echo "============================================"
echo "  DJM-T1 DriverKit Driver Build Script"
echo "  Target: macOS 27 | Apple Silicon (arm64e)"
echo "============================================"

# Check for Xcode / clang
if ! command -v clang &> /dev/null; then
    echo "ERROR: clang not found. Install Xcode Command Line Tools."
    exit 1
fi

# Create build directory
mkdir -p "${BUILD_DIR}"

# Architecture and SDK settings
ARCH="arm64e"
SDK_PATH=$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || echo "")
FRAMEWORK_PATH="${SDK_PATH}/System/Library/Frameworks"
MACOS_VERSION_MIN="27.0"

echo ""
echo "Using SDK: ${SDK_PATH}"
echo "Using frameworks: ${FRAMEWORK_PATH}"
echo ""

# Include paths
INC_EXT="${SRC_DIR}/DJMT1AudioDriverExtension"
INC_STUBS="${SRC_DIR}/DJMT1AudioDriverExtension/USBHostStubs"
INC_CLIENT="${SRC_DIR}/DJMT1AudioClientLib"

echo ""
echo "[1/5] Building DJMT1AudioDriverExtension (DriverKit extension)..."

EXT_SRC="${INC_EXT}/DJMT1AudioDriverExtension.cpp"
EXT_HDR="${INC_EXT}/DJMT1AudioDriverExtension.h"

# Compile DriverExtension
clang++ -arch ${ARCH} \
    -isysroot "${SDK_PATH}" \
    -mmacosx-version-min=${MACOS_VERSION_MIN} \
    -fobjc-arc \
    -fmodules \
    -I "${INC_EXT}" \
    -I "${INC_STUBS}" \
    -F "${FRAMEWORK_PATH}" \
    -c "${EXT_SRC}" \
    -o "${BUILD_DIR}/DJMT1AudioDriverExtension.o"

echo "  Compiled: DJMT1AudioDriverExtension.o"

# Link as dynamic library (DriverKit extensions are XPC services/dylibs)
clang++ -arch ${ARCH} \
    -dynamiclib \
    -isysroot "${SDK_PATH}" \
    -mmacosx-version-min=${MACOS_VERSION_MIN} \
    -install_name "@rpath/DJMT1AudioDriverExtension.framework/Versions/A/DJMT1AudioDriverExtension" \
    -o "${BUILD_DIR}/DJMT1AudioDriverExtension" \
    "${BUILD_DIR}/DJMT1AudioDriverExtension.o" \
    -F "${FRAMEWORK_PATH}" \
    -framework DriverKit \
    -framework IOKit \
    -framework Foundation

echo "  Linked: DJMT1AudioDriverExtension"

# Sign with entitlements (requires valid Apple Developer certificate)
echo ""
echo "  NOTE: Code signing requires a valid Apple Developer ID."
echo "  Run: codesign --entitlements ${INC_EXT}/Entitlements.plist --sign \"Developer ID Application\" ${BUILD_DIR}/DJMT1AudioDriverExtension"

echo ""
echo "[2/5] Building DJMT1AudioClientLib (user-space client library)..."

CLIENT_SRC="${INC_CLIENT}/DJMT1AudioClient.m"

clang -arch ${ARCH} \
    -isysroot "${SDK_PATH}" \
    -mmacosx-version-min=${MACOS_VERSION_MIN} \
    -fobjc-arc \
    -fmodules \
    -I "${INC_CLIENT}" \
    -I "${INC_EXT}" \
    -I "${INC_STUBS}" \
    -F "${FRAMEWORK_PATH}" \
    -c "${CLIENT_SRC}" \
    -o "${BUILD_DIR}/DJMT1AudioClient.o"

echo "  Compiled: DJMT1AudioClient.o"

clang -arch ${ARCH} \
    -dynamiclib \
    -isysroot "${SDK_PATH}" \
    -mmacosx-version-min=${MACOS_VERSION_MIN} \
    -install_name "@rpath/DJMT1AudioClientLib.framework/Versions/A/DJMT1AudioClientLib" \
    -o "${BUILD_DIR}/DJMT1AudioClientLib" \
    "${BUILD_DIR}/DJMT1AudioClient.o" \
    -F "${FRAMEWORK_PATH}" \
    -framework DriverKit \
    -framework Foundation

echo "  Linked: DJMT1AudioClientLib"

echo ""
echo "[3/5] Building DJM-T1 Setup (Swift application)..."
echo "  SKIPPED - requires .framework with module map for Swift import"

echo ""
echo "[4/5] Building Core Audio HAL Plugin stub..."

HAL_SRC="${SRC_DIR}/DJMT1AudioHALPlugin/DJMT1HALDevice.cpp"
mkdir -p "${SRC_DIR}/DJMT1AudioHALPlugin"

cat > "${HAL_SRC}" << 'HAL_EOF'
//===----------------------------------------------------------------------===//
// DJMT1HALDevice.cpp - Core Audio HAL Plugin Stub
// macOS 27+ | Apple Silicon
// Provides Core Audio integration for DJM-T1 DriverKit driver
//===----------------------------------------------------------------------===//

#include <CoreAudio/CoreAudio.h>
#include <DriverKit/DriverKit.h>

// HAL Plugin entry point (placeholder - full implementation requires
// Core Audio HAL plugin development with AudioObjectPropertyScope)
extern "C" CFStringRef DJMT1HALGetDeviceName() {
    return CFSTR("DJM-T1 (DriverKit)");
}

extern "C" UInt32 DJMT1HALGetDeviceUID() {
    return 0x0E4C015E; // VID:PID combined
}

extern "C" OSStatus DJMT1HALStartAudioIO(void) {
    return kAudioHardwareNoError;
}

extern "C" OSStatus DJMT1HALStopAudioIO(void) {
    return kAudioHardwareNoError;
}
HAL_EOF

clang++ -arch ${ARCH} \
    -isysroot "${SDK_PATH}" \
    -mmacosx-version-min=${MACOS_VERSION_MIN} \
    -fobjc-arc \
    -I "${SRC_DIR}/DJMT1AudioHALPlugin" \
    -F "${FRAMEWORK_PATH}" \
    -framework CoreAudio \
    -framework DriverKit \
    -c "${HAL_SRC}" \
    -o "${BUILD_DIR}/DJMT1HALDevice.o"

echo "  Compiled: DJMT1HALDevice.o"

echo ""
echo "[5/5] Creating installation package..."

# Create installation directory structure
INSTALL_DIR="${BUILD_DIR}/Install"
mkdir -p "${INSTALL_DIR}/Library/DriverExtensions"
mkdir -p "${INSTALL_DIR}/Library/Frameworks"
mkdir -p "${INSTALL_DIR}/Applications/Pioneer"

# Copy DriverExtension
cp "${BUILD_DIR}/DJMT1AudioDriverExtension" "${INSTALL_DIR}/Library/DriverExtensions/"

# Copy client library
cp "${BUILD_DIR}/DJMT1AudioClientLib" "${INSTALL_DIR}/Library/Frameworks/"

# Copy setup app (if built)
if [ -f "${BUILD_DIR}/DJM-T1 Setup" ]; then
    cp -r "${BUILD_DIR}/DJM-T1 Setup" "${INSTALL_DIR}/Applications/Pioneer/"
else
    echo "  WARNING: DJM-T1 Setup app not built - skipping"
fi

echo "  Installation package created at: ${INSTALL_DIR}"

echo ""
echo "============================================"
echo "  BUILD COMPLETE"
echo "============================================"
echo ""
echo "Build artifacts: ${BUILD_DIR}/"
echo "  - DJMT1AudioDriverExtension (DriverKit extension)"
echo "  - DJMT1AudioClientLib (client library)"
echo "  - Install/ (deployment package)"
echo ""
echo "Next steps:"
echo "  1. Code sign all binaries with Apple Developer ID"
echo "  2. Submit DriverExtension for notarization"
echo "  3. Install to /Library/DriverExtensions/"
echo "  4. Approve System Extension in System Settings"
echo "  5. Reboot and launch DJM-T1 Setup"
