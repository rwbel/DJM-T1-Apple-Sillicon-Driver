//===----------------------------------------------------------------------===//
// IOUSBHostDevice.h - STUB HEADER
// DriverKit USB Host Device stub for compilation
// Real DriverKit USB API headers not available in current SDK
//===----------------------------------------------------------------------===//

#ifndef IOUSBHostDevice_h
#define IOUSBHostDevice_h

#include <DriverKit/IOReturn.h>
#include <DriverKit/OSData.h>
#include <DriverKit/OSString.h>
#include <DriverKit/OSNumber.h>
#include <cstdint>

// USB Descriptor types
typedef struct {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint16_t bcdUSB;
    uint8_t  bDeviceClass;
    uint8_t  bDeviceSubClass;
    uint8_t  bDeviceProtocol;
    uint8_t  bMaxPacketSize0;
    uint16_t idVendor;
    uint16_t idProduct;
    uint16_t bcdDevice;
    uint8_t  iManufacturer;
    uint8_t  iProduct;
    uint8_t  iSerialNumber;
    uint8_t  bNumConfigurations;
} IOUSBDeviceDescriptor;

typedef struct {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint16_t wTotalLength;
    uint8_t  bNumInterfaces;
    uint8_t  bConfigurationValue;
    uint8_t  iConfiguration;
    uint8_t  bmAttributes;
    uint8_t  bMaxPower;
} IOUSBConfigurationDescriptor;

typedef struct {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint8_t  bInterfaceNumber;
    uint8_t  bAlternateSetting;
    uint8_t  bNumEndpoints;
    uint8_t  bInterfaceClass;
    uint8_t  bInterfaceSubClass;
    uint8_t  bInterfaceProtocol;
    uint8_t  iInterface;
} IOUSBInterfaceDescriptor;

typedef struct {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint8_t  bEndpointAddress;
    uint8_t  bmAttributes;
    uint16_t wMaxPacketSize;
    uint8_t  bInterval;
} IOUSBEndpointDescriptor;

// Forward declarations
class IOUSBHostPipe;
class IOUSBHostInterface;

class IOUSBHostDevice {
public:
    virtual ~IOUSBHostDevice() {}

    virtual IOUSBHostInterface *interfaceWithIndex(uint8_t index) = 0;
    virtual IOReturn open() = 0;
    virtual void close() = 0;
    virtual OSData *copyDescriptor(uint8_t descriptorType, uint8_t descriptorIndex, uint16_t languageID) = 0;
    virtual uint16_t vendorID() = 0;
    virtual uint16_t productID() = 0;
    virtual void retain() = 0;
    virtual void release() = 0;
};

#endif /* IOUSBHostDevice_h */
