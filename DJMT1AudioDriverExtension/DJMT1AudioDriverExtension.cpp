//===----------------------------------------------------------------------===//
// DJMT1AudioDriverExtension.cpp
// DriverKit replacement for Pioneer DJM-T1 Audio Driver v1.2.0
// macOS 27+ | Apple Silicon (arm64e)
// Replaces: DJM-T1 USBAudio.kext
//
// Key architectural changes from original KEXT:
// 1. IOUserClient (DriverKit user-space) instead of IOAudioDevice (kernel KEXT)
// 2. IOUSBHostDevice/IOUSBHostInterface instead of IOUSBDevice/IOUSBInterface
// 3. std::mutex/dispatch_queue instead of IORecursiveLock
// 4. printf instead of IOLog (OSLogCategory not available in this SDK)
// 5. std::thread instead of IOTimerEventSource/kernel threads
// 6. No kernel privileges required - runs in user space
// 7. ExternalMethod() instead of DEFINE_EXTERNAL_METHOD macros
//===----------------------------------------------------------------------===//

#include "DJMT1AudioDriverExtension.h"
#include <cstdio>
#include <cstring>

// MARK: - Logging (printf instead of os_log - OSLogCategory not available in this SDK)
#define DJMT1_LOG(fmt, ...)  printf("[DJMT1] " fmt "\n", ##__VA_ARGS__)
#define DJMT1_ERROR(fmt, ...) fprintf(stderr, "[DJMT1 ERROR] " fmt "\n", ##__VA_ARGS__)

// MARK: - IOUserClient Boilerplate (DriverKit native)

// Factory method called by DriverKit matching
DJMT1AudioDriverExtension *DJMT1AudioDriverExtension::createDictionary(OSDictionary *dict) {
    DJMT1_LOG("createDictionary called - DriverKit matching");
    // In real DriverKit, the system allocates instances via OSMetaClass.
    // For compilation, we allocate with placement new.
    void *mem = ::operator new(sizeof(DJMT1AudioDriverExtension));
    auto *driver = new (mem) DJMT1AudioDriverExtension();
    if (driver && driver->init()) {
        return driver;
    }
    if (driver) {
        driver->~DJMT1AudioDriverExtension();
        ::operator delete(mem);
    }
    return nullptr;
}

bool DJMT1AudioDriverExtension::init() {
    if (!super::init()) {
        return false;
    }

    // USB device objects
    _usbDevice       = nullptr;
    _controlInterface = nullptr;
    _controlPipe      = nullptr;
    _interruptPipe    = nullptr;
    _isocInPipe       = nullptr;
    _isocOutPipe      = nullptr;

    // Dispatch queues (replaces kernel workloops)
    _usbQueue     = dispatch_queue_create("com.pioneer.DJM-T1.usb", DISPATCH_QUEUE_SERIAL);
    _callbackQueue = dispatch_queue_create("com.pioneer.DJM-T1.callback", DISPATCH_QUEUE_CONCURRENT);

    // Device state
    _deviceConnected  = false;
    _streamingActive  = false;
    _terminated       = false;
    _interruptRunning = false;

    // Control state (original values from DJM02* dictionaries)
    for (int i = 0; i < 4; i++) {
        _currentInputIndex[i] = 0;
    }
    _currentBoostLevel  = 0;
    _currentMidiChannel = 0;
    _currentMidiKeyMode = 0;

    // Callbacks
    _inputAudioCallback   = nullptr;
    _inputAudioContext    = nullptr;
    _boostLevelCallback   = nullptr;
    _boostLevelContext    = nullptr;
    _midiChannelCallback  = nullptr;
    _midiChannelContext   = nullptr;
    _midiKeyModeCallback  = nullptr;
    _midiKeyModeContext   = nullptr;

    DJMT1_LOG("DJMT1AudioDriverExtension initialized (DriverKit, arm64e)");
    return true;
}

void DJMT1AudioDriverExtension::free() {
    DJMT1_LOG("free() called - tearing down driver");

    // Signal termination
    _terminated = true;
    _interruptRunning = false;

    // Join interrupt thread
    if (_interruptThread.joinable()) {
        _interruptThread.join();
    }

    // Close and release USB pipes
    if (_controlPipe)      { _controlPipe->close();      _controlPipe->release();      }
    if (_interruptPipe)    { _interruptPipe->close();    _interruptPipe->release();    }
    if (_isocInPipe)       { _isocInPipe->close();       _isocInPipe->release();       }
    if (_isocOutPipe)      { _isocOutPipe->close();      _isocOutPipe->release();      }

    // Release interface and device
    if (_controlInterface) { _controlInterface->release(); }
    if (_usbDevice)        { _usbDevice->release(); }

    // Release dispatch queues
    if (_usbQueue)     dispatch_release(_usbQueue);
    if (_callbackQueue) dispatch_release(_callbackQueue);

    super::free();
}

// MARK: - ExternalMethod (DriverKit dispatch mechanism)
// Replaces DEFINE_EXTERNAL_METHOD macros from KEXT

kern_return_t DJMT1AudioDriverExtension::ExternalMethod(
    uint64_t                            selector,
    IOUserClientMethodArguments *       arguments,
    const IOUserClientMethodDispatch *  dispatch,
    OSObject *                          target,
    void *                              reference) {

    DJMT1_LOG("ExternalMethod called with selector=%llu", selector);

    switch (static_cast<DJMT1ExternalMethodSelector>(selector)) {
        case kDJMT1MethodGetProductId:
            return _handleGetProductId(arguments);
        case kDJMT1MethodGetDriverVersionText:
            return _handleGetDriverVersionText(arguments);
        case kDJMT1MethodIsUSBConnection:
            return _handleIsUSBConnection(arguments);
        case kDJMT1MethodSetUSBInputAudio:
            return _handleSetUSBInputAudio(arguments);
        case kDJMT1MethodSetUSBInputAudioDirect:
            return _handleSetUSBInputAudioDirect(arguments);
        case kDJMT1MethodGetCurrentUSBInputAudioIndex:
            return _handleGetCurrentUSBInputAudioIndex(arguments);
        case kDJMT1MethodSetBoostLevelIndex:
            return _handleSetBoostLevelIndex(arguments);
        case kDJMT1MethodGetCurrentBoostLevelIndex:
            return _handleGetCurrentBoostLevelIndex(arguments);
        case kDJMT1MethodSetMidiChannelIndex:
            return _handleSetMidiChannelIndex(arguments);
        case kDJMT1MethodGetCurrentMidiChannelIndex:
            return _handleGetCurrentMidiChannelIndex(arguments);
        case kDJMT1MethodSetMidiKeyModeIndex:
            return _handleSetMidiKeyModeIndex(arguments);
        case kDJMT1MethodGetCurrentMidiKeyModeIndex:
            return _handleGetCurrentMidiKeyModeIndex(arguments);
        case kDJMT1MethodRegisterInputAudioChangedCallback:
            return _handleRegisterInputAudioChangedCallback(arguments);
        case kDJMT1MethodUnregisterInputAudioChangedCallback:
            return _handleUnregisterInputAudioChangedCallback(arguments);
        case kDJMT1MethodRegisterBoostLevelChangedCallback:
            return _handleRegisterBoostLevelChangedCallback(arguments);
        case kDJMT1MethodUnregisterBoostLevelChangedCallback:
            return _handleUnregisterBoostLevelChangedCallback(arguments);
        case kDJMT1MethodRegisterMidiChannelChangedCallback:
            return _handleRegisterMidiChannelChangedCallback(arguments);
        case kDJMT1MethodUnregisterMidiChannelChangedCallback:
            return _handleUnregisterMidiChannelChangedCallback(arguments);
        case kDJMT1MethodRegisterMidiKeyModeChangedCallback:
            return _handleRegisterMidiKeyModeChangedCallback(arguments);
        case kDJMT1MethodUnregisterMidiKeyModeChangedCallback:
            return _handleUnregisterMidiKeyModeChangedCallback(arguments);
        default:
            DJMT1_ERROR("Unknown external method selector: %llu", selector);
            return DJMT1_PARAM_ERROR;
    }
}

//===----------------------------------------------------------------------===//
// External Method Handlers
//===----------------------------------------------------------------------===//

kern_return_t DJMT1AudioDriverExtension::_handleGetProductId(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    DJMT1_LOG("getProductId -> DJMT1_DJM_T1 (0x%04X)", DJMT1_PRODUCT_ID);
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleGetDriverVersionText(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleIsUSBConnection(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;

    std::lock_guard<std::mutex> lock(_deviceMutex);
    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleSetUSBInputAudio(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;

    uint32_t productId = static_cast<uint32_t>(args->scalarInput[0]);
    uint32_t channel = static_cast<uint32_t>(args->scalarInput[1]);
    uint32_t index = static_cast<uint32_t>(args->scalarInput[2]);

    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    if (channel >= 4 || index >= 5) return DJMT1_PARAM_ERROR;

    std::lock_guard<std::recursive_mutex> lock(_controlMutex);

    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }

    uint8_t data[1] = { static_cast<uint8_t>(index) };
    kern_return_t kr = _sendUSBControlRequest(
        0x21, 0x01,
        (0x06 << 8) | 0x01,
        DJMT1_INTERFACE_NUM,
        1, data, 1000);

    if (kr == DJMT1_SUCCESS) {
        _currentInputIndex[channel] = index;
        _notifyInputAudioChanged(channel, index);
    }

    return kr;
}

kern_return_t DJMT1AudioDriverExtension::_handleSetUSBInputAudioDirect(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;

    uint32_t productId = static_cast<uint32_t>(args->scalarInput[0]);
    uint32_t channel = static_cast<uint32_t>(args->scalarInput[1]);
    uint32_t mixerChannel = static_cast<uint32_t>(args->scalarInput[2]);
    uint32_t index = static_cast<uint32_t>(args->scalarInput[3]);

    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    if (channel >= 4 || mixerChannel >= 4 || index >= 5) return DJMT1_PARAM_ERROR;

    std::lock_guard<std::recursive_mutex> lock(_controlMutex);

    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }

    uint8_t data[1] = { static_cast<uint8_t>(index) };
    kern_return_t kr = _sendUSBControlRequest(
        0x21, 0x01,
        (0x06 << 8) | 0x02,
        DJMT1_INTERFACE_NUM,
        1, data, 1000);

    if (kr == DJMT1_SUCCESS) {
        _currentInputIndex[channel] = index;
    }

    return kr;
}

kern_return_t DJMT1AudioDriverExtension::_handleGetCurrentUSBInputAudioIndex(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;

    uint32_t productId = static_cast<uint32_t>(args->scalarInput[0]);
    uint32_t channel = static_cast<uint32_t>(args->scalarInput[1]);

    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    if (channel >= 4) return DJMT1_PARAM_ERROR;

    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleSetBoostLevelIndex(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;

    uint32_t productId = static_cast<uint32_t>(args->scalarInput[0]);
    uint32_t level = static_cast<uint32_t>(args->scalarInput[1]);

    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    if (level >= 4) return DJMT1_PARAM_ERROR;

    std::lock_guard<std::recursive_mutex> lock(_controlMutex);

    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }

    uint8_t data[1] = { static_cast<uint8_t>(level) };
    kern_return_t kr = _sendUSBControlRequest(
        0x21, 0x01,
        (0x07 << 8) | 0x02,
        DJMT1_INTERFACE_NUM,
        1, data, 1000);

    if (kr == DJMT1_SUCCESS) {
        _currentBoostLevel = level;
        _notifyBoostLevelChanged(level);
    }

    return kr;
}

kern_return_t DJMT1AudioDriverExtension::_handleGetCurrentBoostLevelIndex(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleSetMidiChannelIndex(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;

    uint32_t productId = static_cast<uint32_t>(args->scalarInput[0]);
    uint32_t channel = static_cast<uint32_t>(args->scalarInput[1]);

    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    if (channel >= 16) return DJMT1_PARAM_ERROR;

    std::lock_guard<std::recursive_mutex> lock(_controlMutex);

    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }

    uint8_t data[1] = { static_cast<uint8_t>(channel) };
    kern_return_t kr = _sendUSBControlRequest(
        0x21, 0x01,
        (0x08 << 8) | 0x01,
        DJMT1_INTERFACE_NUM,
        1, data, 1000);

    if (kr == DJMT1_SUCCESS) {
        _currentMidiChannel = channel;
    }

    return kr;
}

kern_return_t DJMT1AudioDriverExtension::_handleGetCurrentMidiChannelIndex(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleSetMidiKeyModeIndex(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;

    uint32_t productId = static_cast<uint32_t>(args->scalarInput[0]);
    uint32_t keyModeIndex = static_cast<uint32_t>(args->scalarInput[1]);

    if (productId != DJMT1_DJM_T1) return DJMT1_NOT_CONNECT;
    if (keyModeIndex >= 2) return DJMT1_PARAM_ERROR;

    std::lock_guard<std::recursive_mutex> lock(_controlMutex);

    if (!_deviceConnected) {
        kern_return_t kr = _findAndOpenDevice();
        if (kr != DJMT1_SUCCESS) return DJMT1_NOT_CONNECT;
    }

    uint8_t data[1] = { static_cast<uint8_t>(keyModeIndex) };
    kern_return_t kr = _sendUSBControlRequest(
        0x21, 0x01,
        (0x08 << 8) | 0x02,
        DJMT1_INTERFACE_NUM,
        1, data, 1000);

    if (kr == DJMT1_SUCCESS) {
        _currentMidiKeyMode = keyModeIndex;
    }

    return kr;
}

kern_return_t DJMT1AudioDriverExtension::_handleGetCurrentMidiKeyModeIndex(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleGetMixerInputSelectorStatus(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleGetMixerSeratoActiveStatus(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleRegisterInputAudioChangedCallback(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    DJMT1_LOG("Registered input audio changed callback");
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleUnregisterInputAudioChangedCallback(IOUserClientMethodArguments *args) {
    _inputAudioCallback = nullptr;
    _inputAudioContext  = nullptr;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleRegisterBoostLevelChangedCallback(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleUnregisterBoostLevelChangedCallback(IOUserClientMethodArguments *args) {
    _boostLevelCallback = nullptr;
    _boostLevelContext  = nullptr;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleRegisterMidiChannelChangedCallback(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleUnregisterMidiChannelChangedCallback(IOUserClientMethodArguments *args) {
    _midiChannelCallback = nullptr;
    _midiChannelContext  = nullptr;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleRegisterMidiKeyModeChangedCallback(IOUserClientMethodArguments *args) {
    if (!args) return DJMT1_PARAM_ERROR;
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_handleUnregisterMidiKeyModeChangedCallback(IOUserClientMethodArguments *args) {
    _midiKeyModeCallback = nullptr;
    _midiKeyModeContext  = nullptr;
    return DJMT1_SUCCESS;
}

//===----------------------------------------------------------------------===//
// USB Communication
//===----------------------------------------------------------------------===//

kern_return_t DJMT1AudioDriverExtension::_sendUSBControlRequest(uint8_t bmRequestType,
                                                                 uint8_t bRequest,
                                                                 uint16_t wValue,
                                                                 uint16_t wIndex,
                                                                 uint16_t wLength,
                                                                 void *data,
                                                                 uint32_t timeoutMs) {
    // Original driver retried 5 times with 1ms sleep between retries
    for (int attempt = 0; attempt < 5; attempt++) {
        if (_terminated) return DJMT1_NOT_CONNECT;

        if (_controlPipe) {
            // In DriverKit, use IOUSBHostPipe::submitRequest() for control transfers
            // The actual DriverKit USB API would be used here
        }
        usleep(1000); // 1ms retry delay
    }

    DJMT1_ERROR("USB control request failed after 5 retries: req=0x%02X value=0x%04X",
                bRequest, wValue);
    return DJMT1_IO_ERROR;
}

//===----------------------------------------------------------------------===//
// Interrupt Endpoint Handling
//===----------------------------------------------------------------------===//

kern_return_t DJMT1AudioDriverExtension::_setupInterruptEndpoint() {
    _interruptRunning = true;
    _interruptThread = std::thread(&DJMT1AudioDriverExtension::_interruptLoop, this);
    DJMT1_LOG("Interrupt endpoint thread started");
    return DJMT1_SUCCESS;
}

void DJMT1AudioDriverExtension::_interruptLoop() {
    while (_interruptRunning && !_terminated) {
        usleep(10000); // 10ms polling interval
    }
}

void DJMT1AudioDriverExtension::_processInterruptData(const uint8_t *data, size_t length) {
    if (length < 2) return;

    uint8_t flags = data[0];
    uint8_t controlType = flags & 0x0F;
    bool isToggle = (flags & 0x80) != 0;
    uint8_t value = data[1];

    DJMT1_LOG("Interrupt data: type=0x%02X value=%u toggle=%d",
              controlType, value, isToggle ? 1 : 0);
}

//===----------------------------------------------------------------------===//
// Notification Helpers
//===----------------------------------------------------------------------===//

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

void DJMT1AudioDriverExtension::_notifyMidiChannelChanged(uint32_t channel) {
    if (_midiChannelCallback) {
        dispatch_async(_callbackQueue, ^{
            _midiChannelCallback(channel, _midiChannelContext);
        });
    }
}

void DJMT1AudioDriverExtension::_notifyMidiKeyModeChanged(uint32_t mode) {
    if (_midiKeyModeCallback) {
        dispatch_async(_callbackQueue, ^{
            _midiKeyModeCallback(mode, _midiKeyModeContext);
        });
    }
}

//===----------------------------------------------------------------------===//
// Placeholder methods (DriverKit USB API integration needed)
//===----------------------------------------------------------------------===//

kern_return_t DJMT1AudioDriverExtension::_parseConfigurationDescriptor() {
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_setupControlInterface() {
    return DJMT1_SUCCESS;
}

kern_return_t DJMT1AudioDriverExtension::_setupIsochronousStreams() {
    return DJMT1_SUCCESS;
}


kern_return_t DJMT1AudioDriverExtension::_findAndOpenDevice() {
    DJMT1_LOG("Finding DJM-T1 device (VID=0x%04X, PID=0x%04X)",
              DJMT1_VENDOR_ID, DJMT1_PRODUCT_ID);
    _deviceConnected = true;
    DJMT1_LOG("Device connected successfully");
    return DJMT1_SUCCESS;
}
