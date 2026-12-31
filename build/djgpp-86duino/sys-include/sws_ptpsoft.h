#ifndef __DMP_SWS_PTPSOFT_H
#define __DMP_SWS_PTPSOFT_H

#include "sws_ptp.h"
#include "sws_ptprx.h"

class PtpSoftware : public PtpInterface
{
public:
    PtpSoftware();
    ~PtpSoftware();

    bool begin() override;
    void end() override;
    bool isEnabled() override;
    bool isLinkUp() override;
    bool isHardware() const override;

    bool getTime(PtpTimestamp *t) override;
    bool setTime(const PtpTimestamp &t) override;
    bool stepTime(int64_t deltaNs) override;
    bool setFreqOffset(int32_t ppb) override;
    int32_t getMaxFreqOffset() const override;

    bool getTxTimestamp(PtpMsgType type, PtpTimestamp *t) override;
    bool getRxTimestamp(const uint8_t *msg, size_t size, PtpTimestamp *t) override;

    void onFrameReceived(const uint8_t *frame, size_t size);
    void onFrameSent(const uint8_t *frame, size_t size);

private:
    int64_t readNs(uint64_t tsc);
    void rebase();
    void reset();

    bool _enabled;
    uint64_t _nominal;
    uint64_t _mult;
    uint64_t _baseTsc;
    int64_t _baseNs;
    PtpRxRing _rx;
    PtpTimestamp _tx[2];
    bool _txValid[2];
};

#endif
