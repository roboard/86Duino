#ifndef __DMP_EC_PROTOCOL_DEFS_H
#define __DMP_EC_PROTOCOL_DEFS_H

#include <stdint.h>

#if defined(__GNUC__)
#define PACKED_BEGIN
#define PACKED          __attribute__((__packed__))
#define PACKED_END
#else
#define PACKED_BEGIN    __pragma(pack(push, 1))
#define PACKED
#define PACKED_END      __pragma(pack(pop))
#endif

PACKED_BEGIN
struct EcEoeHeader
{
    uint16_t DeviceID;
    uint8_t Port;
    uint8_t Data[0];
}
PACKED;
struct EcErrorData
{
    uint32_t Code;
    uint32_t Data;
}
PACKED;
struct EcServicePacket
{
    uint8_t Service;
    uint8_t ErrorIndicator;
    uint32_t TimeoutUs;
    union {
        EcEoeHeader EoE;
        EcErrorData Error;
        uint8_t Payload[0];
    };
}
PACKED;
struct EcEoeFragment
{
    uint16_t DeviceID;
    uint8_t Port;
    uint8_t Payload[0];
}
PACKED;
struct EcProtocolPacket
{
    uint8_t Markder;
    uint8_t Type;
    uint16_t Length;
    union {
        EcServicePacket Service;
        EcEoeFragment EoE;
        uint8_t Payload[0];
    };
}
PACKED;
PACKED_END

#define EC_FRAME_MARKER_SIZE            (1)  // 0x7E (Start)
#define EC_TYPE_SIZE                    (1)  // Packet Type
#define EC_LENGTH_SIZE                  (2)  // Payload Length
#define EC_CRC_SIZE                     (2)  // CRC16
#define EC_CRC_PTD_HDR_SIZE             (EC_TYPE_SIZE + EC_LENGTH_SIZE)
#define EC_TRANSPORT_OVERHEAD           (EC_FRAME_MARKER_SIZE + EC_TYPE_SIZE + EC_LENGTH_SIZE + EC_CRC_SIZE)

#define EC_EOE_ADDR_SIZE                (sizeof(EcEoeFragment))
#define EC_EOE_TOTAL_OVERHEAD           (EC_TRANSPORT_OVERHEAD + EC_EOE_ADDR_SIZE)

#define EC_START_FLAG                   (0x7E)

#define EC_TYPE_FRAGMENT                (0x01)
#define EC_TYPE_COMMAND                 (0x02)

#define EC_BROADCAST_ID                 (0xFFFF)
#define EC_BROADCAST_PORT               (0x00)

#define EC_SERVICE_OVERHEAD             (6)
#define EC_SERVICE_SET_IP_PARAMETER     (0x01)
#define EC_SERVICE_SET_ADDRESS_FILTER   (0x02)
#define EC_SERVICE_GET_IP_PARAMETER     (0x03)
#define EC_SERVICE_GET_ADDRESS_FILTER   (0x04)

#define EC_RX_TIMEOUT_MS                (1000)

#endif
