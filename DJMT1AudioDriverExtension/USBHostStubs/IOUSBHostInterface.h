//===----------------------------------------------------------------------===//
// IOUSBHostInterface.h - STUB HEADER
//===----------------------------------------------------------------------===//

#ifndef IOUSBHostInterface_h
#define IOUSBHostInterface_h

#include "IOUSBHostDevice.h"
#include "IOUSBHostPipe.h"
#include <DriverKit/IOReturn.h>
#include <cstdint>

class IOUSBHostInterface {
public:
    virtual ~IOUSBHostInterface() {}

    virtual IOUSBHostPipe *pipeWithIndex(uint8_t index) = 0;
    virtual uint8_t interfaceNumber() = 0;
    virtual uint8_t alternateSetting() = 0;
    virtual IOReturn open() = 0;
    virtual void close() = 0;
    virtual void retain() = 0;
    virtual void release() = 0;
};

#endif /* IOUSBHostInterface_h */
