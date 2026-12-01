//===----------------------------------------------------------------------===//
// IOUSBHostController.h - STUB HEADER
//===----------------------------------------------------------------------===//

#ifndef IOUSBHostController_h
#define IOUSBHostController_h

#include "IOUSBHostDevice.h"
#include <DriverKit/IOReturn.h>
#include <cstdint>

class IOUSBHostController {
public:
    virtual ~IOUSBHostController() {}

    virtual IOUSBHostDevice *deviceWithVendorID(uint16_t vendorID,
                                                 uint16_t productID) = 0;
    virtual void retain() = 0;
    virtual void release() = 0;
};

#endif /* IOUSBHostController_h */
