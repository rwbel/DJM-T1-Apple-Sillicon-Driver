# Reverse Engineering Report: Pioneer DJM-T1 Audio Driver v1.2.0

**Source:** `DJM-T1_M_1.2.0.dmg` (Pioneer DJ Corporation, 2015)
**Extraction Path:** `/Users/rubenmartinez/Documents/Desarrollo/Driver/DJM-T1_M_1.2.0.dmg`
**Analysis Date:** 2026-12-01

---

## 1. Executive Summary

This is a macOS kernel extension (KEXT) audio driver for the **Pioneer DJM-T1** USB DJ mixer/controller. The driver is distributed as a compressed UDIF disk image (`.dmg`) containing an installer package (`.pkg`). The driver enables Core Audio to communicate with the DJM-T1 hardware over USB, providing audio streaming, mixer control, input selector management, and MIDI channel configuration.

**Target Device:**
- **Vendor ID:** 2276 (`0x0E4C`) — Pioneer
- **Product ID:** 350 (`0x015E`) — DJM-T1
- **USB Interface:** 0, Configuration: 1
- **IOClass:** `DJM02AudioDevice`
- **Bundle ID:** `jp.co.pioneer.driver.DJM-T1Audio`

**Compatibility:** OS X v10.11.1 and later (El Capitan+), x86_64 only. Built with Xcode 7.1 against macOS 10.10 SDK.

---

## 2. Package Structure

### 2.1 Disk Image (`.dmg`)
- **Format:** UDZO (read-only, zlib compressed)
- **Filesystem:** Apple HFS (Apple_HFS)
- **Size:** ~40 MB uncompressed, ~639 KB compressed

### 2.2 Installer Package (`.pkg`)
- **Format:** xar archive (SHA-1 checksum)
- **Contents:**
  - `Distribution` — installer distribution script (requires OS X 10.11.1+)
  - `tmp.pkg/` — the actual component package
    - `Bom` — bill of materials
    - `PackageInfo` — package metadata (see §2.3)
    - `Payload` — gzip-compressed cpio archive containing all driver files
    - `Scripts` — gzip-compressed cpio archive with `preinstall` and `postinstall` scripts

### 2.3 Package Metadata (PackageInfo)
```xml
<pkg-info format-version="2" identifier="pioneer.co.jp.djmt1audiodriver.tmp.pkg"
          version="1.0" install-location="/tmp" auth="root">
  <payload installKBytes="1292" numberOfFiles="171"/>
  <scripts>
    <preinstall file="./preinstall"/>
    <postinstall file="./postinstall"/>
  </scripts>
  <bundle id="jp.co.pioneer.driver.DJM-T1Audio" path="./1011/DJM-T1 USBAudio.kext" CFBundleVersion="1.2.0"/>
  <bundle id="jp.co.pioneer.DJM-T1Setup.app" path="./DJM-T1 Setup.app" CFBundleVersion="1.2.0"/>
  <bundle id="jp.co.pioneer.PioneerDJMSetup.framework" path="./PioneerDJMSetup.framework" CFBundleVersion="1.3.0"/>
</pkg-info>
```

---

## 3. Installation Flow

### 3.1 Pre-install Script (`preinstall`)
Kills any running `DJM-T1 Auto` and `DJM-T1 Set` processes before installation.

### 3.2 Post-install Script (`postinstall`) — Perl
The postinstall script performs the actual deployment:

1. **Version check:** Reads `/System/Library/CoreServices/SystemVersion.plist`
2. **KEXT placement:**
   - OS X 10.10+ (El Capitan): copies `DJM-T1 USBAudio.kext` to `/Library/Extensions`
   - OS X < 10.10: copies to `/System/Library/Extensions`
3. **Framework placement:** copies `PioneerDJMSetup.framework` to `/Library/Frameworks` (10.10+) or `/System/Library/Frameworks`
4. **App placement:** copies `DJM-T1 Setup.app` to `/Applications/Pioneer/`
5. **Permissions:** `chown -R root:wheel` on all installed components
6. **KEXT loading:** `sudo kextload -v <path>/DJM-T1 USBAudio.kext`
7. **AutoLauncher:** Opens `DJM-T1 AutoLauncher.app` (for OS X ≥ 10.7) or installs to `/Library/StartupItems/` (for OS X < 10.7)

---

## 4. Kernel Extension: `DJM-T1 USBAudio.kext`

### 4.1 Binary Info
- **Format:** Mach-O 64-bit kext bundle, x86_64
- **Executable:** `DJM-T1 USBAudio`
- **Text segment:** 0x26000 bytes (148 KB code)
- **Data segment:** 0x8000 bytes (32 KB data)

### 4.2 KEXT Personality (IOKit Matching)
```xml
<key>IOKitPersonalities</key>
<dict>
  <key>DJM01Vendor</key>
  <dict>
    <key>IOClass</key>        <string>DJM02AudioDevice</string>
    <key>IOProviderClass</key> <string>IOUSBInterface</string>
    <key>bConfigurationValue</key> <integer>1</integer>
    <key>bInterfaceNumber</key> <integer>0</integer>
    <key>idProduct</key>      <integer>350</integer>   ; 0x015E
    <key>idVendor</key>       <integer>2276</integer>   ; 0x0E4C (Pioneer)
  </dict>
</dict>
```

### 4.3 Kernel Dependencies
- `com.apple.iokit.IOAudioFamily` 1.5.0b1
- `com.apple.iokit.IOUSBFamily` 1.9.4fc1
- `com.apple.kpi.iokit` 8.0.0b3 (x86_64)
- `com.apple.kpi.libkern` 8.0.0b3
- `com.apple.kpi.mach` 8.0.0b3

### 4.4 Class Architecture (C++ / IOKit)

The driver defines **6 main IOKit classes**, all prefixed `DJM02`:

| Class | Purpose |
|-------|---------|
| `DJM02AudioDevice` | Main audio device — USB interface management, clocking, mixer/control creation, power management |
| `DJM02AudioEngine` | Audio engine — sample rate, stream start/stop, format change, clipping |
| `DJM02AudioPlugin` | Audio plugin — sample processing (pluginProcess, pluginSetFormat, pluginDeviceRequest) |
| `DJM02AudioStream` | Audio stream — USB isochronous read/write, jitter filtering, anchor time |
| `DJM02ControlDictionary` | Parses USB Audio Class AC interfaces (controls, terminals, units) |
| `DJM02ConfigurationDictionary` | Parses full USB configuration descriptor |
| `DJM02StreamDictionary` | Parses USB Audio Streaming (AS) interface descriptors |
| `DJM02EndpointDictionary` | Parses isochronous endpoint descriptors |
| `DJM02UnitDictionary` | Parses USB audio unit descriptors |
| `DJM02AudioDictionary` | Generic dictionary wrapper for descriptor values |
| `DJM02AudioStreamNode` | Stream node management |

Plus Apple's `AUAA*` dictionary classes (reused from IOAudioFamily).

### 4.5 Key Methods — `DJM02AudioDevice`

| Method | Address | Purpose |
|--------|---------|---------|
| `initHardware(IOService*)` | 0x194a | Initializes USB audio hardware |
| `protectedInitHardware(IOService*)` | 0x19b6 | Protected hardware init |
| `start(IOService*)` | 0x1866 | KEXT start entry point |
| `stop(IOService*)` | 0x2b16 | KEXT stop entry point |
| `free()` | 0x15c6 | Deallocation |
| `message(uint32_t, IOService*, void*)` | 0x3400 | IOKit message handler |
| `getVendorID()` | 0x38d0 | Returns USB vendor ID |
| `getProductID()` | 0x3916 | Returns USB product ID |
| `getLocationID()` | 0x395c | Returns USB location ID |
| `getConfigurationDescriptor()` | 0x363c | Reads USB config descriptor |
| `getStringDescriptor(uint8_t, void*, uint32_t)` | 0x385a | Reads USB string descriptor |
| `deviceRequest(IOUSBDevRequest*, IOUSBCompletion*)` | 0xa8fe | Sends USB device requests |
| `createAudioEngines()` | 0x2d64 | Creates audio engine objects |
| `activateAudioEngines()` | 0x2e1e | Activates engines |
| `allEnginesStopped()` | 0x2cd8 | Checks if all engines stopped |
| `createControlsForInterface(IOAudioEngine*, uint8_t, uint8_t)` | 0x872c | Creates audio controls (mute, volume, selector) |
| `addMuteControl(DJM02AudioEngine*, uint8_t, uint8_t, uint8_t, uint8_t, uint32_t)` | 0x5906 | Adds mute control |
| `addVolumeControls(DJM02AudioEngine*, uint8_t, uint8_t, uint8_t, uint8_t, uint32_t)` | 0x5430 | Adds volume controls |
| `doVolumeControlChange(IOAudioControl*, int32_t, int32_t)` | 0x6416 | Volume control changed handler |
| `doMuteControlChange(...)` | — | Mute control changed |
| `doInputSelectorChange(IOAudioControl*, int32_t, int32_t)` | 0x6a24 | Input selector changed |
| `doOutputSelectorChange(IOAudioControl*, int32_t, int32_t)` | 0x7130 | Output selector changed |
| `doSelectorControlChange(IOAudioControl*, int32_t, int32_t)` | 0x6394 | Selector control changed |
| `handleStatusInterrupt()` | 0x2202 | USB interrupt endpoint handler |
| `checkForStatusInterruptEndpoint()` | 0x1fe0 | Discovers interrupt endpoint |
| `processStatusInterrupt(void*)` | 0x1f8c | Processes status interrupt |
| `TimerAction(OSObject*, IOTimerEventSource*)` | 0x1f74 | Periodic timer action |
| `calculateOffset()` | 0xba5c | Calculates USB offset for clock sync |
| `updateUSBCycleTime()` | 0xb84c | Updates USB cycle time |
| `getWallTimeInNanos()` | 0xad04 | Gets wall clock time |
| `getTimeForFrameNumber(uint32_t)` | 0xb43e | Converts frame number to time |
| `buildClockGraph(uint8_t)` | 0x99e0 | Builds clock routing graph |
| `getClockSetting(uint8_t, uint8_t, uint8_t, void*)` | 0xc40c | Gets clock setting |
| `setClockSetting(uint8_t, uint8_t, uint8_t, void*)` | 0xc508 | Sets clock setting |
| `getFeatureUnitRange(uint8_t, uint8_t, uint8_t, uint8_t, SubRange16*)` | 0x5c40 | Gets feature unit range |
| `getFeatureUnitSetting(uint8_t, uint8_t, uint8_t, uint8_t, int16_t*)` | 0x5d72 | Gets feature unit setting |
| `setFeatureUnitSetting(uint8_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t)` | 0x5e98 | Sets feature unit setting |
| `getCurMute(uint8_t, uint8_t, int16_t*)` | 0x5f7c | Gets current mute state |
| `setCurMute(uint8_t, uint8_t, int16_t)` | 0x62dc | Sets current mute state |
| `getCurVolume(uint8_t, uint8_t, int16_t*)` | 0x5ff4 | Gets current volume |
| `setCurVolume(uint8_t, uint8_t, int16_t)` | 0x62a6 | Sets current volume |
| `getMinVolume(uint8_t, uint8_t, int16_t*)` | 0x612a | Gets minimum volume |
| `getMaxVolume(uint8_t, uint8_t, int16_t*)` | 0x606c | Gets maximum volume |
| `getVolumeResolution(uint8_t, uint8_t, int*)` | 0x61e8 | Gets volume resolution |
| `ConvertUSBVolumeToDB(int16_t)` | 0x5c24 | Converts USB volume to dB |
| `checkForUHCI()` | 0x3ab0 | Checks for UHCI USB controller (workaround) |
| `attemptDeviceRecovery()` | 0xc406 | Attempts device recovery on error |
| `detectSplitTransactions()` | 0x39b0 | Detects USB split transactions |

### 4.6 Key Methods — `DJM02AudioEngine`

| Method | Address | Purpose |
|--------|---------|---------|
| `initHardware(IOService*)` | 0x105d8 | Engine hardware init |
| `start(IOService*, IOAudioDevice*)` | 0xf200 | Start audio engine |
| `stop(IOService*)` | 0xf282 | Stop audio engine |
| `registerPlugin(DJM02AudioPlugin*)` | 0x11330 | Register audio plugin |
| `pluginLoaded(DJM02AudioPlugin*)` | 0x11370 | Plugin loaded callback |
| `openStreamInterfaces()` | 0xf3be | Open USB stream interfaces |
| `closeStreamInterfaces()` | 0xf440 | Close USB stream interfaces |
| `performAudioEngineStart()` | 0x11524 | Perform engine start |
| `performAudioEngineStop()` | 0x117dc | Perform engine stop |
| `clipOutputSamples(const void*, void*, uint32_t, uint32_t, _IOAudioStreamFormat*, IOAudioStream*)` | 0xf4c2 | Clip output samples |
| `eraseOutputSamples(...)` | 0xfbf6 | Erase output samples |
| `convertInputSamples(...)` | 0xf9d6 | Convert input samples |
| `getDefaultSampleRate(_IOAudioSampleRate*)` | 0xfcca | Get default sample rate |
| `determineMacSyncMode(uint8_t)` | 0x12620 | Determine Mac sync mode |
| `updateClockStatus(uint8_t)` | 0x1286c | Update clock status |
| `getCurrentSampleFrame()` | 0xfc9c | Get current sample frame |
| `takeTimeStamp(bool, uint64_t*)` | 0x11998 | Take timestamp |

### 4.7 Key Methods — `DJM02AudioStream`

| Method | Address | Purpose |
|--------|---------|---------|
| `readHandler(void*, void*, int, IOUSBLowLatencyIsocFrame*)` | 0xff1c | USB isochronous read completion |
| `writeHandler(void*, void*, int, IOUSBLowLatencyIsocFrame*)` | 0x20326 | USB isochronous write completion |
| `primeInputPipe(IOUSBPipe*, uint32_t, uint32_t)` | 0x20b08 | Prime input pipe for streaming |
| `readFrameList(uint32_t)` | 0x20c5c | Read frame list |
| `stopUSBStream()` | 0x212ee | Stop USB stream |
| `jitterFilter(uint32_t, uint64_t)` | 0x1f64e | Jitter filtering for clock recovery |
| `copyAnchor(uint32_t, void*, void*)` | 0x1f5d2 | Copy anchor time |
| `getSyncType()` | 0x20cca | Get sync type |
| `registerPlugin(...)` | 0x2167a | Register plugin with stream |

### 4.8 Key Methods — `DJM02AudioPlugin`

| Method | Address | Purpose |
|--------|---------|---------|
| `pluginInit(IOService*, uint32_t, uint32_t)` | 0x130aa | Plugin initialization |
| `pluginStart(IOService*)` | 0x12f30 | Plugin start |
| `pluginStop(IOService*)` | 0x12fd6 | Plugin stop |
| `pluginProcess(float*, uint32_t, uint32_t)` | 0x130d2 | Process audio samples |
| `pluginProcessInput(float*, uint32_t, uint32_t)` | 0x130da | Process input samples |
| `pluginSetFormat(_IOAudioStreamFormat*, _IOAudioSampleRate*)` | 0x130c2 | Set audio format |
| `pluginSetDirection(_IOAudioStreamDirection)` | 0x130b2 | Set stream direction |
| `pluginDeviceRequest(IOUSBDevRequest*, IOUSBCompletion*)` | 0x1301e | USB device request from plugin |

### 4.9 Utility Functions (C, global scope)

| Symbol | Address | Purpose |
|--------|---------|---------|
| `getUSBCycleTime(ANCHORTIME*)` | 0xb83f | Get USB cycle time |
| `updateAnchorTime(ANCHORTIME*, uint64_t, uint64_t)` | 0xad2c | Update anchor time |
| `_CalculateOffset` | 0x2448f | Calculate offset |
| `eq128/256/512(U128, U128)` | various | 128/256/512-bit equality |
| `gt128/256/512`, `lt128/256/512` | various | Greater/less than comparisons |
| `add128/256/512`, `sub128/256/512` | various | Big integer add/subtract |
| `mul128/256/512`, `div128/256/512` | various | Big integer multiply/divide |
| `shl/shr128/256/512/1024` | various | Big integer shifts |
| `inc128/256`, `dec128/256` | various | Big integer increment/decrement |

**Note:** The extensive 128/256/512-bit integer math library suggests the driver handles high-precision timing calculations for USB isochronous audio clock recovery and sample rate conversion.

### 4.10 Notable Strings

- `"PIONEER DJM-T1"` — USB product name
- `"DJM02AudioDevice"` — IOKit class name
- `"DJM02Audio encountered an invalid descriptor on an attached USB audio device."` — descriptor validation warning
- `"WARNING: DJM02Audio has detected an unsupported format type: Type II AC-3"` — AC-3 passthrough not supported
- `"WARNING: This USB audio device is sending too much audio data."` — overflow detection
- `AppleUSBUHCI`, `AppleUSBOHCI`, `AppleUSBEHCI` — USB controller type detection
- `checkForUHCI` — UHCI-specific workaround (likely for USB 1.1 compatibility)

---

## 5. User-Space Framework: `PioneerDJMSetup.framework` v1.3.0

### 5.1 Binary Info
- **Format:** Mach-O 64-bit dynamic library, x86_64
- **Bundle ID:** `jp.co.pioneer.PioneerDJMSetup.framework`

### 5.2 Public API (`PDJ_*` functions)

All functions return `PDJ_RETURN_CODE_t`:
- `PDJ_SUCCESS = 100`
- `PDJ_NOT_SELECT_USB`
- `PDJ_PARAM_ERROR`
- `PDJ_CONNECT`
- `PDJ_NOT_CONNECT`
- `PDJ_DRIVER_VERSION_MISMATCH`

| Function | Address | Purpose |
|----------|---------|---------|
| `PDJ_GetProductId(NSString*, PDJ_PRODUCT_ID_t*)` | 0x1c7c | Identify product from device name |
| `PDJ_GetDriverVersionText(PDJ_PRODUCT_ID_t, NSString**)` | 0x1d42 | Get driver version string |
| `PDJ_GetUtilityVersionText(...)` | 0x1e6f | Get utility version |
| `PDJ_GetLibraryVersionText(...)` | 0x1f11 | Get library version |
| `PDJ_IsUSBConnection(PDJ_PRODUCT_ID_t)` | 0x1fe5 | Check USB connection status |
| `PDJ_GetNumOfInputAudioIndex(PDJ_PRODUCT_ID_t, PDJ_USB_INPUT_CHANNEL_t, unsigned int*)` | 0x1ffb | Count input audio sources |
| `PDJ_GetUSBInputAudioText(PDJ_PRODUCT_ID_t, PDJ_USB_INPUT_CHANNEL_t, uint, PDJ_LANGUAGE_t, NSString**)` | 0x2047 | Get input audio name |
| `PDJ_SetUSBInputAudio(PDJ_PRODUCT_ID_t, PDJ_USB_INPUT_CHANNEL_t, uint)` | 0x20f1 | Set input audio source |
| `PDJ_SetUSBInputAudioDirect(PDJ_PRODUCT_ID_t, PDJ_USB_INPUT_CHANNEL_t, PDJ_MIXER_CHANNEL_t, uint)` | 0x2643 | Set input audio to specific mixer |
| `PDJ_GetCurrentUSBInputAudioIndex(PDJ_PRODUCT_ID_t, PDJ_USB_INPUT_CHANNEL_t, unsigned int*)` | 0x2abc | Get current input index |
| `PDJ_GetNumOfBoostLevelIndex(PDJ_PRODUCT_ID_t, unsigned int*)` | 0x2d31 | Count boost levels |
| `PDJ_GetBoostLevelText(PDJ_PRODUCT_ID_t, uint, PDJ_LANGUAGE_t, NSString**)` | 0x2d51 | Get boost level name |
| `PDJ_SetBoostLevelIndex(PDJ_PRODUCT_ID_t, uint)` | 0x2d80 | Set boost level |
| `PDJ_GetCurrentBoostLevelIndex(PDJ_PRODUCT_ID_t, unsigned int*)` | 0x308f | Get current boost level |
| `PDJ_GetNumOfMidiChannelIndex(PDJ_PRODUCT_ID_t, unsigned int*)` | 0x323f | Count MIDI channels |
| `PDJ_GetMidiChannelText(...)` | 0x325f | Get MIDI channel name |
| `PDJ_SetMidiChannelIndex(PDJ_PRODUCT_ID_t, uint)` | 0x328e | Set MIDI channel |
| `PDJ_GetCurrentMidiChannelIndex(...)` | 0x355b | Get current MIDI channel |
| `PDJ_GetNumOfMidiKeyModeIndex(PDJ_PRODUCT_ID_t, unsigned int*)` | 0x36c7 | Count MIDI key modes |
| `PDJ_GetMidiKeyModeText(...)` | 0x36d2 | Get key mode name |
| `PDJ_SetMidiKeyModeIndex(PDJ_PRODUCT_ID_t, uint)` | 0x36dd | Set key mode |
| `PDJ_GetCurrentMidiKeyModeIndex(...)` | 0x36e8 | Get current key mode |
| `PDJ_GetMixerInputSelectorStatus(PDJ_PRODUCT_ID_t, PDJ_USB_INPUT_CHANNEL_t, unsigned int*)` | 0x36fe | Get input selector status |
| `PDJ_GetMixerSeratoActiveStatus(PDJ_PRODUCT_ID_t, unsigned int*)` | 0x37f0 | Check Serato DJ active |
| `PDJ_GetWarningTextForSetUSBAudioInput(...)` | 0x281d | Get warning text |
| `PDJ_RegisterInputAudioChangedCallback(PDJ_PRODUCT_ID_t, PDJ_InputAudioChangedCallback, void*)` | 0x38b2 | Register input change callback |
| `PDJ_UnregisterInputAudioChangedCallback(...)` | 0x39c0 | Unregister input callback |
| `PDJ_RegisterBoostLevelChangedCallback(...)` | 0x39e6 | Register boost change callback |
| `PDJ_UnregisterBoostLevelChangedCallback(...)` | 0x3af4 | Unregister boost callback |
| `PDJ_RegisterMidiChannelChangedCallback(...)` | 0x3b1a | Register MIDI channel callback |
| `PDJ_UnregisterMidiChannelChangedCallback(...)` | 0x3bf1 | Unregister MIDI callback |
| `PDJ_RegisterMidiKeyModeChangedCallback(...)` | 0x3c11 | Register key mode callback |
| `PDJ_UnregisterMidiKeyModeChangedCallback(...)` | 0x3c11 | Unregister key mode callback |

### 5.3 Internal Functions

| Function | Address | Purpose |
|----------|---------|---------|
| `_CheckUSBAudio` | 0x41ca | Check if USB audio is present |
| `_DeviceRequest` | 0x3c27 | Send USB device request |
| `_GetInputSelectorInfo` | 0x3c27 | Get input selector info |
| `_GetSeratoActiveInfo` | 0x3ca1 | Get Serato active status |

### 5.4 Enums / Types

**Product IDs:** `PDJ_DJM_900NEXUS`, `PDJ_DJM_T1`, `PDJ_DJM_900SRT`, `PDJ_DJM_MAX`

**USB Input Channels:** `PDJ_INPUT1_2` (0), `PDJ_INPUT3_4` (1), `PDJ_INPUT5_6` (2), `PDJ_INPUT7_8` (3)

**Mixer Channels:** `PDJ_MIXER1` (0), `PDJ_MIXER2` (1), `PDJ_MIXER3` (2), `PDJ_MIXER4` (3)

**Input Selectors:** `PDJ_CD_LINE` (0), `PDJ_LINE` (1), `PDJ_DIGITAL` (2), `PDJ_PHONO` (3), `PDJ_USB` (4)

**Languages:** English, Japanese, French, German, Italian, Dutch, Spanish, Russian, Portuguese, Chinese Simplified, Chinese Traditional, Korean

---

## 6. User-Space Applications

### 6.1 `DJM-T1 Setup.app` v1.2.0
- **Bundle ID:** `jp.co.pioneer.DJM-T1Setup.app`
- **Executable:** `DJM-T1 Setup` (Mach-O 64-bit, x86_64)
- **ProductID:** 350 (0x015E)
- **UI:** Cocoa/NIB-based (`MainMenu.nib`), localized into 14 languages
- **Purpose:** Graphical configuration utility for input selectors, boost levels, MIDI channels

### 6.2 `DJM-T1 AutoLauncher.app`
- Auto-launches the setup utility on login
- Contains `DJM-T1 AutoSetup` as a startup item

### 6.3 `DJM-T1 AutoSetup.app`
- Background setup automation tool
- Includes `StartupParameters.plist` for legacy StartupItems integration

---

## 7. USB Protocol Details

The driver implements a USB Audio Class 1.0/2.0 compliant device driver with Pioneer-specific extensions:

**Standard USB Audio Elements Parsed:**
- Audio Control (AC) Interface descriptors
- Audio Streaming (AS) Interface descriptors
- Input/Output Terminals
- Feature Units (mute, volume)
- Mixer Units
- Selector Units
- Processing Units
- Extension Units
- Effect Units
- Clock Sources, Clock Selectors, Clock Multipliers
- Isochronous Endpoints

**Pioneer-Specific Extensions:**
- Custom `DJM02*` dictionary classes for parsing proprietary descriptors
- `DJM02ConfigurationDictionary` — parses full config with Pioneer-specific fields (`ADCVersion`, `NumStreamInterfaces`, `ControlInterfaceNumber`)
- `PDJ_SetUSBInputAudioDirect` — direct routing to specific mixer channels
- `PDJ_GetMixerSeratoActiveStatus` — Serato DJ integration detection

---

## 8. Security Considerations

1. **KEXT loading requires root:** The postinstall script uses `sudo kextload` and `chown root:wheel`.
2. **Code signing:** The KEXT has `_CodeSignature/CodeResources` (standard Apple code signature), but no hardened runtime entitlements visible.
3. **No SIP bypass:** Driver installs to `/Library/Extensions` (not `/System/Library/Extensions` on 10.11+), which is the recommended location for third-party KEXTs.
4. **Perl postinstall script:** Executes with root privileges — potential audit target.
5. **USB device requests:** The `deviceRequest` method sends raw USB control transfers to the device, which could be a vector for malicious firmware emulation.

---

## 9. Build Metadata

| Component | Xcode | SDK | OS Build |
|-----------|-------|-----|----------|
| KEXT (`DJM-T1 USBAudio`) | 7.1.0 (7B91b) | macOS 10.10 (14D125) | 14F1021 |
| Framework (`PioneerDJMSetup`) | 6.4.0 (6E35b) | macOS 10.10 (14D125) | 14F1021 |
| Setup App | 6.4.0 (6E35b) | macOS 10.10 (14D125) | 14F1021 |

---

## 10. Files Extracted for Analysis

All files extracted to: `/Users/rubenmartinez/.hermes/cache/scratch/djm_driver/pkg_extracted/payload_extracted/`

Key binaries:
- `1011/DJM-T1 USBAudio.kext/Contents/MacOS/DJM-T1 USBAudio` — kernel extension
- `PioneerDJMSetup.framework/Versions/A/PioneerDJMSetup` — framework library
- `DJM-T1 Setup.app/Contents/MacOS/DJM-T1 Setup` — configuration app
- `DJM-T1 Setup.app/Contents/Resources/DJM-T1 AutoLauncher.app/Contents/MacOS/DJM-T1 AutoLauncher` — auto-launcher
- `DJM-T1 Setup.app/Contents/Resources/DJM-T1 AutoSetup.app/Contents/MacOS/DJM-T1 AutoSetup` — auto-setup

Header:
- `PioneerDJMSetup.framework/Versions/A/Headers/PDJFunc.h` — public API header
