# DJM-T1 Apple Silicon Driver

DriverKit replacement for the Pioneer DJM-T1 Audio Driver v1.2.0 (originally a KEXT for Intel macOS).

## Overview

This project reverse-engineers the original Pioneer DJM-T1 audio driver (distributed as `DJM-T1_M_1.2.0.dmg`) and rewrites it as a modern **DriverKit System Extension** for Apple Silicon (arm64e) running macOS 27+.

## Repository Structure

| Path | Description |
|------|-------------|
| `DJMT1AudioDriverExtension/` | DriverKit user-space driver (replaces `DJM-T1 USBAudio.kext`) |
| `DJMT1AudioClientLib/` | User-space client library (replaces `PioneerDJMSetup.framework`) |
| `DJMT1Setup/` | Configuration application (Swift/Cocoa) |
| `DJMT1AudioHALPlugin/` | Core Audio HAL plugin stub |
| `dmg_source/` | Installer DMG source (script + README) |
| `reports/` | Reverse engineering reports |
| `build.sh` | Build script |
| `MIGRATION_GUIDE.md` | KEXT → DriverKit migration guide |

## Quick Start

```bash
# Build the driver
./build.sh

# Install (requires Apple Silicon, macOS 27+)
SUDO_ASKPASS="$__hermes_sudo_dir/a" sudo "${__hermes_sudo_o[@]}" ./dmg_source/DJM-T1\ Driver\ Installer/install-djm-t1-driverkit.sh

# Then approve in System Settings → Privacy & Security → System Extensions
```

## Requirements

- Apple Silicon Mac (M1/M2/M3/M4)
- macOS 27+
- Xcode Command Line Tools
- Apple Developer ID (for code signing & notarization)

## Reverse Engineering

The original KEXT was fully reverse-engineered:
- USB Vendor ID: `0x0E4C` (Pioneer)
- USB Product ID: `0x015E` (DJM-T1)
- IOKit Class: `DJM02AudioDevice`
- Full method-level disassembly documented in `reports/DEEP_ANALYSIS_REPORT.md`

## License

Copyright 2026 Pioneer DJ Corporation. Provided as-is for educational purposes.

