//===----------------------------------------------------------------------===//
// DJMT1AudioDriverExtension.h
// DriverKit replacement for Pioneer DJM-T1 Audio Driver v1.2.0
// macOS 27+ | Apple Silicon (arm64e)
// Replaces: DJM-T1 USBAudio.kext (IOKit kernel extension)
//===----------------------------------------------------------------------===//

#ifndef DJMT1AudioDriverExtension_h
#define DJMT1AudioDriverExtension_h

#include <DriverKit/DriverKit.h>
#include <DriverKit/IOUserClient.h>

// USB Host stub headers (real DriverKit USB API headers not available in all SDKs)
#include "USBHostStubs/IOUSBHostDevice.h"
#include "USBHostStubs/IOUSBHostInterface.h"
#include "USBHostStubs/IOUSBHostPipe.h"
#include "USBHostStubs/IOUSBHostController.h"

#include <mach/mach_types.h>
#include <stdio.h>
#include <string.h>
#include <mutex>
#include <atomic>
#include <thread>
#include <vector>
#include <map>

// MARK: - Vendor/Product IDs (from original KEXT IOKitPersonalities)
#define DJMT1_VENDOR_ID   0x0E4C   // Pioneer (2276)
#define DJMT1_PRODUCT_ID  0x015E   // DJM-T1 (350)
#define DJMT1_CONFIG_VALUE 1
#define DJMT1_INTERFACE_NUM 0

// MARK: - Return codes (compatible with original PDJ_RETURN_CODE_t)
typedef enum : uint32_t {
    DJMT1_SUCCESS                     = 100,
    DJMT1_NOT_SELECT_USB              = 101,
    DJMT1_PARAM_ERROR                 = 102,
    DJMT1_CONNECT                     = 103,
    DJMT1_NOT_CONNECT                 = 104,
    DJMT1_DRIVER_VERSION_MISMATCH     = 105,
    DJMT1_DEVICE_BUSY                 = 106,
    DJMT1_IO_ERROR                    = 107,
    DJMT1_DEVICE_NOT_FOUND            = 108,
    DJMT1_UNSUPPORTED_FORMAT          = 109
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

// MARK: - Callback types (compatible with original PDJ_* callbacks)
typedef void (*DJMT1_InputAudioChangedCallback)(uint32_t channel, uint32_t index, void *context);
typedef void (*DJMT1_BoostLevelChangedCallback)(uint32_t level, void *context);
typedef void (*DJMT1_MidiChannelChangedCallback)(uint32_t channel, void *context);
typedef void (*DJMT1_MidiKeyModeChangedCallback)(uint32_t mode, void *context);

// MARK: - External method selectors (must match client library)
enum DJMT1ExternalMethodSelector : uint64_t {
    kDJMT1MethodGetProductId                     = 0,
    kDJMT1MethodGetDriverVersionText             = 1,
    kDJMT1MethodIsUSBConnection                  = 2,
    kDJMT1MethodGetNumOfInputAudioIndex          = 3,
    kDJMT1MethodGetUSBInputAudioText             = 4,
    kDJMT1MethodSetUSBInputAudio                 = 5,
    kDJMT1MethodSetUSBInputAudioDirect           = 6,
    kDJMT1MethodGetCurrentUSBInputAudioIndex     = 7,
    kDJMT1MethodGetNumOfBoostLevelIndex          = 8,
    kDJMT1MethodGetBoostLevelText                = 9,
    kDJMT1MethodSetBoostLevelIndex               = 10,
    kDJMT1MethodGetCurrentBoostLevelIndex        = 11,
    kDJMT1MethodGetNumOfMidiChannelIndex         = 12,
    kDJMT1MethodGetMidiChannelText               = 13,
    kDJMT1MethodSetMidiChannelIndex              = 14,
    kDJMT1MethodGetCurrentMidiChannelIndex       = 15,
    kDJMT1MethodGetNumOfMidiKeyModeIndex         = 16,
    kDJMT1MethodGetMidiKeyModeText               = 17,
    kDJMT1MethodSetMidiKeyModeIndex              = 18,
    kDJMT1MethodGetCurrentMidiKeyModeIndex       = 19,
    kDJMT1MethodGetMixerInputSelectorStatus      = 20,
    kDJMT1MethodGetMixerSeratoActiveStatus       = 21,
    kDJMT1MethodRegisterInputAudioChangedCallback= 22,
    kDJMT1MethodUnregisterInputAudioChangedCallback = 23,
    kDJMT1MethodRegisterBoostLevelChangedCallback= 24,
    kDJMT1MethodUnregisterBoostLevelChangedCallback = 25,
    kDJMT1MethodRegisterMidiChannelChangedCallback = 26,
    kDJMT1MethodUnregisterMidiChannelChangedCallback = 27,
    kDJMT1MethodRegisterMidiKeyModeChangedCallback = 28,
    kDJMT1MethodUnregisterMidiKeyModeChangedCallback = 29,
    kDJMT1MethodCount
};

// MARK: - DriverExtension Class
// Subclasses IOUserClient (DriverKit user-space driver model)
class DJMT1AudioDriverExtension : public IOUserClient {
public:
    // IOUserClient overrides (DriverKit native API)
    virtual bool init() override;
    virtual void free() override;
    virtual kern_return_t ExternalMethod(
        uint64_t                            selector,
        IOUserClientMethodArguments *       arguments,
        const IOUserClientMethodDispatch *  dispatch,
        OSObject *                          target,
        void *                              reference) override;

    // Factory method for DriverKit matching
    static DJMT1AudioDriverExtension *createDictionary(OSDictionary *dict);

private:
    // USB device management (replaces IOUSBDevice from original KEXT)
    IOUSBHostDevice  *_usbDevice;
    IOUSBHostInterface *_controlInterface;
    IOUSBHostPipe    *_controlPipe;
    IOUSBHostPipe    *_interruptPipe;
    IOUSBHostPipe    *_isocInPipe;
    IOUSBHostPipe    *_isocOutPipe;

    // Synchronization (replaces IORecursiveLock from original KEXT)
    std::mutex        _deviceMutex;
    std::recursive_mutex _controlMutex;
    dispatch_queue_t  _usbQueue;
    dispatch_queue_t  _callbackQueue;

    // Device state
    std::atomic<bool>  _deviceConnected;
    std::atomic<bool>  _streamingActive;
    std::atomic<bool>  _terminated;

    // Control state
    std::atomic<uint32_t> _currentInputIndex[4];
    std::atomic<uint32_t> _currentBoostLevel;
    std::atomic<uint32_t> _currentMidiChannel;
    std::atomic<uint32_t> _currentMidiKeyMode;

    // Callbacks (from framework/app)
    DJMT1_InputAudioChangedCallback    _inputAudioCallback;
    void                              *_inputAudioContext;
    DJMT1_BoostLevelChangedCallback    _boostLevelCallback;
    void                              *_boostLevelContext;
    DJMT1_MidiChannelChangedCallback   _midiChannelCallback;
    void                              *_midiChannelContext;
    DJMT1_MidiKeyModeChangedCallback   _midiKeyModeCallback;
    void                              *_midiKeyModeContext;

    // Interrupt endpoint handling
    std::thread     _interruptThread;
    std::atomic<bool> _interruptRunning;
    uint8_t         _interruptBuffer[64];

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
    void _interruptLoop();
    void _processInterruptData(const uint8_t *data, size_t length);
    void _notifyInputAudioChanged(uint32_t channel, uint32_t index);
    void _notifyBoostLevelChanged(uint32_t level);
    void _notifyMidiChannelChanged(uint32_t channel);
    void _notifyMidiKeyModeChanged(uint32_t mode);

    // External method handlers
    kern_return_t _handleGetProductId(IOUserClientMethodArguments *args);
    kern_return_t _handleGetDriverVersionText(IOUserClientMethodArguments *args);
    kern_return_t _handleIsUSBConnection(IOUserClientMethodArguments *args);
    kern_return_t _handleSetUSBInputAudio(IOUserClientMethodArguments *args);
    kern_return_t _handleSetUSBInputAudioDirect(IOUserClientMethodArguments *args);
    kern_return_t _handleGetCurrentUSBInputAudioIndex(IOUserClientMethodArguments *args);
    kern_return_t _handleSetBoostLevelIndex(IOUserClientMethodArguments *args);
    kern_return_t _handleGetCurrentBoostLevelIndex(IOUserClientMethodArguments *args);
    kern_return_t _handleSetMidiChannelIndex(IOUserClientMethodArguments *args);
    kern_return_t _handleGetCurrentMidiChannelIndex(IOUserClientMethodArguments *args);
    kern_return_t _handleSetMidiKeyModeIndex(IOUserClientMethodArguments *args);
    kern_return_t _handleGetCurrentMidiKeyModeIndex(IOUserClientMethodArguments *args);
    kern_return_t _handleGetMixerInputSelectorStatus(IOUserClientMethodArguments *args);
    kern_return_t _handleGetMixerSeratoActiveStatus(IOUserClientMethodArguments *args);
    kern_return_t _handleRegisterInputAudioChangedCallback(IOUserClientMethodArguments *args);
    kern_return_t _handleUnregisterInputAudioChangedCallback(IOUserClientMethodArguments *args);
    kern_return_t _handleRegisterBoostLevelChangedCallback(IOUserClientMethodArguments *args);
    kern_return_t _handleUnregisterBoostLevelChangedCallback(IOUserClientMethodArguments *args);
    kern_return_t _handleRegisterMidiChannelChangedCallback(IOUserClientMethodArguments *args);
    kern_return_t _handleUnregisterMidiChannelChangedCallback(IOUserClientMethodArguments *args);
    kern_return_t _handleRegisterMidiKeyModeChangedCallback(IOUserClientMethodArguments *args);
    kern_return_t _handleUnregisterMidiKeyModeChangedCallback(IOUserClientMethodArguments *args);
};

#endif /* DJMT1AudioDriverExtension_h */
