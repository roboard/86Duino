/*
  ModbusMaster.h - 86Duino library for communicating with Modbus slaves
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
  
  ( The API of the ModbusMaster library is designed by referring to 
    Doc Walker's Arduino ModbusMaster library, which is originally released 
    under Apache License 2.0: http://github.com/4-20ma/ModbusMaster )

*/

#ifndef ModbusMaster_h
#define ModbusMaster_h

#include "SerialInterface.h"
#include "Ethernet.h"
#include "ModbusCommon.h"

#ifndef lowWord
#define lowWord(ww) ((uint16_t) ((ww) & 0xffff))
#endif

#ifndef highWord
#define highWord(ww) ((uint16_t) ((ww) >> 16))
#endif

/* Modbus Read/Write Data Mode */
#define MODBUS_DATAMODE_BIT     (0)
#define MODBUS_DATAMODE_UINT16  (1)

class ModbusGateway;
class ModbusMasterNode;

class ModbusMaster
{
public:
    ModbusMaster();
    ~ModbusMaster();

    bool begin(int mode, SerialInterface &serial);
    bool begin(int mode, IPAddress &modbus_server_ip, uint16_t modbus_server_port = 502);
    bool begin(int mode, IPAddress &modbus_server_ip, uint16_t modbus_server_port, EthernetClass &ethernet);
    void end();

    void setTimeout(uint32_t milliseconds);

    uint8_t readCoils(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t readDiscreteInputs(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t readHoldingRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t readInputRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t writeSingleCoil(uint8_t slave_id, uint16_t address, uint16_t value);
    uint8_t writeSingleRegister(uint8_t slave_id, uint16_t address, uint16_t value);
    uint8_t writeMultipleCoils(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t writeMultipleRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t maskWriteRegister(uint8_t slave_id, uint16_t address, uint16_t and_mask, uint16_t or_mask);
    uint8_t readWriteMultipleRegisters(uint8_t slave_id,
                                       uint16_t write_address, uint16_t write_size, uint16_t *write_data,
                                       uint16_t read_address, uint16_t read_size, uint16_t *read_data);

    uint8_t requestReadCoils(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t requestReadDiscreteInputs(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t requestReadHoldingRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t requestReadInputRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t requestWriteSingleCoil(uint8_t slave_id, uint16_t address, uint16_t value);
    uint8_t requestWriteSingleRegister(uint8_t slave_id, uint16_t address, uint16_t value);
    uint8_t requestWriteMultipleCoils(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t requestWriteMultipleRegisters(uint8_t slave_id, uint16_t address, uint16_t size, uint16_t *data);
    uint8_t requestMaskWriteRegister(uint8_t slave_id, uint16_t address, uint16_t and_mask, uint16_t or_mask);
    uint8_t requestReadWriteMultipleRegisters(uint8_t slave_id,
                                              uint16_t write_address, uint16_t write_size, uint16_t *write_data,
                                              uint16_t read_address, uint16_t read_size, uint16_t *read_data);

    bool poll();
    uint8_t result();
    bool busy();
    void cancel();

private:
    ModbusGateway *gateway;
    ModbusMasterNode *asyncOwner;

    void *_privateData;
    void *getModbusHandle();
    int getModbusMode();
    uint32_t getTimeout();
    uint8_t getErrorNumber(int err);

    uint8_t requestBegin(uint8_t slave_id);
    uint8_t requestStart(int op, int rc, uint8_t slave_id, int expected, uint16_t size, uint16_t *data);
    uint8_t waitResult(uint8_t rc);

    friend class ModbusMasterNode;
    friend class ModbusGateway;
};

class ModbusMasterNode
{
public:
    ModbusMasterNode();

    bool attach(ModbusMaster &bus);
    bool attach(uint8_t slave_id, ModbusMaster &bus);
    bool begin(ModbusMaster &bus);
    bool begin(uint8_t slave_id, ModbusMaster &bus);

    uint16_t getResponseBuffer(int index, int mode = MODBUS_DATAMODE_UINT16);
    void clearResponseBuffer();
    uint8_t setTransmitBuffer(int index, uint16_t value, int mode = MODBUS_DATAMODE_UINT16);
    void clearTransmitBuffer();

    void beginTransmission(uint16_t write_address);
    void sendBit(bool data);
    void send(uint8_t data);
    void send(uint16_t data);
    void send(uint32_t data);
    uint8_t available(void);
    uint16_t receive(void);

    uint8_t readCoils(uint16_t read_address, uint16_t read_size);
    uint8_t readDiscreteInputs(uint16_t read_address, uint16_t read_size);
    uint8_t readHoldingRegisters(uint16_t read_address, uint16_t read_size);
    uint8_t readInputRegisters(uint16_t read_address, uint16_t read_size);
    uint8_t writeSingleCoil(uint16_t write_address, uint16_t write_value);
    uint8_t writeSingleRegister(uint16_t write_address, uint16_t write_value);
    uint8_t writeMultipleCoils(uint16_t write_address, uint16_t write_size);
    uint8_t writeMultipleCoils();
    uint8_t writeMultipleRegisters(uint16_t write_address, uint16_t write_size);
    uint8_t writeMultipleRegisters();
    uint8_t maskWriteRegister(uint16_t write_address, uint16_t and_mask, uint16_t or_mask);
    uint8_t readWriteMultipleRegisters(uint16_t read_address, uint16_t read_size,
                                       uint16_t write_address, uint16_t write_size);
    uint8_t readWriteMultipleRegisters(uint16_t read_address, uint16_t read_size);

    uint8_t requestReadCoils(uint16_t read_address, uint16_t read_size);
    uint8_t requestReadDiscreteInputs(uint16_t read_address, uint16_t read_size);
    uint8_t requestReadHoldingRegisters(uint16_t read_address, uint16_t read_size);
    uint8_t requestReadInputRegisters(uint16_t read_address, uint16_t read_size);
    uint8_t requestWriteSingleCoil(uint16_t write_address, uint16_t write_value);
    uint8_t requestWriteSingleRegister(uint16_t write_address, uint16_t write_value);
    uint8_t requestWriteMultipleCoils(uint16_t write_address, uint16_t write_size);
    uint8_t requestWriteMultipleCoils();
    uint8_t requestWriteMultipleRegisters(uint16_t write_address, uint16_t write_size);
    uint8_t requestWriteMultipleRegisters();
    uint8_t requestMaskWriteRegister(uint16_t write_address, uint16_t and_mask, uint16_t or_mask);
    uint8_t requestReadWriteMultipleRegisters(uint16_t read_address, uint16_t read_size,
                                              uint16_t write_address, uint16_t write_size);
    uint8_t requestReadWriteMultipleRegisters(uint16_t read_address, uint16_t read_size);

    bool poll();
    uint8_t result();
    bool busy();

private:
    enum { MODBUS_BUFFER_SIZE = 250 };

    ModbusMaster *master;
    uint8_t slaveID;

    bool     pendingRead;
    uint16_t pendingReadSize;
    uint8_t  lastResult;

    uint8_t requestStarted(uint8_t rc, bool is_read, uint16_t read_size);

    uint16_t readData[MODBUS_BUFFER_SIZE];
    uint16_t readSize;
    uint16_t readIndex;

    uint16_t writeData[MODBUS_BUFFER_SIZE];
    uint16_t writeAddress;
    uint16_t writeSize;
    uint16_t writeCoilSize;

    friend class ModbusGateway;
};

#endif
