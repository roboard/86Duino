#ifndef __MYEVA_H
#define __MYEVA_H

#include <stdint.h>
#include "Arduino.h"
#include "Ethercat.h"
#include "Ethernet.h"
#include "86EVA/pt.h"
#include "86EVA/list.h"
#include "86EVA/timer.h"
#include "86EVA/crc.h"
#include "86EVA/NetworkEoE.h"
#include "86EVA/EcProtocolDefs.h"
#include "86EVA/NetworkSerial.h"
#include "86EVA/VirtualSerial.h"
#include "86EVA/VirtualLcm.h"
#include "86EVA/VirtualMpg.h"
#include "86EVA/VirtualKeypad.h"
#include "86EVA/VirtualLcd.h"
#include "86EVA/VirtualMic.h"
#include "86EVA/VirtualSpeaker.h"
#include "86EVA/VirtualServo.h"
#include "86EVA/VirtualCNC.h"
#include "86EVA/VirtualEncoder.h"
#include "86EVA/VirtualEMSensor.h"
#include "86EVA/VirtualForceSensor.h"
//If ChatGPT use the C++11 feature on for loops, will need to include initializer_list header
#include <initializer_list>

enum MyVirtualError {
    EVAERR_NO_CONFIG_FILE = -1000,
    EVAERR_NO_ENOUGH_MEMORY = -1001
};

extern EthercatDevice_QECR11MP3S Slave0;

class MyEVA {

    public:
        MyEVA();
        int begin(void (*userCallback)(void) = NULL, bool skipStart = false);
        void end();

        int digitalDataRead(int pin);
        int digitalDataWrite(int pin, uint8_t data);
        int integerDataRead(int pin);
        int integerDataWrite(int pin, int32_t data);
        double decimalDataRead(int pin);
        int decimalDataWrite(int pin, double data);
        int integerDataPinMode(int pin, uint32_t range);
        int digitalWrite(int pin, uint8_t val);
        int digitalRead(int pin);
        int analogPinMode(int pin, uint32_t range);
        int analogWrite(int pin, int32_t value);
        int analogRead(int pin);
        int voltageWrite(int pin, double value);
        double voltageRead(int pin);
        int tone(int pin, uint32_t freq, uint32_t duration);
        double getUsVoltage(short alias);
        double getUpVoltage(short alias);
        double getIsCurrent(short alias);
        double getIpCurrent(short alias);
        double getTemperature(short alias);
        int getWorkingHours(short alias);
        int getBootTimes(short alias);
};

const char* getMachineName(int aliasAddress);
void EthercatCallback(void);

extern MyEVA EVA;
extern EthercatMaster EcatMaster;


extern MyVirtualCNC VirtualCNC1;
extern MyVirtualCNC VirtualCNC2;
extern MyVirtualCNC VirtualCNC3;
extern MyVirtualCNC VirtualCNC4;
extern MyVirtualServo VirtualServo1;
extern MyVirtualServo VirtualServo2;
extern MyVirtualServo VirtualServo3;
extern MyVirtualServo VirtualServo4;
extern MyVirtualServo VirtualServo5;
extern MyVirtualServo VirtualServo6;
extern MyVirtualEncoder VirtualEncoder1;
extern MyVirtualEncoder VirtualEncoder2;
extern MyVirtualEncoder VirtualEncoder3;
extern MyVirtualEncoder VirtualEncoder4;
extern MyVirtualEncoder VirtualEncoder5;
extern MyVirtualEncoder VirtualEncoder6;
#endif