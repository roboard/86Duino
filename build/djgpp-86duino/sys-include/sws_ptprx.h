#ifndef __DMP_SWS_PTPRX_H
#define __DMP_SWS_PTPRX_H

#include "sws_ptp.h"

class PtpRxRing
{
public:
    PtpRxRing();

    void clear();
    bool add(const uint8_t *msg, const PtpTimestamp &t);
    bool get(const uint8_t *msg, size_t size, PtpTimestamp *t);
    void drop(uint8_t type, int64_t windowNs);

private:
    struct Entry {
        bool valid;
        uint8_t header[34];
        PtpTimestamp t;
    };

    Entry _entries[2][16];
    int _next[2];
};

#endif
