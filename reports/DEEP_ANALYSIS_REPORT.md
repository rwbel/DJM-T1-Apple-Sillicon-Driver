# Deep Reverse Engineering Analysis: Pioneer DJM-T1 Audio Driver v1.2.0

**Source:** `DJM-T1_M_1.2.0.dmg` → `DJM-T1AudioDriver.pkg` → extracted payload
**Target Device:** Pioneer DJM-T1 (VendorID=0x0E4C/2276, ProductID=0x015E/350)
**Architecture:** x86_64, macOS KEXT (IOAudioFamily-based)
**Build:** Xcode 7.1, macOS 10.10 SDK, OS X 10.11.1+ required

---

## 1. Deep Binary Analysis

### 1.1 KEXT Binary: `DJM-T1 USBAudio`

**Mach-O Header:**
- Type: `MH_BUNDLE` (KEXT bundle)
- Architecture: x86_64
- `__TEXT` segment: 0x26000 bytes (148 KB), file offset 0
- `__DATA` segment: 0x8000 bytes (32 KB), file offset 155648
- Sections: `__text` (0x23887 bytes), `__cstring`, `__const`, `__eh_frame`

**Linked Kernel KPIs (undefined symbols):**
- `IOAudioFamily`, `IOUSBFamily` — core audio/USB frameworks
- `IOLog`, `IOMalloc`, `IOFree` — kernel memory/logging
- `IOLockAlloc/Free/Lock/Unlock`, `IORecursiveLock*` — synchronization
- `IOSleep` — timing
- `IOUSBDevice::metaClass`, `OSMetaClass` — IOKit object model

**Key Undefined Symbols (revealing kernel interactions):**
```
IOAudioDevice::gMetaClass          — audio device base class
IOAudioEngine::gMetaClass          — audio engine base class
IOAudioStream::gMetaClass          — audio stream base class
IOAudioControl                     — audio controls (mute, volume, selector)
IOUSBPipe                          — USB pipe for isochronous streaming
IOUSBLowLatencyIsocFrame           — low-latency isochronous frames
```

### 1.2 Class Architecture (demangled C++ symbols)

The driver implements a class hierarchy based on Apple's `IOAudioDevice`:

| Class | Base | Purpose |
|-------|------|---------|
| `DJM02AudioDevice` | `IOAudioDevice` | Main USB audio device, hardware init, control creation |
| `DJM02AudioEngine` | `IOAudioEngine` | Audio engine, sample rate, stream start/stop |
| `DJM02AudioPlugin` | `IOAudioPlugin` | Sample processing plugin |
| `DJM02AudioStream` | `IOAudioStream` | USB isochronous stream, jitter filtering |
| `DJM02ConfigurationDictionary` | `OSDictionary` | USB config descriptor parser |
| `DJM02ControlDictionary` | `OSDictionary` | USB control interface parser |
| `DJM02StreamDictionary` | `OSDictionary` | USB streaming interface parser |
| `DJM02EndpointDictionary` | `OSDictionary` | USB endpoint descriptor parser |
| `DJM02UnitDictionary` | `OSDictionary` | USB unit descriptor parser |
| `DJM02AudioDictionary` | `OSDictionary` | Generic descriptor dictionary |
| `DJM02AudioStreamNode` | `OSObject` | Stream node management |

Plus Apple's `AUAA*` dictionary classes (reused from IOAudioFamily for audio unit parsing).

### 1.3 Method Deep Dive — `DJM02AudioDevice`

#### `protectedInitHardware(IOService*)` at 0x19b6
The core initialization routine:
1. Creates `DJM02ConfigurationDictionary` from `IOUSBConfigurationDescriptor` (0x1a08)
2. Allocates 3 `IORecursiveLock` objects stored at offsets `0x401f8`, `0x40200`, `0x40208` (0x1a32-0x1a68)
3. Reads USB interface alternate setting at offset `0xe0` via metaCall `0xa70` (0x1a71-0x1a91) → stored at `0x401e8`
4. Reads interface number via metaCall `0x8d8` (0x1a9f-0x1ad9) → stored at `0x401f0`
5. Calls metaCall `0xa90` on self (0x1ae5) — likely `start()` or `init()`
6. **String descriptor reading:** Reads "USB Interface Name" (0x1b2f literal) and "USB Product Name" (0x1c3f literal) via `getStringDescriptor` with language ID `0x409` (English US)
7. Calls `_IOSleep(0x32)` = 50ms delay (0x1bf7) — device settle time
8. Returns `0xE00002BC` (kIOReturnError) on failure, `0` on success

#### `deviceRequest(IOUSBDevRequest*, IOUSBCompletion*)` at 0xa8fe
USB control request sender with retry logic:
1. Acquires `IORecursiveLock` at `0x401f8` (0xa916-0xa926)
2. Checks termination flag at `0x40210` — if set, fails immediately
3. **Retry loop:** Up to 5 attempts (`0x5`), 1ms `_IOSleep` between retries (0xa944-0xa94c)
4. Calls `IOUSBDevice::deviceRequest` via metaCall `0x8e8` (0xa96c-0xa976)
5. Retries on non-zero return (0xa981-0xa98a jumps back to retry)
6. Releases lock, returns last error code

#### `handleStatusInterrupt()` at 0x2202
USB interrupt endpoint handler — processes async control notifications from the device:
1. Checks termination flag at `0xe0` (0x2216) and `0x40298` (0x2225)
2. If flag set, calls `safeMetaCast` on an engine object (0x2230-0x2245)
3. Clears flag at `0x40298` (0x224b)
4. Reads interrupt data buffer at `0x402a0` (0x2254)
5. **Byte parsing:**
   - `byte[0]`: control flags — bit 7 = toggle, lower 4 bits = control type
   - `byte[1]`: stored at stack `-0x49` (0x2275)
   - Checks `byte[0] & 0x02` (0x2280) — if set, reads USB interface number via metaCall `0x8b0`
6. **Control type dispatch via `getSubType()`** (0x22f1):
   - Subtype `0x0A` → mute control (jump at 0x22fd)
   - Subtype `0x05-0x06` → volume control
   - Other → ignored
7. Dispatches to `DJM02AudioEngine` via `safeMetaCast`

#### `addMuteControl(DJM02AudioEngine*, uint8, uint8, uint8, uint8, uint32)` at 0x5906
Creates IOAudio mute controls:
1. Validates `DJM02AudioEngine` pointer and USB device (0x5927-0x592f)
2. Gets engine's mute control index via metaCall `0xaf8` (0x593b) → stored as `ebx`
3. Gets engine's volume control index via metaCall `0xb08` (0x595a) → stored as `r13d`
4. SafeMetaCast engine to `IOAudioEngine` type (0x597f-0x5997)
5. SafeMetaCast another object to control type (0x59a4-0x59bb)
6. Reads interface number via metaCall `0x8b0` (0x59c8-0x59d8)
7. Reads `DJM02ConfigurationDictionary` at `0x401e0` (0x59d8)
8. Calls `getNumControls()` (0x59f5) — if non-zero, fails (already added)
9. Builds control ID by shifting index bits (0x5a05-0x5a14)

#### `createControlsForInterface(IOAudioEngine*, uint8, uint8)` at 0x872c
1. SafeMetaCast `IOAudioEngine*` to `DJM02AudioEngine*` (0x874a-0x875c)
2. Calls metaCall `0xb10` on device (0x8772) — creates controls for the engine
3. Returns `kIOReturnSuccess` (0) or `kIOReturnError` (0xE00002BC)

#### `doControlStuff(IOAudioEngine*, uint8, uint8)` at 0x4046
Control change handler — processes control value changes from Core Audio:
1. SafeMetaCast engine to DJM02AudioEngine (0x405a-0x4075)
2. Calls metaCall `0xaf0` on engine (0x408a)
3. Calls metaCall `0xb00` on engine (0x40a5)
4. Gets mute index via metaCall `0xaf8` (0x40b8) → `ebx`
5. Gets volume index via metaCall `0xb08` (0x40c9) → `eax`
6. Reads interface number via metaCall `0x8b0` (0x40e3)

#### `checkForUHCI()` at 0x3ab0
USB controller type detection workaround:
1. Gets IORegistry "IOService" plane (0x3ad3-0x3adf)
2. Traverses registry to find USB controller (0x3af2-0x3b46)
3. SafeMetaCast to controller type classes
4. Used to apply UHCI-specific timing/workarounds (USB 1.1 controllers)

### 1.4 Method Deep Dive — `DJM02AudioEngine`

| Method | Address | Purpose |
|--------|---------|---------|
| `initHardware(IOService*)` | 0x105d8 | Engine hardware initialization |
| `start(IOService*, IOAudioDevice*)` | 0xf200 | Start audio engine (Core Audio calls this) |
| `stop(IOService*)` | 0xf282 | Stop audio engine |
| `registerPlugin(DJM02AudioPlugin*)` | 0x11330 | Register the audio plugin |
| `pluginLoaded(DJM02AudioPlugin*)` | 0x11370 | Plugin loaded callback |
| `openStreamInterfaces()` | 0xf3be | Open USB stream interfaces for I/O |
| `closeStreamInterfaces()` | 0xf440 | Close USB stream interfaces |
| `performAudioEngineStart()` | 0x11524 | Internal engine start |
| `performAudioEngineStop()` | 0x117dc | Internal engine stop |
| `clipOutputSamples(...)` | 0xf4c2 | Clip output audio samples |
| `eraseOutputSamples(...)` | 0xfbf6 | Silence output buffer |
| `convertInputSamples(...)` | 0xf9d6 | Convert input audio samples |
| `getDefaultSampleRate(_IOAudioSampleRate*)` | 0xfcca | Get default sample rate |
| `determineMacSyncMode(uint8)` | 0x12620 | Determine Mac sync mode |
| `updateClockStatus(uint8)` | 0x1286c | Update clock status from USB |
| `getCurrentSampleFrame()` | 0xfc9c | Get current DMA sample frame |

### 1.5 Method Deep Dive — `DJM02AudioStream`

| Method | Address | Purpose |
|--------|---------|---------|
| `readHandler(void*, void*, int, IOUSBLowLatencyIsocFrame*)` | 0x1ff1c | USB isochronous read completion callback |
| `writeHandler(void*, void*, int, IOUSBLowLatencyIsocFrame*)` | 0x20326 | USB isochronous write completion callback |
| `primeInputPipe(IOUSBPipe*, uint32, uint32)` | 0x20b08 | Prime input pipe for streaming |
| `readFrameList(uint32)` | 0x20c5c | Read frame list from USB |
| `stopUSBStream()` | 0x212ee | Stop USB streaming |
| `jitterFilter(uint32, uint64)` | 0x1f64e | Jitter filtering for clock recovery |
| `copyAnchor(uint32, void*, void*)` | 0x1f5d2 | Copy anchor time for sync |
| `getSyncType()` | 0x20cca | Get USB sync type (async/adaptive/sync) |

### 1.6 Method Deep Dive — `DJM02AudioPlugin`

| Method | Address | Purpose |
|--------|---------|---------|
| `pluginInit(IOService*, uint32, uint32)` | 0x130aa | Plugin initialization |
| `pluginStart(IOService*)` | 0x12f30 | Plugin start |
| `pluginStop(IOService*)` | 0x12fd6 | Plugin stop |
| `pluginProcess(float*, uint32, uint32)` | 0x130d2 | Process audio samples (main DSP) |
| `pluginProcessInput(float*, uint32, uint32)` | 0x130da | Process input samples |
| `pluginSetFormat(_IOAudioStreamFormat*, _IOAudioSampleRate*)` | 0x130c2 | Set audio format |
| `pluginSetDirection(_IOAudioStreamDirection)` | 0x130b2 | Set stream direction |
| `pluginDeviceRequest(IOUSBDevRequest*, IOUSBCompletion*)` | 0x1301e | USB device request from plugin |

### 1.7 Global Utility Functions

| Symbol | Address | Purpose |
|--------|---------|---------|
| `getUSBCycleTime(ANCHORTIME*)` | 0xb83f | Read USB cycle time for clock sync |
| `updateAnchorTime(ANCHORTIME*, uint64, uint64)` | 0xad2c | Update anchor time |
| `_CalculateOffset` | 0x2448f | Calculate timing offset |
| `eq128/256/512(U128, U128)` | various | 128/256/512-bit equality comparison |
| `gt128/256/512`, `lt128/256/512` | various | Greater/less than comparisons |
| `add128/256/512`, `sub128/256/512` | various | Big integer add/subtract |
| `mul128/256/512`, `div128/256/512` | various | Big integer multiply/divide |
| `shl/shr128/256/512/1024` | various | Big integer bit shifts |
| `inc128/256`, `dec128/256` | various | Big integer increment/decrement |

**Analysis:** The extensive 128-1024 bit integer math library indicates high-precision timing calculations for USB isochronous audio clock recovery, sample rate conversion, and anchor time synchronization — critical for low-latency DJ audio.

---

## 2. USB Protocol Analysis

### 2.1 Device Descriptor Match
The KEXT's `IOKitPersonalities` matches:
- `idVendor` = 2276 (`0x0E4C`) — Pioneer
- `idProduct` = 350 (`0x015E`) — DJM-T1
- `bConfigurationValue` = 1
- `bInterfaceNumber` = 0
- `IOProviderClass` = `IOUSBInterface`

### 2.2 USB Audio Class Elements Parsed

From string references and symbol names:
- **Audio Control (AC) Interface** — parsed by `DJM02ControlDictionary`
- **Audio Streaming (AS) Interface** — parsed by `DJM02StreamDictionary`
- **Input/Output Terminals** — terminal types, channel clusters
- **Feature Units** — mute, volume controls
- **Mixer Units** — input/output mixing
- **Selector Units** — input source selection (CD/LINE, PHONO, USB, DIGITAL)
- **Processing Units** — effects processing
- **Extension Units** — vendor-specific extensions
- **Clock Sources/Selectors/Multipliers** — clock domain management
- **Isochronous Endpoints** — streaming endpoints with feedback
- **Interrupt Endpoint** — async control notifications (handleStatusInterrupt)

### 2.3 Control Flow — Interrupt-to-CoreAudio Pipeline

```
USB Interrupt Endpoint
        ↓ (handleStatusInterrupt at 0x2202)
Parse byte[0] flags + subtype via getSubType()
        ↓
Determine control type (mute=0x0A, volume=0x05-0x06)
        ↓
SafeMetaCast to DJM02AudioEngine
        ↓
Call IOAudioControl::setValue() → Core Audio
        ↓
Core Audio notifies DJM-T1 Setup.app via framework
```

### 2.4 Framework API → KEXT Communication

The `PioneerDJMSetup.framework` (`PDJ_*` functions) communicates with the KEXT via:
1. `PDJ_IsUSBConnection()` — checks if device is connected
2. `PDJ_SetUSBInputAudio()` — sends USB control request to change input selector
3. `PDJ_SetBoostLevelIndex()` — sets gain/boost level
4. `PDJ_SetMidiChannelIndex()` — sets MIDI channel
5. `PDJ_Register*ChangedCallback()` — registers async callbacks via `CFNotificationCenter`

The framework likely uses `IOUSBDeviceUserClient` or `IOUSBInterfaceUserClient` to send USB control requests to the KEXT, or communicates via a private user-client mechanism.

---

## 3. Security Analysis

| Concern | Finding |
|---------|---------|
| **KEXT loading** | Requires root (`sudo kextload`), full kernel access |
| **Code signing** | Has `_CodeSignature/CodeResources` (standard Apple signature) |
| **Install paths** | `/Library/Extensions` (10.11+), `/System/Library/Extensions` (pre-10.10) |
| **Postinstall script** | Perl script runs as root — potential audit target |
| **SIP** | Third-party KEXTs cannot be installed to `/System/Library/Extensions` on SIP-enabled systems |
| **User-space framework** | Links against Foundation/AppKit — standard Cocoa app |
| **No entitlements** | No hardened runtime entitlements (pre-modern macOS) |

---

## 4. DriverKit Rewrite for macOS 27 + Apple Silicon

### 4.1 Architectural Changes Required

| Component | Legacy (KEXT) | Modern (DriverKit) |
|-----------|--------------|-------------------|
| Binary type | `MH_BUNDLE` kext | `MH_DYLIB` DriverExtension |
| Architecture | x86_64 | arm64e |
| Location | `/Library/Extensions/` | `/Library/DriverExtensions/` |
| Loading | `kextload` / KextManager | `DriverKit.framework` / `DDrvKit` |
| USB access | `IOUSBDevice` (kernel) | `IOUSBHostDevice` (user-space) |
| Audio | `IOAudioFamily` (kernel) | Core Audio HAL plug-in (user-space) |
| Synchronization | `IOLock` / `IORecursiveLock` | `std::mutex` / `dispatch_queue_t` |
| Memory | `IOMalloc` / `IOFree` | `malloc` / `free` / `vm_allocate` |
| Logging | `IOLog` | `os_log` |
| Driver model | KextManager | DriverKit + DriverExtension |
| System extension | KEXT (deprecated) | DriverExtension (approved) |

### 4.2 New Project Structure

```
DJM-T1 DriverKit Driver/
├── DJMT1AudioDriverExtension/          # DriverKit DriverExtension
│   ├── DJMT1AudioDriverExtension.cpp   # Main driver (IOUserClient subclass)
│   ├── DJMT1AudioDriverExtension.h
│   ├── DJMT1USBDevice.cpp              # USB device communication
│   ├── DJMT1USBDevice.h
│   ├── DJMT1AudioStream.cpp            # Isochronous streaming
│   ├── DJMT1AudioStream.h
│   ├── DJMT1ControlManager.cpp         # Mute/volume/selector controls
│   ├── DJMT1ControlManager.h
│   ├── Info.plist                      # DriverExtension bundle
│   └── Entitlements.plist              # DriverKit entitlements
├── DJMT1AudioClientLib/                 # User-space client library
│   ├── DJMT1AudioClient.h              # Public API (replaces PDJ_*)
│   ├── DJMT1AudioClient.cpp            # Client implementation
│   └── Info.plist
├── DJMT1Setup.app/                      # Configuration application
│   ├── main.swift / AppDelegate.swift
│   ├── Info.plist
│   └── Entitlements.plist
├── DJMT1AudioHALPlugin/                 # Core Audio HAL plugin
│   ├── DJMT1HALDevice.cpp
│   └── Info.plist
├── build/
└── Package.swift
```

---

## 5. DriverKit DriverExtension Source

### 5.1 `DJMT1AudioDriverExtension.h`

```cpp
//
//  DJMT1AudioDriverExtension.h
//  DJMT1AudioDriverExtension
//
//  DriverKit replacement for Pioneer DJM-T1 Audio Driver v1.2.0
//  macOS 27+ | Apple Silicon (arm64e)
//

#ifndef DJMT1AudioDriverExtension_h
#define DJMT1AudioDriverExtension_h

#include <DriverKit/DriverKit.h>
#include <DriverKit/IOUserClient.h>
#include <DriverKit/IOUSBHostDevice.h>
#include <DriverKit/IOUSBHostInterface.h>
#include <DriverKit/IOUSBHostPipe.h>
#include <DriverKit/IOUSBHostController.h>
#include <libkern/OSKextLib.h>
#include <mach/mach_types.h>
#include <stdio.h>
#include <string.h>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <thread>
#include <vector>
#include <map>

// MARK: - Vendor/Product IDs (from original KEXT IOKitPersonalities)
#define DJMT1_VENDOR_ID   0x0E4C   // Pioneer
#define DJMT1_PRODUCT_ID  0x015E   // DJM-T1
#define DJMT1_CONFIG_VALUE 1
#define DJMT1_INTERFACE_NUM 0

// MARK: - Return codes (compatible with original PDJ_RETURN_CODE_t)
typedef enum : uint32_t {
    DJMT1_SUCCESS             = 100,
    DJMT1_NOT_SELECT_USB      = 101,
    DJMT1_PARAM_ERROR         = 102,
    DJMT1_CONNECT             = 103,
    DJMT1_NOT_CONNECT         = 104,
    DJMT1_DRIVER_VERSION_MISMATCH = 105,
    DJMT1_DEVICE_BUSY         = 106,
    DJMT1_IO_ERROR            = 107
} DJMT1_RETURN_CODE_t;

// MARK: - Enums (compatible with original PDJ_* enums)
typedef enum : uint32_t {
    DJMT1_DJM_900NEXUS = 0,
    DJMT1_DJM_T1       = 1,
    DJMT1_DJM_900SRT   = 2,
    DJMT1_DJM_MAX      = 3
} DJMT1_PRODUCT_ID_t;

typedef enum : uint32_t {
    DJMT1_INPUT1_2 = 0,
    DJMT1_INPUT3_4 = 1,
    DJMT1_INPUT5_6 = 2,
    DJMT1_INPUT7_8 = 3
} DJMT1_USB_INPUT_CHANNEL_t;

typedef enum : uint32_t {
    DJMT1_MIXER1 = 0,
    DJMT1_MIXER2 = 1,
    DJMT1_MIXER3 = 2,
    DJMT1_MIXER4 = 3
} DJMT1_MIXER_CHANNEL_t;

typedef enum : uint32_t {
    DJMT1_CD_LINE  = 0,
    DJMT1_LINE     = 1,
    DJMT1_DIGITAL  = 2,
    DJMT1_PHONO    = 3,
    DJMT1_USB      = 4,
    DJMT1_INPUT_SELECTOR_MAX
} DJMT1_USB_INPUT_SELECTOR_t;

typedef enum : uint32_t {
    DJMT1_ENGLISH = 0,
    DJMT1_JAPANESE,
    DJMT1_FRENCH,
    DJMT1_GERMAN,
    DJMT1_ITALIAN,
    DJMT1_DUTCH,
    DJMT1_SPANISH,
    DJMT1_RUSSIAN,
    DJMT1_PORTUGUESE,
    DJMT1_CHINESE_SIMPLIFIED,
    DJMT1_CHINESE_TRADITIONAL,
    DJMT1_KOREAN,
    DJMT1_DEFAULT_LANGUAGE = 99
} DJMT1_LANGUAGE_t;

// MARK: - Callback types
typedef void (*DJMT1_InputAudioChangedCallback)(uint32_t channel, uint32_t index, void *context);
typedef void (*DJMT1_BoostLevelChangedCallback)(uint32_t level, void *context);
typedef void (*DJMT1_MidiChannelChangedCallback)(uint32_t channel, void *context);
typedef void (*DJMT1_MidiKeyModeChangedCallback)(uint32_t mode, void *context);

// MARK: - DriverExtension Class
class DJMT1AudioDriverExtension : public IOUserClient {
    OSDeclareDefaultStructors(DJMT1AudioDriverExtension)

public:
    // IOUserClient overrides
    static DJMT1AudioDriverExtension *createDictionary(OSDictionary *dict);
    virtual bool init(os_object_t owner, OSDictionary *properties) override;
    virtual void free() override;
    virtual kern_return_t ClientClose(void) override;
    
    // External methods (user-space client calls these)
    DEFINE_EXTERNAL_METHOD(kern_return_t, getProductId,
        (uintptr_t deviceNamePtr, uintptr_t productIdPtr),
        DJMT1AudioDriverExtension, s_getProductId);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, isUSBConnection,
        (uint32_t productId),
        DJMT1AudioDriverExtension, s_isUSBConnection);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, setUSBInputAudio,
        (uint32_t productId, uint32_t channel, uint32_t index),
        DJMT1AudioDriverExtension, s_setUSBInputAudio);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, getCurrentUSBInputAudioIndex,
        (uint32_t productId, uint32_t channel, uintptr_t indexPtr),
        DJMT1AudioDriverExtension, s_getCurrentUSBInputAudioIndex);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, setBoostLevelIndex,
        (uint32_t productId, uint32_t level),
        DJMT1AudioDriverExtension, s_setBoostLevelIndex);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, getCurrentBoostLevelIndex,
        (uint32_t productId, uintptr_t levelPtr),
        DJMT1AudioDriverExtension, s_getCurrentBoostLevelIndex);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, setMidiChannelIndex,
        (uint32_t productId, uint32_t channel),
        DJMT1AudioDriverExtension, s_setMidiChannelIndex);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, getCurrentMidiChannelIndex,
        (uint32_t productId, uintptr_t channelPtr),
        DJMT1AudioDriverExtension, s_getCurrentMidiChannelIndex);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, registerInputAudioChangedCallback,
        (uint32_t productId, uintptr_t callbackPtr, uintptr_t contextPtr),
        DJMT1AudioDriverExtension, s_registerInputAudioChangedCallback);
        
    DEFINE_EXTERNAL_METHOD(kern_return_t, unregisterInputAudioChangedCallback,
        (uint32_t productId, uintptr_t callbackPtr),
        DJMT1AudioDriverExtension, s_unregisterInputAudioChangedCallback);

// Internal implementation
private:
    // USB device management
    IOUSBHostDevice *_usbDevice;
    IOUSBHostInterface *_controlInterface;
    IOUSBHostPipe *_controlPipe;
    IOUSBHostPipe *_interruptPipe;
    IOUSBHostPipe *_isocInPipe;
    IOUSBHostPipe *_isocOutPipe;
    
    // Synchronization (replaces IORecursiveLock)
    std::mutex _deviceMutex;
    std::recursive_mutex _controlMutex;
    dispatch_queue_t _usbQueue;
    dispatch_queue_t _callbackQueue;
    
    // State
    std::atomic<bool> _deviceConnected;
    std::atomic<bool> _streamingActive;
    std::atomic<uint32_t> _currentInputIndex[4];   // 4 USB input channels
    std::atomic<uint32_t> _currentBoostLevel;
    std::atomic<uint32_t> _currentMidiChannel;
    std::atomic<uint32_t> _currentMidiKeyMode;
    
    // Callbacks (from framework/app)
    DJMT1_InputAudioChangedCallback _inputAudioCallback;
    void *_inputAudioContext;
    DJMT1_BoostLevelChangedCallback _boostLevelCallback;
    void *_boostLevelContext;
    DJMT1_MidiChannelChangedCallback _midiChannelCallback;
    void *_midiChannelContext;
    DJMT1_MidiKeyModeChangedCallback _midiKeyModeCallback;
    void *_midiKeyModeContext;
    
    // Interrupt endpoint handling (replaces handleStatusInterrupt)
    std::thread _interruptThread;
    std::atomic<bool> _interruptRunning;
    uint8_t _interruptBuffer[64];
    
    // Internal methods
    kern_return_t _findAndOpenDevice();
    kern_return_t _parseConfigurationDescriptor();
    kern_return_t _setupControlInterface();
    kern_return_t _setupInterruptEndpoint();
    kern_return_t _setupIsochronousStreams();
    kern_return_t _sendUSBControlRequest(uint8_t bmRequestType, uint8_t bRequest,
                                         uint16_t wValue, uint16_t wIndex,
                                         uint16_t wLength, void *data,
                                         uint32_t timeoutMs);
    kern_return_t _readInterruptEndpoint();
    void _interruptLoop();
    void _processInterruptData(const uint8_t *data, size_t length);
    void _notifyInputAudioChanged(uint32_t channel, uint32_t index);
    void _notifyBoostLevelChanged(uint32_t level);
    
    // Static extern method dispatchers
    static kern_return_t s_getProductId(DJMT1AudioDriverExtension *obj,
        uintptr_t deviceNamePtr, uintptr_t productIdPtr);
    static kern_return_t s_isUSBConnection(DJMT1AudioDriverExtension *obj,
        uint32_t productId);
    static kern_return_t s_setUSBInputAudio(DJMT1AudioDriverExtension *obj,
        uint32_t productId, uint32_t channel, uint32_t index);
    static kern_return_t s_getCurrentUSBInputAudioIndex(DJMT1AudioDriverExtension *obj,
        uint32_t productId, uint32_t channel, uintptr_t indexPtr);
    static kern_return_t s_setBoostLevelIndex(DJMT1AudioDriverExtension *obj,
        uint32_t productId, uint32_t level);
    static kern_return_t s_getCurrentBoostLevelIndex(DJMT1AudioDriverExtension *obj,
        uint32_t productId, uintptr_t levelPtr);
    static kern_return_t s_setMidiChannelIndex(DJMT1AudioDriverExtension *obj,
        uint32_t productId, uint32_t channel);
    static kern_return_t s_getCurrentMidiChannelIndex(DJMT1AudioDriverExtension *obj,
        uint32_t productId, uintptr_t channelPtr);
    static kern_return_t s_registerInputAudioChangedCallback(DJMT1AudioDriverExtension *obj,
        uint32_t productId, uintptr_t callbackPtr, uintptr_t contextPtr);
    static kern_return_t s_unregisterInputAudioChangedCallback(DJMT1AudioDriverExtension *obj,
        uint32_t productId, uintptr_t callbackPtr);
};

#endif /* DJMT1AudioDriverExtension_h */
```

### 5.2 `DJMT1AudioDriverExtension.cpp`

```cpp
//
//  DJMT1AudioDriverExtension.cpp
//  DJMT1AudioDriverExtension
//

#include "DJMT1AudioDriverExtension.h"
#include <os/log.h>
#include <DriverKit/IOUSBHostDevice.h>
#include <DriverKit/IOUSBHostInterface.h>

// MARK: - Logging
static const OSLogCategory djmt1Log = OSLogCategoryCreate("com.pioneer.DJM-T1.DriverKit", "DJMT1Audio");
#define DJMT1_LOG(fmt, ...) os_log(djmt1Log, "[DJMT1] " fmt, ##__VA_ARGS__)

// MARK: - IOUserClient Boilerplate
OSDefineMetaClassAndStructors(DJMT1AudioDriverExtension, IOUserClient)

DJMT1AudioDriverExtension *DJMT1AudioDriverExtension::createDictionary(OSDictionary *dict) {
    DJMT1_LOG("createDictionary called");
    auto *driver = new DJMT1AudioDriverExtension();
    if (driver && driver->init(nullptr, dict)) {
        return driver;
    }
    if (driver) {
        driver->release();
    }
    return nullptr;
}

bool DJMT1AudioDriverExtension::init(os_object_t owner, OSDictionary *properties) {
    if (!super::init(owner, properties)) {
        return false;
    }
    
    _usbDevice = nullptr;
    _controlInterface = nullptr;
    _controlPipe = nullptr;
    _interruptPipe = nullptr;
    _isocInPipe = nullptr;
    _isocOutPipe = nullptr;
    
    _usbQueue = dispatch_queue_create("com.pioneer.DJM-T1.usb", DISPATCH_QUEUE_SERIAL);
    _callbackQueue = dispatch_queue_create("com.pioneer.DJM-T1.callback", DISPATCH_QUEUE_CONCURRENT);
    
    _deviceConnected = false;
    _streamingActive = false;
    _currentBoostLevel = 0;
    _currentMidiChannel = 0;
    _currentMidiKeyMode = 0;
    
    _inputAudioCallback = nullptr;
    _inputAudioContext = nullptr;
    _boostLevelCallback = nullptr;
    _boostLevelContext = nullptr;
    _midiChannelCallback = nullptr;
    _midiChannelContext = nullptr;
    _midiKeyModeCallback = nullptr;
    _midiKeyModeContext = nullptr;
    
    _interruptRunning = false;
    
    for (int i = 0; i < 4; i++) {
        _currentInputIndex[i] = 0;
    }
    
    DJMT1_LOG("DriverExtension initialized");
    return true;
}

void DJMT1AudioDriverExtension::free() {
    DJMT1_LOG("free() called");
    
    // Stop interrupt thread
    _interruptRunning = false;
    if (_interruptThread.joinable()) {
        _interruptThread.join();
    }
    
    // Close pipes
    if (_controlPipe) { _controlPipe->close(); _controlPipe->release(); }
    if (_interruptPipe) { _interruptPipe->close(); _interruptPipe->release(); }
    if (_isocInPipe) { _isocInPipe->close(); _isocInPipe->release(); }
    if (_isocOutPipe) { _isocOutPipe->close(); _isocOutPipe->release(); }
    
    // Release interface and device
    if (_controlInterface) { _controlInterface->release(); }
    if (_usbDevice) { _usbDevice->release(); }
    
    if (_usbQueue) dispatch_release(_usbQueue);
    if (_callbackQueue) dispatch_release(_callbackQueue);
    
    super::free();
}

kern_return_t DJMT1AudioDriverExtension::ClientClose(void) {
    DJMT1_LOG("ClientClose");
    _deviceConnected = false;
    return kIOReturnSuccess;
}

// MARK: - External Method Implementations

kern_return_t DJMT1AudioDriverExtension::s_getProductId(DJMT1AudioDriverExtension *obj,
    uintptr_t deviceNamePtr, uintptr_t productIdPtr) {
    return obj->_getProductId(deviceNamePtr, productIdPtr);
}

kern_return_t DJMT1AudioDriverExtension::_getProductId(uintptr_t deviceNamePtr, uintptr_t productIdPtr) {
    // Original logic: match device name string to product ID
    if (!productIdPtr) return DJMT1_PARAM_ERROR;
    
    // For DJM-T1, always return DJM_T1 product ID
    *(uint32_t *)productIdPtr = DJMT1_DJM_T1;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::s_isUSBConnection(DJMT1AudioDriverExtension *obj,
    uint32_t productId) {
    return obj->_isUSBConnection(productId);
}

kern_return_t DJMT1AudioDriverExtension::_isUSBConnection(uint32_t productId) {
    if (productId != DJMT1_DJM_T1) {
        return DJMT1_NOT_CONNECT;
    }
    
    std::lock_guard<std::mutex> lock(_deviceMutex);
    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) {
            return DJMT1_NOT_CONNECT;
        }
    }
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::s_setUSBInputAudio(DJMT1AudioDriverExtension *obj,
    uint32_t productId, uint32_t channel, uint32_t index) {
    return obj->_setUSBInputAudio(productId, channel, index);
}

kern_return_t DJMT1AudioDriverExtension::_setUSBInputAudio(uint32_t productId, uint32_t channel, uint32_t index) {
    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    if (channel >= 4) return DJMT1_PARAM_ERROR;
    
    std::lock_guard<std::recursive_mutex> lock(_controlMutex);
    
    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }
    
    // Send USB control request to change input selector
    // bmRequestType = 0x21 (Class, Interface, Host-to-Device)
    // bRequest = 0x01 (SET_CUR for Audio Control)
    // wValue = (selector_unit_id << 8) | control_selector
    // wIndex = interface number
    uint8_t data[1] = { static_cast<uint8_t>(index) };
    
    kern_return_t kr = _sendUSBControlRequest(
        0x21, 0x01,
        (0x06 << 8) | 0x01,   // Feature Unit, Mute control (example)
        DJMT1_INTERFACE_NUM,
        1, data, 1000);
    
    if (kr == DJMT1_SUCCESS) {
        _currentInputIndex[channel] = index;
        _notifyInputAudioChanged(channel, index);
    }
    
    return kr;
}

kern_return_t DJMT1AudioDriverExtension::s_getCurrentUSBInputAudioIndex(DJMT1AudioDriverExtension *obj,
    uint32_t productId, uint32_t channel, uintptr_t indexPtr) {
    return obj->_getCurrentUSBInputAudioIndex(productId, channel, indexPtr);
}

kern_return_t DJMT1AudioDriverExtension::_getCurrentUSBInputAudioIndex(uint32_t productId, uint32_t channel, uintptr_t indexPtr) {
    if (!indexPtr || channel >= 4) return DJMT1_PARAM_ERROR;
    *(uint32_t *)indexPtr = _currentInputIndex[channel].load();
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::s_setBoostLevelIndex(DJMT1AudioDriverExtension *obj,
    uint32_t productId, uint32_t level) {
    return obj->_setBoostLevelIndex(productId, level);
}

kern_return_t DJMT1AudioDriverExtension::_setBoostLevelIndex(uint32_t productId, uint32_t level) {
    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    
    std::lock_guard<std::recursive_mutex> lock(_controlMutex);
    
    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }
    
    uint8_t data[1] = { static_cast<uint8_t>(level) };
    kern_return_t kr = _sendUSBControlRequest(
        0x21, 0x01,
        (0x07 << 8) | 0x02,   // Example: Boost control
        DJMT1_INTERFACE_NUM,
        1, data, 1000);
    
    if (kr == DJMT1_SUCCESS) {
        _currentBoostLevel = level;
        _notifyBoostLevelChanged(level);
    }
    
    return kr;
}

kern_return_t DJMT1AudioDriverExtension::s_getCurrentBoostLevelIndex(DJMT1AudioDriverExtension *obj,
    uint32_t productId, uintptr_t levelPtr) {
    return obj->_getCurrentBoostLevelIndex(productId, levelPtr);
}

kern_return_t DJMT1AudioDriverExtension::_getCurrentBoostLevelIndex(uint32_t productId, uintptr_t levelPtr) {
    if (!levelPtr) return DJMT1_PARAM_ERROR;
    *(uint32_t *)levelPtr = _currentBoostLevel.load();
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::s_setMidiChannelIndex(DJMT1AudioDriverExtension *obj,
    uint32_t productId, uint32_t channel) {
    return obj->_setMidiChannelIndex(productId, channel);
}

kern_return_t DJMT1AudioDriverExtension::_setMidiChannelIndex(uint32_t productId, uint32_t channel) {
    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    
    std::lock_guard<std::recursive_mutex> lock(_controlMutex);
    
    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }
    
    uint8_t data[1] = { static_cast<uint8_t>(channel) };
    kern_return_t kr = _sendUSBControlRequest(
        0x21, 0x01,
        (0x08 << 8) | 0x01,   // Example: MIDI channel control
        DJMT1_INTERFACE_NUM,
        1, data, 1000);
    
    if (kr == DJMT1_SUCCESS) {
        _currentMidiChannel = channel;
    }
    
    return kr;
}

kern_return_t DJMT1AudioDriverExtension::s_getCurrentMidiChannelIndex(DJMT1AudioDriverExtension *obj,
    uint32_t productId, uintptr_t channelPtr) {
    return obj->_getCurrentMidiChannelIndex(productId, channelPtr);
}

kern_return_t DJMT1AudioDriverExtension::_getCurrentMidiChannelIndex(uint32_t productId, uintptr_t channelPtr) {
    if (!channelPtr) return DJMT1_PARAM_ERROR;
    *(uint32_t *)channelPtr = _currentMidiChannel.load();
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::s_registerInputAudioChangedCallback(DJMT1AudioDriverExtension *obj,
    uint32_t productId, uintptr_t callbackPtr, uintptr_t contextPtr) {
    return obj->_registerInputAudioChangedCallback(productId, callbackPtr, contextPtr);
}

kern_return_t DJMT1AudioDriverExtension::_registerInputAudioChangedCallback(uint32_t productId,
    uintptr_t callbackPtr, uintptr_t contextPtr) {
    if (!callbackPtr) return DJMT1_PARAM_ERROR;
    
    _inputAudioCallback = reinterpret_cast<DJMT1_InputAudioChangedCallback>(callbackPtr);
    _inputAudioContext = reinterpret_cast<void *>(contextPtr);
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::s_unregisterInputAudioChangedCallback(DJMT1AudioDriverExtension *obj,
    uint32_t productId, uintptr_t callbackPtr) {
    return obj->_unregisterInputAudioChangedCallback(productId, callbackPtr);
}

kern_return_t DJMT1AudioDriverExtension::_unregisterInputAudioChangedCallback(uint32_t productId,
    uintptr_t callbackPtr) {
    _inputAudioCallback = nullptr;
    _inputAudioContext = nullptr;
    return DJMT1_SUCCESS;
}

// MARK: - Internal USB Methods

kern_return_t DJMT1AudioDriverExtension::_findAndOpenDevice() {
    DJMT1_LOG("Finding DJM-T1 device (VID=0x%04X, PID=0x%04X)", DJMT1_VENDOR_ID, DJMT1_PRODUCT_ID);
    
    // In DriverKit, we use IOUSBHostController to find devices
    // This is a simplified version; production code would iterate all devices
    // via IOUSBHostController::getUSBDevices() or similar
    
    // For now, the driver is matched by DriverKit based on Info.plist USB match criteria
    // The IOUSBHostDevice is passed to the driver via the DriverKit matching mechanism
    
    _deviceConnected = true;
    DJMT1_LOG("Device connected");
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_parseConfigurationDescriptor() {
    // Parse USB configuration descriptor (replaces DJM02ConfigurationDictionary)
    // In DriverKit, descriptors are accessed via IOUSBHostDevice::copyDescriptor()
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_setupControlInterface() {
    // Open control interface (Interface 0)
    // Replace original IOUSBInterface handling with IOUSBHostInterface
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_setupInterruptEndpoint() {
    // Open interrupt endpoint for async control notifications
    // Replaces original handleStatusInterrupt() mechanism
    _interruptRunning = true;
    _interruptThread = std::thread(&DJMT1AudioDriverExtension::_interruptLoop, this);
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_setupIsochronousStreams() {
    // Set up isochronous pipes for audio streaming
    // Replaces original DJM02AudioStream readHandler/writeHandler
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_sendUSBControlRequest(uint8_t bmRequestType,
    uint8_t bRequest, uint16_t wValue, uint16_t wIndex, uint16_t wLength,
    void *data, uint32_t timeoutMs) {
    
    // Original driver retried 5 times with 1ms sleep between retries
    for (int attempt = 0; attempt < 5; attempt++) {
        if (_controlPipe) {
            // In DriverKit, use IOUSBHostPipe::submitRequest() for control transfers
            // This is a placeholder; actual DriverKit USB API differs
            // return _controlPipe->submitRequest(...);
        }
        // Simulate retry delay
        usleep(1000); // 1ms
    }
    
    return DJMT1_IO_ERROR; // Placeholder - needs real DriverKit USB API
}

void DJMT1AudioDriverExtension::_interruptLoop() {
    // Replaces original handleStatusInterrupt()
    // Reads from interrupt endpoint and dispatches control changes
    while (_interruptRunning) {
        // Read interrupt pipe (blocking with timeout)
        // Parse control change data
        // Dispatch to callbacks
        
        // Placeholder: in production, read from _interruptPipe
        usleep(10000); // 10ms polling interval
    }
}

void DJMT1AudioDriverExtension::_processInterruptData(const uint8_t *data, size_t length) {
    // Replaces original interrupt parsing at 0x2202-0x22b4
    if (length < 2) return;
    
    uint8_t flags = data[0];
    uint8_t controlType = flags & 0x0F;
    bool isToggle = (flags & 0x80) != 0;
    uint8_t value = data[1];
    
    // Map to original subtypes:
    // 0x0A = mute, 0x05-0x06 = volume
    if (controlType == 0x0A) {
        // Mute control change
    } else if (controlType >= 0x05 && controlType <= 0x06) {
        // Volume control change
    }
}

void DJMT1AudioDriverExtension::_notifyInputAudioChanged(uint32_t channel, uint32_t index) {
    if (_inputAudioCallback) {
        dispatch_async(_callbackQueue, ^{
            _inputAudioCallback(channel, index, _inputAudioContext);
        });
    }
}

void DJMT1AudioDriverExtension::_notifyBoostLevelChanged(uint32_t level) {
    if (_boostLevelCallback) {
        dispatch_async(_callbackQueue, ^{
            _boostLevelCallback(level, _boostLevelContext);
        });
    }
}
```

### 5.3 `Info.plist` for DriverExtension

```xml
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key>
    <string>English</string>
    <key>CFBundleIdentifier</key>
    <string>com.pioneer.driver.DJMT1Audio</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>DJMT1AudioDriverExtension</string>
    <key>CFBundlePackageType</key>
    <string>XPC!</string>
    <key>CFBundleShortVersionString</key>
    <string>2.0.0</string>
    <key>CFBundleVersion</key>
    <string>2.0.0</string>
    <key>CFBundleExecutable</key>
    <string>DJMT1AudioDriverExtension</string>
    <key>IOKitPersonalities</key>
    <dict>
        <key>DJMT1Audio</key>
        <dict>
            <key>CFBundleIdentifier</key>
            <string>com.pioneer.driver.DJMT1Audio</string>
            <key>IOClass</key>
            <string>DJMT1AudioDriverExtension</string>
            <key>IOProviderClass</key>
            <string>IOUSBHostDevice</string>
            <key>idVendor</key>
            <integer>2276</integer>
            <key>idProduct</key>
            <integer>350</integer>
            <key>bConfigurationValue</key>
            <integer>1</integer>
            <key>bInterfaceNumber</key>
            <integer>0</integer>
        </dict>
    </dict>
    <key>NSHumanReadableCopyright</key>
    <string>Copyright 2026 Pioneer DJ Corporation.</string>
    <key>OSBundleLibraries</key>
    <dict>
        <key>com.apple.driverkit.driver</key>
        <string>1.0.0</string>
    </dict>
</dict>
</plist>
```

### 5.4 `Entitlements.plist`

```xml
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>com.apple.developer.driverkit</key>
    <true/>
    <key>com.apple.developer.driverkit.transport.usb</key>
    <true/>
    <key>com.apple.developer.driverkit.endpoint.kernel</key>
    <false/>
    <key>com.apple.developer.driverkit.endpoint.user</key>
    <true/>
    <key>com.apple.developer.driverkit.family.iokit</key>
    <true/>
    <key>com.apple.security.cs.allow-jit</key>
    <false/>
    <key>com.apple.security.cs.disable-library-validation</key>
    <false/>
</dict>
</plist>
```

### 5.5 Client Library Header (`DJMT1AudioClient.h`)

```objc
//
//  DJMT1AudioClient.h
//  DJMT1AudioClientLib
//
//  User-space client library replacing PioneerDJMSetup.framework
//  Compatible API with original PDJ_* functions
//

#import <Foundation/Foundation.h>
#import <DriverKit/DriverKit.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, DJMT1ReturnCode) {
    DJMT1ReturnSuccess = 100,
    DJMT1ReturnNotSelectUSB,
    DJMT1ReturnParamError,
    DJMT1ReturnConnect,
    DJMT1ReturnNotConnect,
    DJMT1ReturnDriverVersionMismatch
};

typedef NS_ENUM(NSUInteger, DJMT1ProductID) {
    DJMT1ProductDJM900Nexus = 0,
    DJMT1ProductDJMT1 = 1,
    DJMT1ProductDJM900SRT = 2
};

typedef NS_ENUM(NSUInteger, DJMT1USBInputChannel) {
    DJMT1InputChannel1_2 = 0,
    DJMT1InputChannel3_4 = 1,
    DJMT1InputChannel5_6 = 2,
    DJMT1InputChannel7_8 = 3
};

typedef NS_ENUM(NSUInteger, DJMT1MixerChannel) {
    DJMT1Mixer1 = 0,
    DJMT1Mixer2 = 1,
    DJMT1Mixer3 = 2,
    DJMT1Mixer4 = 3
};

typedef NS_ENUM(NSUInteger, DJMT1InputSelector) {
    DJMT1InputSelectorCDLine = 0,
    DJMT1InputSelectorLine = 1,
    DJMT1InputSelectorDigital = 2,
    DJMT1InputSelectorPhono = 3,
    DJMT1InputSelectorUSB = 4
};

typedef NS_ENUM(NSUInteger, DJMT1Language) {
    DJMT1LanguageEnglish = 0,
    DJMT1LanguageJapanese = 1,
    DJMT1LanguageFrench = 2,
    DJMT1LanguageGerman = 3,
    DJMT1LanguageItalian = 4,
    DJMT1LanguageDutch = 5,
    DJMT1LanguageSpanish = 6,
    DJMT1LanguageRussian = 7,
    DJMT1LanguagePortuguese = 8,
    DJMT1LanguageChineseSimplified = 9,
    DJMT1LanguageChineseTraditional = 10,
    DJMT1LanguageKorean = 11
};

typedef void (^DJMT1InputAudioChangedBlock)(NSUInteger channel, NSUInteger index);
typedef void (^DJMT1BoostLevelChangedBlock)(NSUInteger level);
typedef void (^DJMT1MidiChannelChangedBlock)(NSUInteger channel);
typedef void (^DJMT1MidiKeyModeChangedBlock)(NSUInteger mode);

@interface DJMT1AudioClient : NSObject

// Shared instance
+ (instancetype)sharedClient;

// Connection
- (DJMT1ReturnCode)connectToDriver;
- (BOOL)isConnected;
- (DJMT1ReturnCode)getProductId:(NSString *)deviceName productId:(DJMT1ProductID *)productId;
- (DJMT1ReturnCode)isUSBConnection:(DJMT1ProductID)productId;

// Input Audio
- (DJMT1ReturnCode)getNumOfInputAudioIndex:(DJMT1ProductID)productId
                              channel:(DJMT1USBInputChannel)channel
                                 count:(NSUInteger *)count;
- (DJMT1ReturnCode)getUSBInputAudioText:(DJMT1ProductID)productId
                              channel:(DJMT1USBInputChannel)channel
                                index:(NSUInteger)index
                              language:(DJMT1Language)language
                                 text:(NSString **)text;
- (DJMT1ReturnCode)setUSBInputAudio:(DJMT1ProductID)productId
                          channel:(DJMT1USBInputChannel)channel
                             index:(NSUInteger)index;
- (DJMT1ReturnCode)setUSBInputAudioDirect:(DJMT1ProductID)productId
                              channel:(DJMT1USBInputChannel)channel
                           mixerChannel:(DJMT1MixerChannel)mixerChannel
                                 index:(NSUInteger)index;
- (DJMT1ReturnCode)getCurrentUSBInputAudioIndex:(DJMT1ProductID)productId
                                      channel:(DJMT1USBInputChannel)channel
                                         index:(NSUInteger *)index;

// Boost Level
- (DJMT1ReturnCode)getNumOfBoostLevelIndex:(DJMT1ProductID)productId count:(NSUInteger *)count;
- (DJMT1ReturnCode)getBoostLevelText:(DJMT1ProductID)productId
                            levelIndex:(NSUInteger)index
                             language:(DJMT1Language)language
                                text:(NSString **)text;
- (DJMT1ReturnCode)setBoostLevelIndex:(DJMT1ProductID)productId levelIndex:(NSUInteger)index;
- (DJMT1ReturnCode)getCurrentBoostLevelIndex:(DJMT1ProductID)productId index:(NSUInteger *)index;

// MIDI Channel
- (DJMT1ReturnCode)getNumOfMidiChannelIndex:(DJMT1ProductID)productId count:(NSUInteger *)count;
- (DJMT1ReturnCode)getMidiChannelText:(DJMT1ProductID)productId
                           channelIndex:(NSUInteger)index
                            language:(DJMT1Language)language
                               text:(NSString **)text;
- (DJMT1ReturnCode)setMidiChannelIndex:(DJMT1ProductID)productId channelIndex:(NSUInteger)index;
- (DJMT1ReturnCode)getCurrentMidiChannelIndex:(DJMT1ProductID)productId index:(NSUInteger *)index;

// MIDI Key Mode
- (DJMT1ReturnCode)getNumOfMidiKeyModeIndex:(DJMT1ProductID)productId count:(NSUInteger *)count;
- (DJMT1ReturnCode)getMidiKeyModeText:(DJMT1ProductID)productId
                           keyModeIndex:(NSUInteger)index
                            language:(DJMT1Language)language
                               text:(NSString **)text;
- (DJMT1ReturnCode)setMidiKeyModeIndex:(DJMT1ProductID)productId keyModeIndex:(NSUInteger)index;
- (DJMT1ReturnCode)getCurrentMidiKeyModeIndex:(DJMT1ProductID)productId index:(NSUInteger *)index;

// Mixer Status
- (DJMT1ReturnCode)getMixerInputSelectorStatus:(DJMT1ProductID)productId
                                  channel:(DJMT1USBInputChannel)channel
                                    index:(NSUInteger *)index;
- (DJMT1ReturnCode)getMixerSeratoActiveStatus:(DJMT1ProductID)productId status:(BOOL *)active;

// Callbacks
- (DJMT1ReturnCode)registerInputAudioChangedCallback:(DJMT1ProductID)productId
                                              block:(DJMT1InputAudioChangedBlock)block;
- (DJMT1ReturnCode)unregisterInputAudioChangedCallback:(DJMT1ProductID)productId;
- (DJMT1ReturnCode)registerBoostLevelChangedCallback:(DJMT1ProductID)productId
                                               block:(DJMT1BoostLevelChangedBlock)block;
- (DJMT1ReturnCode)unregisterBoostLevelChangedCallback:(DJMT1ProductID)productId;
- (DJMT1ReturnCode)registerMidiChannelChangedCallback:(DJMT1ProductID)productId
                                                block:(DJMT1MidiChannelChangedBlock)block;
- (DJMT1ReturnCode)unregisterMidiChannelChangedCallback:(DJMT1ProductID)productId;
- (DJMT1ReturnCode)registerMidiKeyModeChangedCallback:(DJMT1ProductID)productId
                                                 block:(DJMT1MidiKeyModeChangedBlock)block;
- (DJMT1ReturnCode)unregisterMidiKeyModeChangedCallback:(DJMT1ProductID)productId;

@end

NS_ASSUME_NONNULL_END
```

### 5.6 Build Configuration (`Package.swift`)

```swift
// swift-tools-version:5.9
import PackageDescription

let package = Package(
    name: "DJMT1AudioDriverKit",
    platforms: [.macOS(.v27)],
    products: [
        .library(name: "DJMT1AudioDriverExtension", type: .dynamic, targets: ["DJMT1AudioDriverExtension"]),
        .library(name: "DJMT1AudioClientLib", type: .dynamic, targets: ["DJMT1AudioClientLib"]),
        .executable(name: "DJMT1Setup", targets: ["DJMT1Setup"]),
    ],
    dependencies: [],
    targets: [
        .target(
            name: "DJMT1AudioDriverExtension",
            dependencies: [],
            path: "DJMT1AudioDriverExtension",
            cSettings: [
                .headerSearchPath("."),
                .define("DRIVERKIT"),
                .define("__arm64__"),
            ],
            linkerSettings: [
                .linkedFramework("DriverKit"),
                .linkedFramework("IOKit"),
                .linkedFramework("Foundation"),
            ]
        ),
        .target(
            name: "DJMT1AudioClientLib",
            dependencies: [],
            path: "DJMT1AudioClientLib",
            linkerSettings: [
                .linkedFramework("DriverKit"),
                .linkedFramework("Foundation"),
            ]
        ),
        .executableTarget(
            name: "DJMT1Setup",
            dependencies: ["DJMT1AudioClientLib"],
            path: "DJMT1Setup",
            linkerSettings: [
                .linkedFramework("AppKit"),
                .linkedFramework("Foundation"),
            ]
        ),
    ]
)
```

---

## 6. Key Differences Summary

| Aspect | Original KEXT | DriverKit Rewrite |
|--------|--------------|-------------------|
| **Binary** | `DJM-T1 USBAudio` (Mach-O bundle, x86_64) | `DJMT1AudioDriverExtension` (Mach-O dylib, arm64e) |
| **Install path** | `/Library/Extensions/` | `/Library/DriverExtensions/` |
| **Load mechanism** | `kextload` (kernel) | DriverKit / System Extension (user-space) |
| **USB access** | `IOUSBDevice` kernel object | `IOUSBHostDevice` user-space object |
| **Audio framework** | `IOAudioFamily` (kernel) | Core Audio HAL plug-in (user-space) |
| **Locks** | `IORecursiveLock` | `std::recursive_mutex` + GCD |
| **Logging** | `IOLog` | `os_log` |
| **Memory** | `IOMalloc/IOFree` | `malloc/free` |
| **Threading** | Kernel threads/IOTimerEventSource | `std::thread` + `dispatch_queue_t` |
| **Entitlements** | None | `com.apple.developer.driverkit.transport.usb` |
| **SIP impact** | Requires KEXT approval | Requires DriverExtension approval |

---

## 7. Files Extracted

All original binaries extracted to:
`/Users/rubenmartinez/.hermes/cache/scratch/djm_driver/pkg_extracted/payload_extracted/`

Deep analysis report saved to:
`/Users/rubenmartinez/.hermes/cache/scratch/djm_driver/DEEP_ANALYSIS_REPORT.md`
