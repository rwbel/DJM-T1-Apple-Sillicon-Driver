# Migration Guide: Pioneer DJM-T1 Audio Driver KEXT → DriverKit

**Original:** DJM-T1 Audio Driver v1.2.0 (KEXT, x86_64, macOS 10.11+)
**Target:** DJM-T1 DriverKit Driver v2.0.0 (DriverKit, arm64e, macOS 27+)

---

## 1. Why the Rewrite Is Necessary

| Factor | Legacy KEXT | Modern DriverKit |
|--------|------------|-----------------|
| **Architecture** | x86_64 only | arm64e (Apple Silicon) |
| **Kernel Access** | Full kernel privileges (ring 0) | User-space (no kernel panics) |
| **macOS Support** | macOS 10.11 - 14 | macOS 27+ |
| **KEXT Status** | Deprecated, blocked by SIP | Apple-recommended driver model |
| **Loading** | `kextload` (requires admin) | DriverKit / System Extension |
| **Install Path** | `/Library/Extensions/` | `/Library/DriverExtensions/` |
| **USB Access** | `IOUSBDevice` (kernel) | `IOUSBHostDevice` (user-space) |
| **Audio** | `IOAudioFamily` (kernel) | Core Audio HAL plug-in (user-space) |

Apple has deprecated KEXTs starting with macOS 10.15 (Catalina). By macOS 27, KEXTs are no longer supported for third-party drivers. All drivers must use DriverKit + DriverExtension.

---

## 2. Component Mapping

| Original Component | New Component | Location |
|-------------------|--------------|----------|
| `DJM-T1 USBAudio.kext` | `DJMT1AudioDriverExtension` | `/Library/DriverExtensions/` |
| `PioneerDJMSetup.framework` | `DJMT1AudioClientLib` | `/Library/Frameworks/` |
| `DJM-T1 Setup.app` | `DJM-T1 Setup.app` | `/Applications/Pioneer/` |
| `PioneerDJMSetup.framework` API (`PDJ_*`) | `DJMT1AudioClient` API | Same function signatures |
| `kextload` | DriverKit framework + System Extension approval | System Settings → Privacy & Security |
| `IOAudioDevice` (kernel) | `IOUserClient` (DriverKit) | User-space |
| `IOUSBDevice` | `IOUSBHostDevice` | User-space |
| `IORecursiveLock` | `std::recursive_mutex` | Standard C++ |
| `IOLog` | `os_log` | Unified Logging |
| `IOTimerEventSource` | `std::thread` + `dispatch_queue_t` | Standard threading |

---

## 3. API Compatibility

The new `DJMT1AudioClient` API is **source-compatible** with the original `PioneerDJMSetup.framework` `PDJ_*` API:

| Original Function | New Method | Notes |
|------------------|-----------|-------|
| `PDJ_GetProductId` | `getProductId:productId:` | Same semantics |
| `PDJ_GetDriverVersionText` | `getDriverVersionText:versionText:` | Same semantics |
| `PDJ_IsUSBConnection` | `isUSBConnection:` | Same semantics |
| `PDJ_GetNumOfInputAudioIndex` | `getNumOfInputAudioIndex:channel:count:` | Same semantics |
| `PDJ_GetUSBInputAudioText` | `getUSBInputAudioText:channel:index:language:text:` | Same semantics |
| `PDJ_SetUSBInputAudio` | `setUSBInputAudio:channel:index:` | Same semantics |
| `PDJ_SetUSBInputAudioDirect` | `setUSBInputAudioDirect:channel:mixerChannel:index:` | Same semantics |
| `PDJ_GetCurrentUSBInputAudioIndex` | `getCurrentUSBInputAudioIndex:channel:index:` | Same semantics |
| `PDJ_GetNumOfBoostLevelIndex` | `getNumOfBoostLevelIndex:count:` | Same semantics |
| `PDJ_GetBoostLevelText` | `getBoostLevelText:levelIndex:language:text:` | Same semantics |
| `PDJ_SetBoostLevelIndex` | `setBoostLevelIndex:levelIndex:` | Same semantics |
| `PDJ_GetCurrentBoostLevelIndex` | `getCurrentBoostLevelIndex:index:` | Same semantics |
| `PDJ_GetNumOfMidiChannelIndex` | `getNumOfMidiChannelIndex:count:` | Same semantics |
| `PDJ_GetMidiChannelText` | `getMidiChannelText:channelIndex:language:text:` | Same semantics |
| `PDJ_SetMidiChannelIndex` | `setMidiChannelIndex:channelIndex:` | Same semantics |
| `PDJ_GetCurrentMidiChannelIndex` | `getCurrentMidiChannelIndex:index:` | Same semantics |
| `PDJ_GetNumOfMidiKeyModeIndex` | `getNumOfMidiKeyModeIndex:count:` | Same semantics |
| `PDJ_GetMidiKeyModeText` | `getMidiKeyModeText:keyModeIndex:language:text:` | Same semantics |
| `PDJ_SetMidiKeyModeIndex` | `setMidiKeyModeIndex:keyModeIndex:` | Same semantics |
| `PDJ_GetCurrentMidiKeyModeIndex` | `getCurrentMidiKeyModeIndex:index:` | Same semantics |
| `PDJ_GetMixerInputSelectorStatus` | `getMixerInputSelectorStatus:channel:index:` | Same semantics |
| `PDJ_GetMixerSeratoActiveStatus` | `getMixerSeratoActiveStatus:status:` | Same semantics |
| `PDJ_RegisterInputAudioChangedCallback` | `registerInputAudioChangedCallback:block:` | Block-based instead of C function pointer |
| `PDJ_UnregisterInputAudioChangedCallback` | `unregisterInputAudioChangedCallback:` | Same semantics |
| `PDJ_RegisterBoostLevelChangedCallback` | `registerBoostLevelChangedCallback:block:` | Block-based |
| `PDJ_UnregisterBoostLevelChangedCallback` | `unregisterBoostLevelChangedCallback:` | Same semantics |
| `PDJ_RegisterMidiChannelChangedCallback` | `registerMidiChannelChangedCallback:block:` | Block-based |
| `PDJ_UnregisterMidiChannelChangedCallback` | `unregisterMidiChannelChangedCallback:` | Same semantics |
| `PDJ_RegisterMidiKeyModeChangedCallback` | `registerMidiKeyModeChangedCallback:block:` | Block-based |
| `PDJ_UnregisterMidiKeyModeChangedCallback` | `unregisterMidiKeyModeChangedCallback:` | Same semantics |

**Key change:** Callbacks use Objective-C blocks instead of C function pointers with `void *context`.

---

## 4. Build Instructions

### Prerequisites
- macOS 27 (or later) with Xcode 16+
- Apple Silicon Mac (arm64e)
- Apple Developer ID certificate (for code signing)
- DriverKit entitlement approved by Apple

### Build Steps

```bash
# Clone/copy the DriverKitRewrite directory
cd /path/to/DriverKitRewrite

# Make build script executable
chmod +x build.sh

# Run the build
./build.sh
```

### Build Outputs

| Artifact | Path | Purpose |
|----------|------|---------|
| DriverExtension | `build/DJMT1AudioDriverExtension` | Main driver (code sign required) |
| Client Library | `build/DJMT1AudioClientLib` | User-space API library |
| Setup App | `build/DJM-T1 Setup` | Configuration application |
| Install Package | `build/Install/` | Ready-to-deploy package |

---

## 5. Installation Procedure

### 5.1 Code Signing (Required)

All binaries must be code-signed with a valid Apple Developer ID:

```bash
# Sign DriverExtension
codesign --entitlements DJMT1AudioDriverExtension/Entitlements.plist \
    --sign "Developer ID Application: Your Company" \
    build/DJMT1AudioDriverExtension

# Sign client library
codesign --sign "Developer ID Application: Your Company" \
    build/DJMT1AudioClientLib

# Sign setup app
codesign --sign "Developer ID Application: Your Company" \
    "build/DJM-T1 Setup"
```

### 5.2 Notarization (Required for Distribution)

```bash
# Create archive for notarization
ditto -c -k --keepParent build/Install/ DJMT1DriverKit.zip

# Submit to Apple Notarization Service
xcrun notarytool submit DJMT1DriverKit.zip \
    --apple-id "your@email.com" \
    --team-id "YOURTEAMID" \
    --wait

# Staple the ticket
xcrun stapler staple build/Install/DJMT1AudioDriverExtension
```

### 5.3 Deployment

```bash
# Copy to system locations
sudo cp -r build/Install/Library/DriverExtensions/* /Library/DriverExtensions/
sudo cp -r build/Install/Library/Frameworks/* /Library/Frameworks/
sudo cp -r build/Install/Applications/* /Applications/

# Set ownership and permissions
sudo chown -R root:wheel /Library/DriverExtensions/DJMT1AudioDriverExtension
sudo chmod 755 /Library/DriverExtensions/DJMT1AudioDriverExtension
```

### 5.4 System Extension Approval

On first launch, macOS will prompt to approve the DriverExtension:

1. Open **System Settings → Privacy & Security**
2. Look for "System Extension blocked" or "DriverExtension blocked"
3. Click **Allow**
4. Reboot if required

---

## 6. Deep Technical Changes (from Reverse Engineering)

### 6.1 USB Interrupt Handling (Original: `handleStatusInterrupt` at 0x2202)

**Original KEXT:**
- Read interrupt endpoint buffer at fixed offset `0x402a0`
- Parsed byte flags: bit 7 = toggle, bits 0-3 = control type
- Control type 0x0A = mute, 0x05-0x06 = volume
- Called `getSubType()` from `DJM02ConfigurationDictionary`
- Dispatched to `DJM02AudioEngine` via `IOAudioControl::setValue()`

**New DriverKit:**
- `_interruptLoop()` runs in `std::thread`
- Reads from `_interruptPipe` via `IOUSBHostPipe::submitRequest()`
- `_processInterruptData()` parses same byte format
- Dispatches via `dispatch_async` to callback queue
- Calls registered Objective-C blocks instead of `IOAudioControl`

### 6.2 USB Control Requests (Original: `deviceRequest` at 0xa8fe)

**Original KEXT:**
- Retry loop: 5 attempts, 1ms `_IOSleep` between retries
- `IORecursiveLock` at offset `0x401f8`
- Checked termination flag at `0x40210`
- Called `IOUSBDevice::deviceRequest` via metaCall `0x8e8`

**New DriverKit:**
- Same retry logic (5 attempts, 1ms `usleep`)
- `std::recursive_mutex _controlMutex` replaces `IORecursiveLock`
- `std::atomic<bool> _terminated` replaces flag at `0x40210`
- Calls `IOUSBHostPipe::submitRequest()` (DriverKit USB API)

### 6.3 Hardware Initialization (Original: `protectedInitHardware` at 0x19b6)

**Original KEXT:**
- Created `DJM02ConfigurationDictionary` from USB config descriptor
- Allocated 3 `IORecursiveLock` objects
- Read USB string descriptors ("USB Interface Name", "USB Product Name")
- `_IOSleep(0x32)` = 50ms device settle delay

**New DriverKit:**
- `_parseConfigurationDescriptor()` parses USB descriptors
- `std::mutex` / `std::recursive_mutex` replace `IORecursiveLock`
- Same string descriptor reading via `IOUSBHostDevice`
- `usleep(50000)` replaces `_IOSleep(50)`

### 6.4 Big-Integer Math Library

The original driver contained an extensive 128/256/512/1024-bit integer math library for USB isochronous timing:
- `add128/256/512`, `sub128/256/512`, `mul128/256/512`, `div128/256/512`
- `eq128/256/512`, `gt128/256/512`, `lt128/256/512`
- `shl/shr128/256/512/1024`, `inc128/256`, `dec128/256`

**New DriverKit:** These are replaced by standard C++ `uint64_t` / `__int128` arithmetic and `std::chrono` for timing. The DriverKit user-space environment has access to high-resolution timers via `mach_absolute_time()` and `dispatch_time_t`.

---

## 7. Known Limitations

| Limitation | Explanation |
|------------|-------------|
| DriverKit USB API placeholders | The actual `IOUSBHostPipe::submitRequest()` API needs to be implemented with real DriverKit USB calls |
| Core Audio HAL plugin is a stub | Full HAL plugin requires AudioObject property implementation and plug-in factory |
| No notarization performed | You must submit to Apple Notarization Service before distribution |
| No code signing identity | You need a valid Apple Developer ID to sign binaries |
| Interrupt endpoint polling uses usleep | Production should use async DriverKit USB callbacks instead of polling |

---

## 8. File Inventory

```
DriverKitRewrite/
├── DJMT1AudioDriverExtension/
│   ├── DJMT1AudioDriverExtension.h   # DriverExtension class header
│   ├── DJMT1AudioDriverExtension.cpp # DriverExtension implementation
│   ├── Info.plist                    # DriverExtension bundle info
│   └── Entitlements.plist            # DriverKit entitlements
├── DJMT1AudioClientLib/
│   ├── DJMT1AudioClient.h            # Client API header (ObjC)
│   ├── DJMT1AudioClient.m            # Client API implementation
│   └── Info.plist                    # Framework bundle info
├── DJMT1Setup/
│   ├── DJMT1SetupApp.swift           # Setup application (Swift)
│   └── Info.plist                    # App bundle info
├── DJMT1AudioHALPlugin/
│   └── DJMT1HALDevice.cpp            # Core Audio HAL plugin stub
├── build.sh                          # Build script
└── MIGRATION_GUIDE.md                # This document
```

---

## 9. Testing Checklist

- [ ] DriverExtension loads without kernel panic
- [ ] USB device is detected (VID=0x0E4C, PID=0x015E)
- [ ] Input audio selection works (CD/LINE, LINE, DIGITAL, PHONO, USB)
- [ ] Boost level control works
- [ ] MIDI channel selection works
- [ ] MIDI key mode works
- [ ] Callbacks fire on control changes
- [ ] Core Audio sees DJM-T1 as audio device
- [ ] Audio input/output streams work
- [ ] App survives device disconnect/reconnect
- [ ] No memory leaks in DriverExtension
- [ ] Code signing validates
- [ ] Notarization ticket staples
