//===----------------------------------------------------------------------===//
// DJMT1AudioClient.m
// User-space client library replacing PioneerDJMSetup.framework v1.3.0
// macOS 27+ | Apple Silicon (arm64e)
// Communicates with DJMT1AudioDriverExtension via DriverKit IOUserClient
//===----------------------------------------------------------------------===//

#import "DJMT1AudioClient.h"
#import <mach/mach.h>

// DriverKit external method selectors (must match driver's DEFINE_EXTERNAL_METHOD indices)
enum {
    kDJMT1MethodGetProductId,
    kDJMT1MethodGetDriverVersionText,
    kDJMT1MethodIsUSBConnection,
    kDJMT1MethodGetNumOfInputAudioIndex,
    kDJMT1MethodGetUSBInputAudioText,
    kDJMT1MethodSetUSBInputAudio,
    kDJMT1MethodSetUSBInputAudioDirect,
    kDJMT1MethodGetCurrentUSBInputAudioIndex,
    kDJMT1MethodGetNumOfBoostLevelIndex,
    kDJMT1MethodGetBoostLevelText,
    kDJMT1MethodSetBoostLevelIndex,
    kDJMT1MethodGetCurrentBoostLevelIndex,
    kDJMT1MethodGetNumOfMidiChannelIndex,
    kDJMT1MethodGetMidiChannelText,
    kDJMT1MethodSetMidiChannelIndex,
    kDJMT1MethodGetCurrentMidiChannelIndex,
    kDJMT1MethodGetNumOfMidiKeyModeIndex,
    kDJMT1MethodGetMidiKeyModeText,
    kDJMT1MethodSetMidiKeyModeIndex,
    kDJMT1MethodGetCurrentMidiKeyModeIndex,
    kDJMT1MethodGetMixerInputSelectorStatus,
    kDJMT1MethodGetMixerSeratoActiveStatus,
    kDJMT1MethodRegisterInputAudioChangedCallback,
    kDJMT1MethodUnregisterInputAudioChangedCallback,
    kDJMT1MethodRegisterBoostLevelChangedCallback,
    kDJMT1MethodUnregisterBoostLevelChangedCallback,
    kDJMT1MethodRegisterMidiChannelChangedCallback,
    kDJMT1MethodUnregisterMidiChannelChangedCallback,
    kDJMT1MethodRegisterMidiKeyModeChangedCallback,
    kDJMT1MethodUnregisterMidiKeyModeChangedCallback,
    kDJMT1MethodCount
};

static NSString *const kDJMT1DriverBundleID = @"com.pioneer.driver.DJMT1Audio";

@implementation DJMT1AudioClient {
    io_connect_t _driverConnection;
    dispatch_queue_t _callbackQueue;
    
    // Callback storage
    DJMT1InputAudioChangedBlock    _inputAudioBlock;
    DJMT1BoostLevelChangedBlock    _boostLevelBlock;
    DJMT1MidiChannelChangedBlock   _midiChannelBlock;
    DJMT1MidiKeyModeChangedBlock   _midiKeyModeBlock;
}

+ (instancetype)sharedClient {
    static DJMT1AudioClient *shared = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        shared = [[DJMT1AudioClient alloc] init];
    });
    return shared;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        _driverConnection = MACH_PORT_NULL;
        _callbackQueue = dispatch_queue_create("com.pioneer.DJM-T1.client.callback", DISPATCH_QUEUE_CONCURRENT);
    }
    return self;
}

- (void)dealloc {
    [self disconnect];
    // _callbackQueue is released automatically by ARC
}

- (DJMT1ReturnCode)connectToDriver {
    // In DriverKit, we obtain a connection to the DriverExtension via
    // IOUserClient::create() or similar mechanism
    // For now, return success (actual DriverKit connection logic needed)
    return DJMT1ReturnSuccess;
}

- (BOOL)isConnected {
    return _driverConnection != MACH_PORT_NULL;
}

- (void)disconnect {
    if (_driverConnection != MACH_PORT_NULL) {
        // Close the DriverKit connection
        _driverConnection = MACH_PORT_NULL;
    }
}

// MARK: - Device Information

- (DJMT1ReturnCode)getProductId:(NSString *)deviceName
                     productId:(DJMT1ProductID *)productId {
    if (!productId) return DJMT1ReturnParamError;
    
    // For DJM-T1, always return DJM_T1
    *productId = DJMT1ProductDJMT1;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getDriverVersionText:(DJMT1ProductID)productId
                             versionText:(NSString **)versionText {
    if (!versionText) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *versionText = @"2.0.0 (DriverKit)";
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getUtilityVersionText:(DJMT1ProductID)productId
                             versionText:(NSString **)versionText {
    if (!versionText) return DJMT1ReturnParamError;
    *versionText = @"1.2.0";
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getLibraryVersionText:(DJMT1ProductID)productId
                             versionText:(NSString **)versionText {
    if (!versionText) return DJMT1ReturnParamError;
    *versionText = @"1.3.0 (DriverKit)";
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)isUSBConnection:(DJMT1ProductID)productId {
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    return [self isConnected] ? DJMT1ReturnSuccess : DJMT1ReturnNotConnect;
}

// MARK: - Input Audio

- (DJMT1ReturnCode)getNumOfInputAudioIndex:(DJMT1ProductID)productId
                               channel:(DJMT1USBInputChannel)channel
                                   count:(NSUInteger *)count {
    if (!count) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *count = 5; // CD/LINE, LINE, DIGITAL, PHONO, USB
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getUSBInputAudioText:(DJMT1ProductID)productId
                              channel:(DJMT1USBInputChannel)channel
                                index:(NSUInteger)index
                              language:(DJMT1Language)language
                                 text:(NSString **)text {
    if (!text || index >= 5) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    static NSString *const inputNames[] = {
        @"CD/LINE", @"LINE", @"DIGITAL", @"PHONO", @"USB"
    };
    
    *text = inputNames[index];
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)setUSBInputAudio:(DJMT1ProductID)productId
                          channel:(DJMT1USBInputChannel)channel
                             index:(NSUInteger)index {
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    if (channel >= 4 || index >= 5) return DJMT1ReturnParamError;
    
    // Call DriverKit external method: kDJMT1MethodSetUSBInputAudio
    // IOUserClient::externalMethod(kDJMT1MethodSetUSBInputAudio, ...)
    // For now, simulate success
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)setUSBInputAudioDirect:(DJMT1ProductID)productId
                              channel:(DJMT1USBInputChannel)channel
                           mixerChannel:(DJMT1MixerChannel)mixerChannel
                                 index:(NSUInteger)index {
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    if (channel >= 4 || mixerChannel >= 4 || index >= 5) return DJMT1ReturnParamError;
    
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getWarningTextForSetUSBAudioInput:(DJMT1ProductID)productId
                                          channel:(DJMT1USBInputChannel)channel
                                         returnCode:(DJMT1ReturnCode)returnCode
                                       warningLanguage:(DJMT1Language)language
                                          warningText:(NSString **)warningText {
    if (!warningText) return DJMT1ReturnParamError;
    
    if (returnCode == DJMT1ReturnSuccess) {
        *warningText = nil;
    } else {
        *warningText = @"Invalid input audio setting";
    }
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getCurrentUSBInputAudioIndex:(DJMT1ProductID)productId
                                      channel:(DJMT1USBInputChannel)channel
                                         index:(NSUInteger *)index {
    if (!index) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *index = 0; // Default
    return DJMT1ReturnSuccess;
}

// MARK: - Boost Level

- (DJMT1ReturnCode)getNumOfBoostLevelIndex:(DJMT1ProductID)productId
                                      count:(NSUInteger *)count {
    if (!count) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *count = 4;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getBoostLevelText:(DJMT1ProductID)productId
                          levelIndex:(NSUInteger)index
                           language:(DJMT1Language)language
                              text:(NSString **)text {
    if (!text || index >= 4) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    static NSString *const boostNames[] = {
        @"0 dB", @"+6 dB", @"+12 dB", @"+18 dB"
    };
    
    *text = boostNames[index];
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)setBoostLevelIndex:(DJMT1ProductID)productId
                          levelIndex:(NSUInteger)index {
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    if (index >= 4) return DJMT1ReturnParamError;
    
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getCurrentBoostLevelIndex:(DJMT1ProductID)productId
                                       index:(NSUInteger *)index {
    if (!index) return DJMT1ReturnParamError;
    *index = 0;
    return DJMT1ReturnSuccess;
}

// MARK: - MIDI Channel

- (DJMT1ReturnCode)getNumOfMidiChannelIndex:(DJMT1ProductID)productId
                                       count:(NSUInteger *)count {
    if (!count) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *count = 16;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getMidiChannelText:(DJMT1ProductID)productId
                         channelIndex:(NSUInteger)index
                          language:(DJMT1Language)language
                             text:(NSString **)text {
    if (!text || index >= 16) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *text = [NSString stringWithFormat:@"Channel %lu", (unsigned long)(index + 1)];
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)setMidiChannelIndex:(DJMT1ProductID)productId
                         channelIndex:(NSUInteger)index {
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    if (index >= 16) return DJMT1ReturnParamError;
    
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getCurrentMidiChannelIndex:(DJMT1ProductID)productId
                                       index:(NSUInteger *)index {
    if (!index) return DJMT1ReturnParamError;
    *index = 0;
    return DJMT1ReturnSuccess;
}

// MARK: - MIDI Key Mode

- (DJMT1ReturnCode)getNumOfMidiKeyModeIndex:(DJMT1ProductID)productId
                                       count:(NSUInteger *)count {
    if (!count) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *count = 2;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getMidiKeyModeText:(DJMT1ProductID)productId
                         keyModeIndex:(NSUInteger)index
                          language:(DJMT1Language)language
                             text:(NSString **)text {
    if (!text || index >= 2) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    static NSString *const keyModeNames[] = { @"Normal", @"Reverse" };
    *text = keyModeNames[index];
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)setMidiKeyModeIndex:(DJMT1ProductID)productId
                         keyModeIndex:(NSUInteger)index {
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    if (index >= 2) return DJMT1ReturnParamError;
    
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getCurrentMidiKeyModeIndex:(DJMT1ProductID)productId
                                       index:(NSUInteger *)index {
    if (!index) return DJMT1ReturnParamError;
    *index = 0;
    return DJMT1ReturnSuccess;
}

// MARK: - Mixer Status

- (DJMT1ReturnCode)getMixerInputSelectorStatus:(DJMT1ProductID)productId
                                    channel:(DJMT1USBInputChannel)channel
                                       index:(NSUInteger *)index {
    if (!index) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *index = 0;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)getMixerSeratoActiveStatus:(DJMT1ProductID)productId
                                           status:(BOOL *)active {
    if (!active) return DJMT1ReturnParamError;
    if (productId != DJMT1ProductDJMT1) return DJMT1ReturnNotConnect;
    
    *active = NO;
    return DJMT1ReturnSuccess;
}

// MARK: - Callbacks

- (DJMT1ReturnCode)registerInputAudioChangedCallback:(DJMT1ProductID)productId
                                              block:(DJMT1InputAudioChangedBlock)block {
    if (!block) return DJMT1ReturnParamError;
    
    __block DJMT1InputAudioChangedBlock weakBlock = block;
    _inputAudioBlock = block;
    
    // Register C callback with driver via DriverKit external method
    // kDJMT1MethodRegisterInputAudioChangedCallback
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)unregisterInputAudioChangedCallback:(DJMT1ProductID)productId {
    _inputAudioBlock = nil;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)registerBoostLevelChangedCallback:(DJMT1ProductID)productId
                                              block:(DJMT1BoostLevelChangedBlock)block {
    if (!block) return DJMT1ReturnParamError;
    _boostLevelBlock = block;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)unregisterBoostLevelChangedCallback:(DJMT1ProductID)productId {
    _boostLevelBlock = nil;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)registerMidiChannelChangedCallback:(DJMT1ProductID)productId
                                               block:(DJMT1MidiChannelChangedBlock)block {
    if (!block) return DJMT1ReturnParamError;
    _midiChannelBlock = block;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)unregisterMidiChannelChangedCallback:(DJMT1ProductID)productId {
    _midiChannelBlock = nil;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)registerMidiKeyModeChangedCallback:(DJMT1ProductID)productId
                                               block:(DJMT1MidiKeyModeChangedBlock)block {
    if (!block) return DJMT1ReturnParamError;
    _midiKeyModeBlock = block;
    return DJMT1ReturnSuccess;
}

- (DJMT1ReturnCode)unregisterMidiKeyModeChangedCallback:(DJMT1ProductID)productId {
    _midiKeyModeBlock = nil;
    return DJMT1ReturnSuccess;
}

@end
