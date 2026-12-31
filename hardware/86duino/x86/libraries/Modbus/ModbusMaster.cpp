/*
  ModbusMaster.cpp - 86Duino library for communicating with Modbus slaves
  over RS232/485/Ethernet (via RTU/ASCII/TCP protocol).
  Copyright (c) 2019 Johnson Hung <Dyhung@dmp.com.tw>. All right reserved.

  This library is free software; you can redistribute it and/or
  modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.

  This library is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
  Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General Public
  License along with this library; if not, write to the Free Software
  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
  
  (If you need a commercial license, please contact soc@dmp.com.tw 
   to get more information.)

*/

#include <errno.h>

#include "ModbusMaster.h"
#include "ModbusSerialHAL.h"
#include "ModbusEtherHAL.h"
#include "modbus-core.h"
#include "io.h"
#include <stdlib.h>
#include <string.h>

#include <sws_sock.h>
#define ETIMEDOUT       SWS_ETIMEDOUT

#define TIME_SEC                (1)
#define TIME_USEC               (0)

static unsigned long nowtime_us(void)
{
    return (unsigned long)(timer_GetClocks64() / (unsigned long long)vx86_CpuCLK());
}

enum {
    ASYNC_IDLE = 0,
    ASYNC_PENDING,
    ASYNC_DONE
};

enum {
    ASYNC_OP_READ_COILS = 0,
    ASYNC_OP_READ_DISCRETE_INPUTS,
    ASYNC_OP_READ_HOLDING_REGISTERS,
    ASYNC_OP_READ_INPUT_REGISTERS,
    ASYNC_OP_WRITE_SINGLE_COIL,
    ASYNC_OP_WRITE_SINGLE_REGISTER,
    ASYNC_OP_WRITE_MULTIPLE_COILS,
    ASYNC_OP_WRITE_MULTIPLE_REGISTERS,
    ASYNC_OP_MASK_WRITE_REGISTER,
    ASYNC_OP_READ_WRITE_MULTIPLE_REGISTERS
};

struct modbus_master_t
{
    modbus_hal_t hal;
    modbus_t *ctx;
    int mode;

    uint32_t timeout;
    uint8_t bitData[2000];

    int asyncState;
    int asyncOp;
    int asyncExpected;
    uint16_t asyncSize;
    uint16_t *asyncData;
    uint8_t asyncResult;
    unsigned long asyncDeadline;
    unsigned long asyncByteTimeout;
    int asyncMsgLength;
};

ModbusMaster::ModbusMaster()
{
    this->_privateData = NULL;
    this->gateway = NULL;
    this->asyncOwner = NULL;
}

ModbusMaster::~ModbusMaster()
{
    end();
}

bool ModbusMaster::begin(int mode, SerialInterface &serial)
{
    modbus_master_t *master;

    if (mode != MODBUS_RTU && mode != MODBUS_ASCII)
        return false;

    if ((master = (modbus_master_t *)malloc(sizeof(*master))) == NULL)
        return false;
    memset(master, 0, sizeof(*master));
    master->mode = mode;
    master->timeout = 1000 * TIME_SEC + TIME_USEC / 1000;
    master->hal.available = modbus_serial_hal_available;
    master->hal.flush = modbus_serial_hal_flush;
    master->hal.write = modbus_serial_hal_write;
    master->hal.read = modbus_serial_hal_read;
    master->hal.user_data = &serial;

    switch (master->mode) {
    case MODBUS_RTU:
        master->ctx = modbus_new_rtu_ext(&master->hal);
        break;
    case MODBUS_ASCII:
        master->ctx = modbus_new_ascii_ext(&master->hal);
        break;
    }
    if (master->ctx == NULL) {
        free(master);
        return false;
    }
    modbus_set_response_timeout(master->ctx, TIME_SEC, TIME_USEC);
    serial.setTimeout(0, 0);
    this->_privateData = master;

    return true;
}

bool ModbusMaster::begin(int mode, IPAddress &modbus_server_ip, uint16_t modbus_server_port)
{
    return begin(mode, modbus_server_ip, modbus_server_port, Ethernet);
}

bool ModbusMaster::begin(int mode, IPAddress &modbus_server_ip, uint16_t modbus_server_port, EthernetClass &ethernet)
{
    modbus_master_t *master;
    modbus_ether_hal_t *ether;
    char server_ip[16];

    if (mode != MODBUS_TCP)
        return false;

    if ((ether = new modbus_ether_hal_t(502, ethernet)) == NULL)
        return false;
    ether->pClient = NULL;

    if ((master = (modbus_master_t *)malloc(sizeof(*master))) == NULL) {
        delete ether;
        return false;
    }
    memset(master, 0, sizeof(*master));
    master->mode = mode;
    master->timeout = 1000 * TIME_SEC + TIME_USEC / 1000;
    master->hal.user_data = ether;
    master->hal.connect = modbus_ether_hal_connect;
    master->hal.disconnect = modbus_ether_hal_disconnect;
    master->hal.available = modbus_ether_hal_available;
    master->hal.flush = modbus_ether_hal_flush;
    master->hal.write = modbus_ether_hal_write;
    master->hal.read = modbus_ether_hal_read;
    master->hal.server_begin = modbus_ether_hal_server_begin;
    master->hal.server_available = modbus_ether_hal_server_available;

    sprintf(server_ip, "%d.%d.%d.%d", modbus_server_ip[0]
                                    , modbus_server_ip[1]
                                    , modbus_server_ip[2]
                                    , modbus_server_ip[3]);
    if ((master->ctx = modbus_new_tcp_ext(&master->hal, server_ip, modbus_server_port)) == NULL) {
        free(master);
        delete ether;
        return false;
    }
    if (modbus_connect(master->ctx) == -1) {
        modbus_free(master->ctx);
        free(master);
        delete ether;
        return false;
    }
    modbus_set_response_timeout(master->ctx, TIME_SEC, TIME_USEC);
    this->_privateData = master;

    return true;
}

void ModbusMaster::end()
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;

    if (master == NULL)
        return;

    modbus_close(master->ctx);
    modbus_free(master->ctx);
    switch (master->mode) {
    case MODBUS_RTU:
    case MODBUS_ASCII:
        break;
    case MODBUS_TCP:
        delete (modbus_ether_hal_t *)master->hal.user_data;
        break;
    }
    free(master);
    this->_privateData = NULL;
    this->gateway = NULL;
    this->asyncOwner = NULL;
}

void *ModbusMaster::getModbusHandle()
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    if (master == NULL)
        return NULL;
    return master->ctx;
}

int ModbusMaster::getModbusMode()
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    if (master == NULL)
        return MODBUS_RTU;
    return master->mode;
}

uint32_t ModbusMaster::getTimeout()
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    if (master == NULL)
        return 0;
    return master->timeout;
}

void ModbusMaster::setTimeout(uint32_t milliseconds)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint32_t sec, usec;

    if (master == NULL)
        return;

    master->timeout = milliseconds;
    sec = master->timeout / 1000;
    usec = (master->timeout % 1000) * 1000;

    modbus_set_response_timeout(master->ctx, sec, usec);
}

uint8_t ModbusMaster::getErrorNumber(int err)
{
    uint8_t status = MODBUS_UNKNOWN_ERROR;
    
    switch (err) {
    case EMBXILFUN:
        status = MODBUS_ILLEGAL_FUNCTION;
        break;
    case EMBXILADD:
        status = MODBUS_ILLEGAL_DATA_ADDRESS;
        break;
    case EMBXILVAL:
        status = MODBUS_ILLEGAL_DATA_VALUE;
        break;
    case EMBXSFAIL:
        status = MODBUS_SERVER_DEVICE_FAILURE;
        break;
    case EMBBADSLAVE:
        status = MODBUS_INVALID_SLAVE_ID;
        break;
    case EMBBADDATA:
        status = MODBUS_INVALID_FUNCTION;
        break;
    case EMBBADCRC:
        status = MODBUS_INVALID_CRC;
        break;
    case EMBXACK:
        status = MODBUS_ACKNOWLEDGE;
        break;
    case EMBXSBUSY:
        status = MODBUS_SERVER_DEVICE_BUSY;
        break;
    case EMBXMEMPAR:
        status = MODBUS_MEMORY_PARITY_ERROR;
        break;
    case EMBXGPATH:
        status = MODBUS_GATEWAY_PATH_UNAVAILABLE;
        break;
    case EMBXGTAR:
        status = MODBUS_GATEWAY_TARGET_DEVICE_FAILED_TO_RESPOND;
        break;
    case EMBMDATA:
        status = MODBUS_ILLEGAL_DATA_VALUE;
        break;
    case EMBXNACK:
        status = MODBUS_NEGATIVE_ACKNOWLEDGE;
        break;
    case EMBBADEXC:
        status = MODBUS_INVALID_FUNCTION;
        break;
    case ETIMEDOUT:
        status = MODBUS_RESPONSE_TIMEOUT;
        break;
    };
    
    return status;
}

uint8_t ModbusMaster::requestBegin(uint8_t slave_id)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;

    if (master == NULL)
        return MODBUS_INVALID_BUS;
    if (master->asyncState != ASYNC_IDLE || this->gateway != NULL)
        return MODBUS_BUS_BUSY;
    if (modbus_set_slave(master->ctx, slave_id) < 0)
        return MODBUS_INVALID_SLAVE_ID;

    this->asyncOwner = NULL;

    return MODBUS_SUCCESS;
}

uint8_t ModbusMaster::requestStart(int op, int rc, uint8_t slave_id, int expected, uint16_t size, uint16_t *data)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint32_t sec, usec;

    if (rc <= 0)
        return getErrorNumber(errno);

    master->asyncOp = op;
    master->asyncExpected = expected;
    master->asyncSize = size;
    master->asyncData = data;

    if (slave_id == MODBUS_BROADCAST_ADDRESS) {
        master->asyncResult = MODBUS_SUCCESS;
        master->asyncState = ASYNC_DONE;
        return MODBUS_SUCCESS;
    }

    modbus_get_response_timeout(master->ctx, &sec, &usec);
    master->asyncDeadline = nowtime_us() + sec * 1000000UL + usec;
    modbus_get_byte_timeout(master->ctx, &sec, &usec);
    master->asyncByteTimeout = sec * 1000000UL + usec;
    master->asyncMsgLength = 0;
    master->asyncState = ASYNC_PENDING;

    return MODBUS_SUCCESS;
}

uint8_t ModbusMaster::waitResult(uint8_t rc)
{
    if (rc != MODBUS_SUCCESS)
        return rc;

    while (!poll())
        ;

    return result();
}

bool ModbusMaster::poll()
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    unsigned long now;
    int rc = 0;
    int len;

    if (master == NULL || master->asyncState == ASYNC_IDLE)
        return false;

    if (master->asyncState == ASYNC_PENDING) {
        switch (master->asyncOp) {
        case ASYNC_OP_READ_COILS:
            rc = modbus_read_bits_completed(master->ctx, master->bitData);
            break;
        case ASYNC_OP_READ_DISCRETE_INPUTS:
            rc = modbus_read_input_bits_completed(master->ctx, master->bitData);
            break;
        case ASYNC_OP_READ_HOLDING_REGISTERS:
            rc = modbus_read_registers_completed(master->ctx, master->asyncData);
            break;
        case ASYNC_OP_READ_INPUT_REGISTERS:
            rc = modbus_read_input_registers_completed(master->ctx, master->asyncData);
            break;
        case ASYNC_OP_WRITE_SINGLE_COIL:
            rc = modbus_write_bit_completed(master->ctx);
            break;
        case ASYNC_OP_WRITE_SINGLE_REGISTER:
            rc = modbus_write_register_completed(master->ctx);
            break;
        case ASYNC_OP_WRITE_MULTIPLE_COILS:
            rc = modbus_write_bits_completed(master->ctx);
            break;
        case ASYNC_OP_WRITE_MULTIPLE_REGISTERS:
            rc = modbus_write_registers_completed(master->ctx);
            break;
        case ASYNC_OP_MASK_WRITE_REGISTER:
            rc = modbus_mask_write_register_completed(master->ctx);
            break;
        case ASYNC_OP_READ_WRITE_MULTIPLE_REGISTERS:
            rc = modbus_write_and_read_registers_completed(master->ctx, master->asyncData);
            break;
        }

        if (rc == 0) {
            now = nowtime_us();
            len = modbus_get_message_length(master->ctx);
            if (len != master->asyncMsgLength) {
                master->asyncMsgLength = len;
                if (master->asyncByteTimeout > 0)
                    master->asyncDeadline = now + master->asyncByteTimeout;
                return false;
            }
            if ((long)(master->asyncDeadline - now) > 0)
                return false;
            modbus_receive_reset(master->ctx);
            errno = ETIMEDOUT;
            rc = -1;
        }

        if (rc != master->asyncExpected) {
            int err = errno;
            modbus_flush(master->ctx);
            master->asyncResult = getErrorNumber(err);
        } else {
            if (master->asyncOp == ASYNC_OP_READ_COILS ||
                master->asyncOp == ASYNC_OP_READ_DISCRETE_INPUTS) {
                for (int i = 0; i < master->asyncSize; i++) {
                    int m = i >> 4;
                    int n = i & 0x0F;
                    if (master->bitData[i])
                        master->asyncData[m] |= (1 << n);
                    else
                        master->asyncData[m] &= ~(1 << n);
                }
            }
            master->asyncResult = MODBUS_SUCCESS;
        }
    }

    master->asyncState = ASYNC_IDLE;

    return true;
}

uint8_t ModbusMaster::result()
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;

    if (master == NULL)
        return MODBUS_INVALID_BUS;

    return master->asyncResult;
}

bool ModbusMaster::busy()
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;

    if (master == NULL)
        return false;

    return master->asyncState != ASYNC_IDLE;
}

void ModbusMaster::cancel()
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;

    if (master == NULL)
        return;

    if (master->asyncState == ASYNC_PENDING) {
        modbus_receive_reset(master->ctx);
        modbus_flush(master->ctx);
    }
    master->asyncState = ASYNC_IDLE;
    this->asyncOwner = NULL;
}

uint8_t ModbusMaster::requestReadCoils(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if (slave_id == MODBUS_BROADCAST_ADDRESS)
        return MODBUS_INVALID_SLAVE_ID;
    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_READ_COILS,
                      modbus_read_bits_nowait(master->ctx, address, size),
                      slave_id, size, size, data);
    return rc;
}

uint8_t ModbusMaster::requestReadDiscreteInputs(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if (slave_id == MODBUS_BROADCAST_ADDRESS)
        return MODBUS_INVALID_SLAVE_ID;
    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_READ_DISCRETE_INPUTS,
                      modbus_read_input_bits_nowait(master->ctx, address, size),
                      slave_id, size, size, data);
    return rc;
}

uint8_t ModbusMaster::requestReadHoldingRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if (slave_id == MODBUS_BROADCAST_ADDRESS)
        return MODBUS_INVALID_SLAVE_ID;
    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_READ_HOLDING_REGISTERS,
                      modbus_read_registers_nowait(master->ctx, address, size),
                      slave_id, size, size, data);
    return rc;
}

uint8_t ModbusMaster::requestReadInputRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if (slave_id == MODBUS_BROADCAST_ADDRESS)
        return MODBUS_INVALID_SLAVE_ID;
    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_READ_INPUT_REGISTERS,
                      modbus_read_input_registers_nowait(master->ctx, address, size),
                      slave_id, size, size, data);
    return rc;
}

uint8_t ModbusMaster::requestWriteSingleCoil(uint8_t slave_id, uint16_t address, uint16_t value)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_WRITE_SINGLE_COIL,
                      modbus_write_bit_nowait(master->ctx, address, value),
                      slave_id, 1, 0, NULL);
    return rc;
}

uint8_t ModbusMaster::requestWriteSingleRegister(uint8_t slave_id, uint16_t address, uint16_t value)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_WRITE_SINGLE_REGISTER,
                      modbus_write_register_nowait(master->ctx, address, value),
                      slave_id, 1, 0, NULL);
    return rc;
}

uint8_t ModbusMaster::requestWriteMultipleCoils(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;
    if (size > MODBUS_MAX_WRITE_BITS)
        return MODBUS_ILLEGAL_DATA_VALUE;

    for (int i = 0; i < size; i++) {
        int m = i >> 4;
        int n = i & 0x0F;
        master->bitData[i] = (data[m] & (1 << n)) ? 1 : 0;
    }

    rc = requestStart(ASYNC_OP_WRITE_MULTIPLE_COILS,
                      modbus_write_bits_nowait(master->ctx, address, size, master->bitData),
                      slave_id, size, 0, NULL);
    return rc;
}

uint8_t ModbusMaster::requestWriteMultipleRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_WRITE_MULTIPLE_REGISTERS,
                      modbus_write_registers_nowait(master->ctx, address, size, data),
                      slave_id, size, 0, NULL);
    return rc;
}

uint8_t ModbusMaster::requestMaskWriteRegister(uint8_t slave_id, uint16_t address, uint16_t and_mask, uint16_t or_mask)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_MASK_WRITE_REGISTER,
                      modbus_mask_write_register_nowait(master->ctx, address, and_mask, or_mask),
                      slave_id, 1, 0, NULL);
    return rc;
}

uint8_t ModbusMaster::requestReadWriteMultipleRegisters(uint8_t slave_id,
                               uint16_t write_address, uint16_t write_size, uint16_t *write_data,
                               uint16_t read_address, uint16_t read_size, uint16_t *read_data)
{
    modbus_master_t *master = (modbus_master_t *)this->_privateData;
    uint8_t rc;

    if (slave_id == MODBUS_BROADCAST_ADDRESS)
        return MODBUS_INVALID_SLAVE_ID;
    if ((rc = requestBegin(slave_id)) != MODBUS_SUCCESS)
        return rc;

    rc = requestStart(ASYNC_OP_READ_WRITE_MULTIPLE_REGISTERS,
                      modbus_write_and_read_registers_nowait(master->ctx, write_address, write_size, write_data,
                                                             read_address, read_size),
                      slave_id, read_size, read_size, read_data);
    return rc;
}

uint8_t ModbusMaster::readCoils(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    return waitResult(requestReadCoils(slave_id, address, size, data));
}

uint8_t ModbusMaster::readDiscreteInputs(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    return waitResult(requestReadDiscreteInputs(slave_id, address, size, data));
}

uint8_t ModbusMaster::readHoldingRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    return waitResult(requestReadHoldingRegisters(slave_id, address, size, data));
}

uint8_t ModbusMaster::readInputRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    return waitResult(requestReadInputRegisters(slave_id, address, size, data));
}

uint8_t ModbusMaster::writeSingleCoil(uint8_t slave_id, uint16_t address, uint16_t value)
{
    return waitResult(requestWriteSingleCoil(slave_id, address, value));
}

uint8_t ModbusMaster::writeSingleRegister(uint8_t slave_id, uint16_t address, uint16_t value)
{
    return waitResult(requestWriteSingleRegister(slave_id, address, value));
}

uint8_t ModbusMaster::writeMultipleCoils(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    return waitResult(requestWriteMultipleCoils(slave_id, address, size, data));
}

uint8_t ModbusMaster::writeMultipleRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data)
{
    return waitResult(requestWriteMultipleRegisters(slave_id, address, size, data));
}

uint8_t ModbusMaster::maskWriteRegister(uint8_t slave_id, uint16_t address, uint16_t and_mask, uint16_t or_mask)
{
    return waitResult(requestMaskWriteRegister(slave_id, address, and_mask, or_mask));
}

uint8_t ModbusMaster::readWriteMultipleRegisters(uint8_t slave_id,
                               uint16_t write_address, uint16_t write_size, uint16_t *write_data,
                               uint16_t read_address, uint16_t read_size, uint16_t *read_data)
{
    return waitResult(requestReadWriteMultipleRegisters(slave_id, write_address, write_size, write_data,
                                                                  read_address, read_size, read_data));
}

ModbusMasterNode::ModbusMasterNode()
{
    master = NULL;
    slaveID = MODBUS_BROADCAST_ADDRESS;
    
    readSize = 0;
    readIndex = 0;
    
    writeAddress = 0;
    writeSize = 0;
    writeCoilSize = 0;

    pendingRead = false;
    pendingReadSize = 0;
    lastResult = MODBUS_SUCCESS;
}

bool ModbusMasterNode::attach(ModbusMaster &bus)
{
    return attach((bus.getModbusMode() == MODBUS_TCP) ? MODBUS_TCP_SLAVE : MODBUS_BROADCAST_ADDRESS, bus);
}

bool ModbusMasterNode::attach(uint8_t slave_id, ModbusMaster &bus)
{
    master = &bus;

    if (master == NULL)
        return false;

    slaveID = slave_id;

    return true;
}

bool ModbusMasterNode::begin(ModbusMaster &bus)
{
    return attach(bus);
}

bool ModbusMasterNode::begin(uint8_t slave_id, ModbusMaster &bus)
{
    return attach(slave_id, bus);
}

uint16_t ModbusMasterNode::getResponseBuffer(int index, int mode)
{
    if (mode == MODBUS_DATAMODE_BIT) {
        int i = index >> 4;
        int j = index & 0x0F;
        if (i >= readSize)
            return 0xFFFF;
        return (readData[i] & (1 << j)) ? 1 : 0;
    }
    return (index < readSize) ? readData[index] : 0xFFFF;
}

void ModbusMasterNode::clearResponseBuffer()
{
    memset(readData, 0, sizeof(readData));
}

uint8_t ModbusMasterNode::setTransmitBuffer(int index, uint16_t value, int mode)
{
    if (mode == MODBUS_DATAMODE_BIT) {
        int i = index >> 4;
        int j = index & 0x0F;
        if (i < MODBUS_BUFFER_SIZE) {
            if (value)
                writeData[i] |= (1 << j);
            else
                writeData[i] &= ~(1 << j);
            return MODBUS_SUCCESS;
        }
        return MODBUS_ILLEGAL_DATA_ADDRESS;
    }

    if (index < MODBUS_BUFFER_SIZE) {
        writeData[index] = value;
        return MODBUS_SUCCESS;
    }

    return MODBUS_ILLEGAL_DATA_ADDRESS;
}

void ModbusMasterNode::clearTransmitBuffer()
{
    memset(writeData, 0, sizeof(writeData));
}

void ModbusMasterNode::beginTransmission(uint16_t write_address)
{
    writeAddress = write_address;
    writeSize = 0;
    writeCoilSize = 0;
}

void ModbusMasterNode::sendBit(bool data)
{
    uint16_t bitIndex = writeCoilSize % 16;

    if ((writeCoilSize >> 4) < MODBUS_BUFFER_SIZE) {
        if (bitIndex == 0)
            writeData[writeSize] = 0;
        if (data)
            writeData[writeSize] |= (1 << bitIndex);
        else
            writeData[writeSize] &= ~(1 << bitIndex);
        writeCoilSize++;
        writeSize = writeCoilSize >> 4;
    }
}

void ModbusMasterNode::send(uint8_t data)
{
    uint16_t value = data;
    send(value);
}

void ModbusMasterNode::send(uint16_t data)
{
    if (writeSize < MODBUS_BUFFER_SIZE) {
        writeData[writeSize++] = data;
        writeCoilSize = writeSize << 4;
    }
}

void ModbusMasterNode::send(uint32_t data)
{
    send((uint16_t)(data & 0xFFFF));
    send((uint16_t)(data >> 16));
}

uint8_t ModbusMasterNode::available()
{
    return readSize - readIndex;
}

uint16_t ModbusMasterNode::receive()
{
    if (readIndex < readSize)
        return readData[readIndex++];
    return 0xFFFF;
}


uint8_t ModbusMasterNode::readCoils(uint16_t read_address, uint16_t read_size)
{
    uint8_t rc;

    if (master == NULL)
        return MODBUS_INVALID_BUS;
    readSize = 0;
    readIndex = 0;
    rc = master->readCoils(slaveID, read_address, read_size, readData);
    if (rc == MODBUS_SUCCESS)
        readSize = (read_size + 15) >> 4;
    return rc;
}

uint8_t ModbusMasterNode::readDiscreteInputs(uint16_t read_address, uint16_t read_size)
{
    uint8_t rc;

    if (master == NULL)
        return MODBUS_INVALID_BUS;
    readSize = 0;
    readIndex = 0;
    rc = master->readDiscreteInputs(slaveID, read_address, read_size, readData);
    if (rc == MODBUS_SUCCESS)
        readSize = (read_size + 15) >> 4;
    return rc;
}

uint8_t ModbusMasterNode::readHoldingRegisters(uint16_t read_address, uint16_t read_size)
{
    uint8_t rc;

    if (master == NULL)
        return MODBUS_INVALID_BUS;
    readSize = 0;
    readIndex = 0;
    rc = master->readHoldingRegisters(slaveID, read_address, read_size, readData);
    if (rc == MODBUS_SUCCESS)
        readSize = read_size;
    return rc;
}

uint8_t ModbusMasterNode::readInputRegisters(uint16_t read_address, uint16_t read_size)
{
    uint8_t rc;

    if (master == NULL)
        return MODBUS_INVALID_BUS;
    readSize = 0;
    readIndex = 0;
    rc = master->readInputRegisters(slaveID, read_address, read_size, readData);
    if (rc == MODBUS_SUCCESS)
        readSize = read_size;
    return rc;
}

uint8_t ModbusMasterNode::writeSingleCoil(uint16_t write_address, uint16_t write_value)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return master->writeSingleCoil(slaveID, write_address, write_value);
}

uint8_t ModbusMasterNode::writeSingleRegister(uint16_t write_address, uint16_t write_value)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return master->writeSingleRegister(slaveID, write_address, write_value);
}

uint8_t ModbusMasterNode::writeMultipleCoils(uint16_t write_address, uint16_t write_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return master->writeMultipleCoils(slaveID, write_address, write_size, writeData);
}

uint8_t ModbusMasterNode::writeMultipleCoils()
{
    return writeMultipleCoils(writeAddress, writeCoilSize);
}

uint8_t ModbusMasterNode::writeMultipleRegisters(uint16_t write_address, uint16_t write_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return master->writeMultipleRegisters(slaveID, write_address, write_size, writeData);
}

uint8_t ModbusMasterNode::writeMultipleRegisters()
{
    return writeMultipleRegisters(writeAddress, writeSize);
}

uint8_t ModbusMasterNode::maskWriteRegister(uint16_t write_address, uint16_t and_mask, uint16_t or_mask)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return master->maskWriteRegister(slaveID, write_address, and_mask, or_mask);
}

uint8_t ModbusMasterNode::readWriteMultipleRegisters(uint16_t read_address, uint16_t read_size,
                                                     uint16_t write_address, uint16_t write_size)
{
    uint8_t rc;

    if (master == NULL)
        return MODBUS_INVALID_BUS;
    readSize = 0;
    readIndex = 0;
    rc = master->readWriteMultipleRegisters(slaveID, write_address, write_size, writeData,
                                                     read_address, read_size, readData);
    if (rc == MODBUS_SUCCESS)
        readSize = read_size;
    return rc;
}

uint8_t ModbusMasterNode::readWriteMultipleRegisters(uint16_t read_address, uint16_t read_size)
{
    return readWriteMultipleRegisters(read_address, read_size, writeAddress, writeSize);
}

uint8_t ModbusMasterNode::requestStarted(uint8_t rc, bool is_read, uint16_t read_size)
{
    if (rc != MODBUS_SUCCESS)
        return rc;

    master->asyncOwner = this;
    pendingRead = is_read;
    pendingReadSize = read_size;
    if (is_read) {
        readSize = 0;
        readIndex = 0;
    }

    return rc;
}

bool ModbusMasterNode::poll()
{
    if (master == NULL || master->asyncOwner != this)
        return false;
    if (master->busy() && !master->poll())
        return false;

    master->asyncOwner = NULL;
    lastResult = master->result();
    if (pendingRead && lastResult == MODBUS_SUCCESS)
        readSize = pendingReadSize;

    return true;
}

uint8_t ModbusMasterNode::result()
{
    return lastResult;
}

bool ModbusMasterNode::busy()
{
    return master != NULL && master->asyncOwner == this;
}

uint8_t ModbusMasterNode::requestReadCoils(uint16_t read_address, uint16_t read_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestReadCoils(slaveID, read_address, read_size, readData),
                          true, (read_size + 15) >> 4);
}

uint8_t ModbusMasterNode::requestReadDiscreteInputs(uint16_t read_address, uint16_t read_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestReadDiscreteInputs(slaveID, read_address, read_size, readData),
                          true, (read_size + 15) >> 4);
}

uint8_t ModbusMasterNode::requestReadHoldingRegisters(uint16_t read_address, uint16_t read_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestReadHoldingRegisters(slaveID, read_address, read_size, readData),
                          true, read_size);
}

uint8_t ModbusMasterNode::requestReadInputRegisters(uint16_t read_address, uint16_t read_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestReadInputRegisters(slaveID, read_address, read_size, readData),
                          true, read_size);
}

uint8_t ModbusMasterNode::requestWriteSingleCoil(uint16_t write_address, uint16_t write_value)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestWriteSingleCoil(slaveID, write_address, write_value),
                          false, 0);
}

uint8_t ModbusMasterNode::requestWriteSingleRegister(uint16_t write_address, uint16_t write_value)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestWriteSingleRegister(slaveID, write_address, write_value),
                          false, 0);
}

uint8_t ModbusMasterNode::requestWriteMultipleCoils(uint16_t write_address, uint16_t write_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestWriteMultipleCoils(slaveID, write_address, write_size, writeData),
                          false, 0);
}

uint8_t ModbusMasterNode::requestWriteMultipleCoils()
{
    return requestWriteMultipleCoils(writeAddress, writeCoilSize);
}

uint8_t ModbusMasterNode::requestWriteMultipleRegisters(uint16_t write_address, uint16_t write_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestWriteMultipleRegisters(slaveID, write_address, write_size, writeData),
                          false, 0);
}

uint8_t ModbusMasterNode::requestWriteMultipleRegisters()
{
    return requestWriteMultipleRegisters(writeAddress, writeSize);
}

uint8_t ModbusMasterNode::requestMaskWriteRegister(uint16_t write_address, uint16_t and_mask, uint16_t or_mask)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestMaskWriteRegister(slaveID, write_address, and_mask, or_mask),
                          false, 0);
}

uint8_t ModbusMasterNode::requestReadWriteMultipleRegisters(uint16_t read_address, uint16_t read_size,
                                                            uint16_t write_address, uint16_t write_size)
{
    if (master == NULL)
        return MODBUS_INVALID_BUS;
    return requestStarted(master->requestReadWriteMultipleRegisters(slaveID, write_address, write_size, writeData,
                                                                             read_address, read_size, readData),
                          true, read_size);
}

uint8_t ModbusMasterNode::requestReadWriteMultipleRegisters(uint16_t read_address, uint16_t read_size)
{
    return requestReadWriteMultipleRegisters(read_address, read_size, writeAddress, writeSize);
}
