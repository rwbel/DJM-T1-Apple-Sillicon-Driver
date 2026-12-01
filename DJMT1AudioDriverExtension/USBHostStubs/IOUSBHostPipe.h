//===----------------------------------------------------------------------===//
// IOUSBHostPipe.h - STUB HEADER
//===----------------------------------------------------------------------===//

#ifndef IOUSBHostPipe_h
#define IOUSBHostPipe_h

#include <DriverKit/IOReturn.h>
#include <cstdint>

class IOUSBHostPipe {
public:
    virtual ~IOUSBHostPipe() {}

    virtual IOReturn open() = 0;
    virtual void close() = 0;
    virtual IOReturn submitRequest(void *request, uint32_t timeoutMs) = 0;
    virtual void retain() = 0;
    virtual void release() = 0;
};

// USB Transfer types
enum {
    kIOUSBHostPipeTypeControl    = 0,
    kIOUSBHostPipeTypeIsochronous = 1,
    kIOUSBHostPipeTypeBulk       = 2,
    kIOUSBHostPipeTypeInterrupt  = 3
};

#endif /* IOUSBHostPipe_h */
