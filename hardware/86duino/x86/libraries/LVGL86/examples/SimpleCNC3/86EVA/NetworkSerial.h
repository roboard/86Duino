#ifndef __NETWORK_SERIAL_H
#define __NETWORK_SERIAL_H

#include "sws_nif.h"
#include "SerialInterface.h"

class NetworkSerial : public NetworkInterface
{
public:
    NetworkSerial(SerialInterface &iface);
    ~NetworkSerial();

    int begin() override;
    void end() override;

    NetIfaceType getType() const override;
    EthernetFrame requestFrame() override;
    EthernetFrame receiveFrame(size_t *psize) override;
    void sendFrame(EthernetFrame frame, size_t size) override;
    void releaseFrame(EthernetFrame frame) override;
    void process() override;

private:
    SerialInterface *_iface;
    void *_privateData;
    int processRxFrame();
    int processTxFrame();

};

#endif
