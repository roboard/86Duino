#ifndef __DMP_SWS_PTP_H
#define __DMP_SWS_PTP_H

#include <stddef.h>
#include <stdint.h>

enum PtpMsgType {
    PTP_SYNC      = 0,
    PTP_DELAY_REQ = 1,
};

enum PtpTimestamping {
    PTP_TIMESTAMP_AUTO     = 0,
    PTP_TIMESTAMP_HARDWARE = 1,
    PTP_TIMESTAMP_SOFTWARE = 2,
};

struct PtpTimestamp {
    uint64_t sec;
    uint32_t ns;
};

class PtpInterface
{
public:
    virtual ~PtpInterface() = default;

    virtual bool begin() = 0;
    virtual void end() = 0;
    virtual bool isEnabled() = 0;
    virtual bool isLinkUp() = 0;
    virtual bool isHardware() const = 0;

    virtual bool getTime(PtpTimestamp *t) = 0;
    virtual bool setTime(const PtpTimestamp &t) = 0;
    virtual bool stepTime(int64_t deltaNs) = 0;
    virtual bool setFreqOffset(int32_t ppb) = 0;
    virtual int32_t getMaxFreqOffset() const = 0;

    virtual bool getTxTimestamp(PtpMsgType type, PtpTimestamp *t) = 0;
    virtual bool getRxTimestamp(const uint8_t *msg, size_t size, PtpTimestamp *t) = 0;

protected:
    static const uint8_t *parseEventMessage(const uint8_t *frame, size_t size) {
        if (size < 14 + 20 + 8 + 34 || frame[12] != 0x08 || frame[13] != 0x00)
            return NULL;
        const uint8_t *ip = frame + 14;
        size_t ihl = (ip[0] & 0x0F) * 4;
        if ((ip[0] >> 4) != 4 || ip[9] != 17 || ((ip[6] & 0x1F) | ip[7]) || size < 14 + ihl + 8 + 34)
            return NULL;
        const uint8_t *udp = ip + ihl;
        const uint8_t *msg = udp + 8;
        if (udp[2] != 0x01 || udp[3] != 0x3F || (msg[0] & 0x0F) > 1)
            return NULL;
        return msg;
    }
};

#endif
