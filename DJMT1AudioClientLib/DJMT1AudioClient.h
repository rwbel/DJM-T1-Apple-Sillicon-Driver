//===----------------------------------------------------------------------===//
// DJMT1AudioClient.h
// User-space client library replacing PioneerDJMSetup.framework v1.3.0
// macOS 27+ | Apple Silicon (arm64e)
// Compatible API with original PDJ_* functions
//===----------------------------------------------------------------------===//

#import <Foundation/Foundation.h>

// DriverKit types are forward-declared; the actual DriverKit framework
// is linked at runtime by the consumer of this library.
@class IOUserClient;

NS_ASSUME_NONNULL_BEGIN

// MARK: - Return Codes (compatible with PDJ_RETURN_CODE_t)
typedef NS_ENUM(NSUInteger, DJMT1ReturnCode) {
    DJMT1ReturnSuccess                     = 100,
    DJMT1ReturnNotSelectUSB                = 101,
    DJMT1ReturnParamError                  = 102,
    DJMT1ReturnConnect                     = 103,
    DJMT1ReturnNotConnect                  = 104,
    DJMT1ReturnDriverVersionMismatch       = 105,
    DJMT1ReturnDeviceBusy                  = 106,
    DJMT1ReturnIOError                     = 107,
    DJMT1ReturnDeviceNotFound              = 108,
    DJMT1ReturnUnsupportedFormat           = 109
};

// MARK: - Product IDs (compatible with PDJ_PRODUCT_ID_t)
typedef NS_ENUM(NSUInteger, DJMT1ProductID) {
    DJMT1ProductDJM900Nexus = 0,
    DJMT1ProductDJMT1       = 1,
    DJMT1ProductDJM900SRT   = 2
};

// MARK: - USB Input Channels (compatible with PDJ_USB_INPUT_CHANNEL_t)
typedef NS_ENUM(NSUInteger, DJMT1USBInputChannel) {
    DJMT1InputChannel1_2 = 0,
    DJMT1InputChannel3_4 = 1,
    DJMT1InputChannel5_6 = 2,
    DJMT1InputChannel7_8 = 3
};

// MARK: - Mixer Channels (compatible with PDJ_MIXER_CHANNEL_t)
typedef NS_ENUM(NSUInteger, DJMT1MixerChannel) {
    DJMT1Mixer1 = 0,
    DJMT1Mixer2 = 1,
    DJMT1Mixer3 = 2,
    DJMT1Mixer4 = 3
};

// MARK: - Input Selectors (compatible with PDJ_USB_INPUT_SELECTOR_t)
typedef NS_ENUM(NSUInteger, DJMT1InputSelector) {
    DJMT1InputSelectorCDLine = 0,
    DJMT1InputSelectorLine   = 1,
    DJMT1InputSelectorDigital = 2,
    DJMT1InputSelectorPhono  = 3,
    DJMT1InputSelectorUSB    = 4
};

// MARK: - Languages (compatible with PDJ_LANGUAGE_t)
typedef NS_ENUM(NSUInteger, DJMT1Language) {
    DJMT1LanguageEnglish             = 0,
    DJMT1LanguageJapanese            = 1,
    DJMT1LanguageFrench              = 2,
    DJMT1LanguageGerman              = 3,
    DJMT1LanguageItalian             = 4,
    DJMT1LanguageDutch               = 5,
    DJMT1LanguageSpanish             = 6,
    DJMT1LanguageRussian             = 7,
    DJMT1LanguagePortuguese          = 8,
    DJMT1LanguageChineseSimplified   = 9,
    DJMT1LanguageChineseTraditional  = 10,
    DJMT1LanguageKorean              = 11
};

// MARK: - Callback Blocks
typedef void (^DJMT1InputAudioChangedBlock)(NSUInteger channel, NSUInteger index);
typedef void (^DJMT1BoostLevelChangedBlock)(NSUInteger level);
typedef void (^DJMT1MidiChannelChangedBlock)(NSUInteger channel);
typedef void (^DJMT1MidiKeyModeChangedBlock)(NSUInteger mode);

// MARK: - DJMT1AudioClient
// Replaces PioneerDJMSetup.framework PDJ_* API
@interface DJMT1AudioClient : NSObject

// Shared instance
+ (instancetype)sharedClient;

// MARK: - Connection
- (DJMT1ReturnCode)connectToDriver;
- (BOOL)isConnected;
- (void)disconnect;

// MARK: - Device Information
- (DJMT1ReturnCode)getProductId:(NSString *)deviceName
                     productId:(DJMT1ProductID *)productId;

- (DJMT1ReturnCode)getDriverVersionText:(DJMT1ProductID)productId
                             versionText:(NSString **)versionText;

- (DJMT1ReturnCode)getUtilityVersionText:(DJMT1ProductID)productId
                             versionText:(NSString **)versionText;

- (DJMT1ReturnCode)getLibraryVersionText:(DJMT1ProductID)productId
                             versionText:(NSString **)versionText;

- (DJMT1ReturnCode)isUSBConnection:(DJMT1ProductID)productId;

// MARK: - Input Audio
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

- (DJMT1ReturnCode)getWarningTextForSetUSBAudioInput:(DJMT1ProductID)productId
                                          channel:(DJMT1USBInputChannel)channel
                                         returnCode:(DJMT1ReturnCode)returnCode
                                       warningLanguage:(DJMT1Language)language
                                          warningText:(NSString **)warningText;

- (DJMT1ReturnCode)getCurrentUSBInputAudioIndex:(DJMT1ProductID)productId
                                      channel:(DJMT1USBInputChannel)channel
                                         index:(NSUInteger *)index;

// MARK: - Boost Level
- (DJMT1ReturnCode)getNumOfBoostLevelIndex:(DJMT1ProductID)productId
                                      count:(NSUInteger *)count;

- (DJMT1ReturnCode)getBoostLevelText:(DJMT1ProductID)productId
                          levelIndex:(NSUInteger)index
                           language:(DJMT1Language)language
                              text:(NSString **)text;

- (DJMT1ReturnCode)setBoostLevelIndex:(DJMT1ProductID)productId
                          levelIndex:(NSUInteger)index;

- (DJMT1ReturnCode)getCurrentBoostLevelIndex:(DJMT1ProductID)productId
                                       index:(NSUInteger *)index;

// MARK: - MIDI Channel
- (DJMT1ReturnCode)getNumOfMidiChannelIndex:(DJMT1ProductID)productId
                                       count:(NSUInteger *)count;

- (DJMT1ReturnCode)getMidiChannelText:(DJMT1ProductID)productId
                         channelIndex:(NSUInteger)index
                          language:(DJMT1Language)language
                             text:(NSString **)text;

- (DJMT1ReturnCode)setMidiChannelIndex:(DJMT1ProductID)productId
                         channelIndex:(NSUInteger)index;

- (DJMT1ReturnCode)getCurrentMidiChannelIndex:(DJMT1ProductID)productId
                                       index:(NSUInteger *)index;

// MARK: - MIDI Key Mode
- (DJMT1ReturnCode)getNumOfMidiKeyModeIndex:(DJMT1ProductID)productId
                                       count:(NSUInteger *)count;

- (DJMT1ReturnCode)getMidiKeyModeText:(DJMT1ProductID)productId
                         keyModeIndex:(NSUInteger)index
                          language:(DJMT1Language)language
                             text:(NSString **)text;

- (DJMT1ReturnCode)setMidiKeyModeIndex:(DJMT1ProductID)productId
                         keyModeIndex:(NSUInteger)index;

- (DJMT1ReturnCode)getCurrentMidiKeyModeIndex:(DJMT1ProductID)productId
                                       index:(NSUInteger *)index;

// MARK: - Mixer Status
- (DJMT1ReturnCode)getMixerInputSelectorStatus:(DJMT1ProductID)productId
                                    channel:(DJMT1USBInputChannel)channel
                                       index:(NSUInteger *)index;

- (DJMT1ReturnCode)getMixerSeratoActiveStatus:(DJMT1ProductID)productId
                                           status:(BOOL *)active;

// MARK: - Callbacks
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
