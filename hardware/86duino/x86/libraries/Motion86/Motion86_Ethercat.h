/**
 * @file Motion86_Ethercat.h
 * @brief Etehrcat plugin header file for Motion86 library.
 * @details DM&P Vortex86 Motion86 library
 * @ingroup group2
 * @author RoBoardGod
 * @copyright 
 * Copyright (c) 2025 RoBoardGod <roboardgod@dmp.com.tw>. All right reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * (If you need a commercial license, please contact soc@dmp.com.tw
 *  to get more information.)
*/


#ifndef __MOTION86_ETHERCAT_H
#define __MOTION86_ETHERCAT_H

#include "Arduino.h"
#include "Motion86.h"
#include "Ethercat.h"
#include "86EVA/VirtualServo.h"
#include "86EVA/VirtualMpg.h"
#include "86EVA/VirtualEncoder.h"

extern MyEVA EVA;
extern EthercatMaster EcatMaster;
extern bool isRun();
extern void _CyclicCallback(void);
static Machine *_myEcatMachine[__CUSTOM_MACHINE_CNT] = {NULL, NULL, NULL};

void _EcatMachineCallback(void)
{
  int i;
  if (!isRun()) return;
  for (i = 0; i < __CUSTOM_MACHINE_CNT; i++)
    if (_myEcatMachine[i])
      _myEcatMachine[i]->updateAxes();

  _CyclicCallback();
}

/**
 * @brief EcatMachine controller Class
 *
 * Please refer to the [EcatMachine Plugin Guide](@ref EcatMachine_Plugin) for details.
 * @note Only supports custom machines ( @c CUSTOM_MACHINE_0 , @c CUSTOM_MACHINE_1 , @c CUSTOM_MACHINE_2).
 */
class EcatMachine : virtual public Machine
{
  public:
    /**
     * @brief Construct an EcatMachine object
     * @param axis_group Axis group
     */
    EcatMachine(axisGroup_t axis_group) : Machine(axis_group) 
    {
      int i;
      if (!isValid()) return;
      if (axis_group >= CUSTOM_MACHINE_0 && axis_group <= CUSTOM_MACHINE_2)
        _myEcatMachine[axis_group - CUSTOM_MACHINE_0] = this;
      vMpg = NULL;
      vEnc = NULL;
      for (i = 0; i < MAX_AXIS; i++)
      {
        vServo[i] = NULL;
        servo[i] = NULL;
        homePins[i] = -1;
        jogPins[i * 2] = -1;
        jogPins[i * 2 + 1] = -1;
      }
    }
    
    /**
     * @brief Destroy the EcatMachine object
     * @note Removes the machine from the EtherCAT cyclic callback before the Machine resources are released.
     */
    ~EcatMachine() override
    {
      int i;
      io_DisableINT();
      for (i = 0; i < __CUSTOM_MACHINE_CNT; i++)
        if (_myEcatMachine[i] == this)
          _myEcatMachine[i] = NULL;
      io_RestoreINT();
    }

    /* -------------------------------------------------------------------------------------- */
    /** @name Attach EcatServo Method
     * @{ */

    /**
     * @brief Attach virtual servo object to axis
     * @param axis the axis of motion to get the maximum speed, @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @param _vServo Reference to `MyVirtualServo`
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo(machineAxis_t axis, MyVirtualServo &_vServo) 
    {
      return attach_EcatServo(axis, &_vServo); 
    }

    /**
     * @brief Attach virtual servo object to axis
     * @param axis the axis of motion to get the maximum speed, @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @param _vServo Pointer to `MyVirtualServo`
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo(machineAxis_t axis, MyVirtualServo *_vServo)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vServo[axis] = _vServo;
      servo[axis] = NULL;
      return true;
    }
    
    /**
     * @brief Attach virtual servo object to X axis
     * @param _vServo Reference to `MyVirtualServo`
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_X(MyVirtualServo &_vServo) 
    {
      return attach_EcatServo_X(&_vServo); 
    }

    /**
     * @brief Attach virtual servo object to X axis
     * @param _vServo Pointer to `MyVirtualServo`
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_X(MyVirtualServo *_vServo)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vServo[AXIS_X] = _vServo;
      servo[AXIS_X] = NULL;
      return true;
    }
    
    /**
     * @brief Attach EtherCAT servo to axis
     * @param axis the axis of motion to get the maximum speed, @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @param _ecatDev Reference to EthercatDevice_CiA402
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo(machineAxis_t axis, EthercatDevice_CiA402 &_ecatDev) 
    {
      return attach_EcatServo(axis, &_ecatDev); 
    }
    
    /**
     * @brief Attach EtherCAT servo to axis
     * @param axis the axis of motion to get the maximum speed, @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @param _ecatDev Pointer to EthercatDevice_CiA402
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo(machineAxis_t axis, EthercatDevice_CiA402 *_ecatDev)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vServo[axis] = NULL;
      servo[axis] = _ecatDev;
      return true;
    }

    /**
     * @brief Attach EtherCAT servo to X axis
     * @param _ecatDev Reference to EthercatDevice_CiA402
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_X(EthercatDevice_CiA402 &_ecatDev) 
    {
      return attach_EcatServo_X(&_ecatDev); 
    }
    
    /**
     * @brief Attach EtherCAT servo to X axis
     * @param _ecatDev Pointer to EthercatDevice_CiA402
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_X(EthercatDevice_CiA402 *_ecatDev)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vServo[AXIS_X] = NULL;
      servo[AXIS_X] = _ecatDev;
      return true;
    }

    /**
     * @brief Attach virtual servo object to Y axis
     * @param _vServo Reference to `MyVirtualServo`
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_Y(MyVirtualServo &_vServo) 
    {
      return attach_EcatServo_Y(&_vServo); 
    }

    /**
     * @brief Attach virtual servo object to Y axis
     * @param _vServo Pointer to `MyVirtualServo`
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_Y(MyVirtualServo *_vServo)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vServo[AXIS_Y] = _vServo;
      servo[AXIS_Y] = NULL;
      return true;
    }

    /**
     * @brief Attach EtherCAT servo to Y axis
     * @param _ecatDev Reference to EthercatDevice_CiA402
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_Y(EthercatDevice_CiA402 &_ecatDev) { return attach_EcatServo_Y(&_ecatDev); }

    /**
     * @brief Attach EtherCAT servo to Y axis
     * @param _ecatDev Pointer to EthercatDevice_CiA402
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_Y(EthercatDevice_CiA402 *_ecatDev)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vServo[AXIS_Y] = NULL;
      servo[AXIS_Y] = _ecatDev;
      return true;
    }

    /**
     * @brief Attach virtual servo object to Z axis
     * @param _vServo Reference to `MyVirtualServo`
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_Z(MyVirtualServo &_vServo) 
    {
      return attach_EcatServo_Z(&_vServo);
    }
    
    /**
     * @brief Attach virtual servo object to Z axis
     * @param _vServo Pointer to `MyVirtualServo`
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_Z(MyVirtualServo *_vServo)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vServo[AXIS_Z] = _vServo;
      servo[AXIS_Z] = NULL;
      return true;
    }
    
    /**
     * @brief Attach EtherCAT servo to Z axis
     * @param _ecatDev Reference to EthercatDevice_CiA402
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_Z(EthercatDevice_CiA402 &_ecatDev)
    {
      return attach_EcatServo_Z(&_ecatDev);
    }
    
    /**
     * @brief Attach EtherCAT servo to Z axis
     * @param _ecatDev Pointer to EthercatDevice_CiA402
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatServo_Z(EthercatDevice_CiA402 *_ecatDev)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vServo[AXIS_Z] = NULL;
      servo[AXIS_Z] = _ecatDev;
      return true;
    }

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name Attach Home Pin Method
     * @{ */

    /**
     * @brief Attach home sensor pin to X axis
     * @param limit Pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine. and pin >= 0
     */
    bool attach_EcatHomePin_X(int limit)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      if (limit < 0) return false;
      homePins[AXIS_X] = limit;
      isHomePrepReady = true;
      return true;
    }

    /**
     * @brief Attach home sensor pin to Y axis
     * @param limit Pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine. and pin >= 0
     */
    bool attach_EcatHomePin_Y(int limit)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      if (limit < 0) return false;
      homePins[AXIS_Y] = limit;
      isHomePrepReady = true;
      return true;
    }
    
    /**
     * @brief Attach home sensor pin to Z axis
     * @param limit Pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine. and pin >= 0
     */
    bool attach_EcatHomePin_Z(int limit)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      if (limit < 0) return false;
      homePins[AXIS_Z] = limit;
      isHomePrepReady = true;
      return true;
    }

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name Attach Jog Pins Method
     * @{ */

    /**
     * @brief Attach jog sensor pins to X axis
     * @param positivePin Positive pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @param negativePin Negative pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @param positivePolarity Pin polarity (default @c ACTIVE_HIGH)
     * @param negativePolarity Pin polarity (default @c ACTIVE_HIGH)
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     * @note positivePolarity/negativePolarity options: @c ACTIVE_LOW, @c ACTIVE_HIGH
     */
    bool attach_EcatJogPins_X(int positivePin, int negativePin, ioPolarity_t positivePolarity = ACTIVE_HIGH, ioPolarity_t negativePolarity = ACTIVE_HIGH)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      jogPins[READ_JOG_X_POSITIVE] = positivePin;
      jogPins[READ_JOG_X_NEGATIVE] = negativePin;
      JogPins_polarity[READ_JOG_X_POSITIVE] = positivePolarity;
      JogPins_polarity[READ_JOG_X_NEGATIVE] = negativePolarity;
      return true;
    }

    /**
     * @brief Attach jog sensor pins to Y axis
     * @param positivePin Positive pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @param negativePin Negative pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @param positivePolarity Pin polarity (default @c ACTIVE_HIGH)
     * @param negativePolarity Pin polarity (default @c ACTIVE_HIGH)
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     * @note positivePolarity/negativePolarity options: @c ACTIVE_LOW, @c ACTIVE_HIGH
     */
    bool attach_EcatJogPins_Y(int positivePin, int negativePin, ioPolarity_t positivePolarity = ACTIVE_HIGH, ioPolarity_t negativePolarity = ACTIVE_HIGH)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      jogPins[READ_JOG_Y_POSITIVE] = positivePin;
      jogPins[READ_JOG_Y_NEGATIVE] = negativePin;
      JogPins_polarity[READ_JOG_Y_POSITIVE] = positivePolarity;
      JogPins_polarity[READ_JOG_Y_NEGATIVE] = negativePolarity;
      return true;
    }
    
    /**
     * @brief Attach jog sensor pins to Z axis
     * @param positivePin Positive pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @param negativePin Negative pin number (Base on [Virtual Arduino](https://www.qec.tw/ethercat/86eva/))
     * @param positivePolarity Pin polarity (default @c ACTIVE_HIGH)
     * @param negativePolarity Pin polarity (default @c ACTIVE_HIGH)
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     * @note positivePolarity/negativePolarity options: @c ACTIVE_LOW, @c ACTIVE_HIGH
     */
    bool attach_EcatJogPins_Z(int positivePin, int negativePin, ioPolarity_t positivePolarity = ACTIVE_HIGH, ioPolarity_t negativePolarity = ACTIVE_HIGH)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      jogPins[READ_JOG_Z_POSITIVE] = positivePin;
      jogPins[READ_JOG_Z_NEGATIVE] = negativePin;
      JogPins_polarity[READ_JOG_Z_POSITIVE] = positivePolarity;
      JogPins_polarity[READ_JOG_Z_NEGATIVE] = negativePolarity;
      return true;
    }

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name Attach Mpg Method
     * @{ */

    /**
     * @brief Attach virtual MPG device
     * @param _vMpg Reference to `MyVirtualMpg`
     * @note Only one of `MyVirtualMpg` and `MyVirtualEncoder` can be attached. 
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatMpg(MyVirtualMpg &_vMpg)
    {
      return attach_EcatMpg(&_vMpg);
    }
    
    /**
     * @brief Attach virtual MPG device
     * @param _vMpg Pointer to `MyVirtualMpg`
     * @note Only one of `MyVirtualMpg` and `MyVirtualEncoder` can be attached. 
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatMpg(MyVirtualMpg *_vMpg)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vMpg = _vMpg;
      vEnc = NULL;
      return true;
    }

    /**
     * @brief Attach virtual encoder device
     * @param _vEnc Reference to `MyVirtualEncoder`
     * @note Only one of `MyVirtualMpg` and `MyVirtualEncoder` can be attached. 
     * @return @c true if success, @c false otherwise
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatMpg(MyVirtualEncoder &_vEnc) 
    {
      return attach_EcatMpg(&_vEnc);
    }
    
    /**
     * @brief Attach virtual encoder device
     * @param _vEnc Pointer to `MyVirtualEncoder`
     * @return @c true if success, @c false otherwise
     * @note Only one of `MyVirtualMpg` and `MyVirtualEncoder` can be attached. 
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool attach_EcatMpg(MyVirtualEncoder *_vEnc)
    {
      if (!isValid()) return false;
      if (getMachineMode() != MachineOff) return false;
      vMpg = NULL;
      vEnc = _vEnc;
      return true;
    }

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name Basic Method
     * @{ */

    /**
     * @brief Switch the Machine object to MachineOn mode.
     * @details This overrides Machine::MachineOn() and implements the EtherCAT init and enable functions.
     * @note The loop time, callback, and all servo motors will be automatically set and started, 
     * and the system will switch to EtherCAT CSP (Cyclic Synchronous Position) mode.
     */
    void machineOn() override
    {
      int i, cT;
      if (!isValid()) return;
      if (getMachineMode() != MachineOff) return;

      cT = EcatMaster.__getCycleTime__();
      config_CustomActuators_CycleTime(cT);
      EcatMaster.stop();
      for (i = 0; i < MAX_AXIS; i++)
      {
        if (vServo[i] != NULL)
          servo[i] = (EthercatDevice_CiA402*)vServo[i]->getServoDevice();
        if (!isValidAxis(i)) continue;
        servo[i]->setDc(cT);
      }
      
      EcatMaster.detachCyclicCallback();
      EcatMaster.attachCyclicCallback(_EcatMachineCallback);
      EcatMaster.start(cT);
      for (i = 0; i < MAX_AXIS; i++)
      {
        if (!isValidAxis(i)) continue;
        servo[i]->setCiA402Mode(CIA402_CSP_MODE);
      }
      Machine::machineOn();
      for (i = 0; i < MAX_AXIS; i++)
      {
        if (!isValidAxis(i)) continue;
        servo[i]->enable();
      }
    }
    
    /**
     * @brief Switch the Machine object to MachineOff mode.
     * @details This overrides Machine::MachineOff() and implements the EtherCAT disable functions.
     */
    void machineOff() override
    {
      int i;
      if (!isValid()) return;
      if (getMachineMode() == MachineOff) return;
      for (i = 0; i < MAX_AXIS; i++)
      {
        if (!isValidAxis(i)) continue;
        servo[i]->disable();
      }
      Machine::machineOff();
    }

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /**
     * @internal Internal helper for home-related I/O operations.
     * @details This overrides Machine::homeIoHelper() and implements the Virtual Arduino digitalRead function.
     * @param cmd Home command
     * @return IO state or result
     * @note This method is typically used internally by EcatMachine.
     */
    int homeIoHelper(homeCommand_t cmd) override
    {
      if (cmd < 0 || cmd >= MAX_AXIS) return -1;
      if (!isValidAxis(cmd)) return -1;
      if (homePins[cmd] >= 0)
        return EVA.digitalRead(homePins[cmd]);
      else
        return Machine::homeIoHelper(cmd);
    }

    /**
     * @internal Internal helper for jog-related I/O operations.
     * @details This overrides Machine::jogIoHelper() and implements the Virtual Arduino digitalRead function.
     * @param cmd Jog command
     * @return IO state or result
     * @note This method is typically used internally by EcatMachine.
     */
    int jogIoHelper(jogCommand_t cmd) override
    {
      if (cmd < READ_JOG_X_POSITIVE || cmd > READ_JOG_Z_NEGATIVE) return -1;
      if (jogPins[cmd] >= 0)
        return EVA.digitalRead(jogPins[cmd]) == JogPins_polarity[cmd];
      else
        return Machine::jogIoHelper(cmd);
    }

    /**
     * @internal Internal helper for MPG-related I/O operations.
     * @details This overrides Machine::mpgIoHelper() and implements the Virtual Arduino MPG/Encoder function.
     * @param cmd MPG command
     * @return IO state or result
     * @note This method is typically used internally by EcatMachine.
     */
    unsigned long mpgIoHelper(mpgCommand_t cmd) override
    {
      switch (cmd)
      {
        case READ_MPG_COUNTER:
          if (vMpg)
            return (unsigned long)vMpg->readRaw();
          else if (vEnc)
            return vEnc->read();
        case READ_MPG_RANGE:
          if (vMpg)
            return UINT32_MAX;
          else if (vEnc)
            return vEnc->getRange();
      }
      return Machine::mpgIoHelper(cmd);
    }

  protected:
    
    /**
     * @internal Sets the target position for the specified axis.
     * @details This overrides Machine::setAxisPosition() and implements the set position function.
     * @param axis Axis index (e.g., 0 for @c AXIS_X, 1 for @c AXIS_Y, 2 for @c AXIS_Z).
     * @param pos Target position value in pulses/counts.
     * @note This method is typically used internally by EcatMachine.
     */
    void setAxisPosition(int axis, long pos) override
    {
      if (isValidAxis(axis))
      {
        // todo
        servo[axis]->setTargetPosition(pos);
      }
      else
        Machine::setAxisPosition(axis, pos);
    }

    /**
     * @internal Gets the actual position of the specified axis.
     * @details This overrides Machine::getAxisPosition() and implements the get position function.
     * @param axis Axis index (e.g., 0 for @c AXIS_X, 1 for @c AXIS_Y, 2 for @c AXIS_Z).
     * @return Current position value in pulses/counts.
     * @note This method is typically used internally by EcatMachine.
     */
    long getAxisPosition(int axis) override
    {
      if (isValidAxis(axis))
        return servo[axis]->getPositionActualValue();
      else
        return Machine::getAxisPosition(axis);
    }

    /**
     * @internal Used to check if a user has attached EcatServo.
     * @param axis Axis index (e.g., 0 for @c AXIS_X, 1 for @c AXIS_Y, 2 for @c AXIS_Z).
     * @return @c true if valid, @c false otherwise
     * @note This method is typically used internally by EcatMachine.
     */
    bool isValidAxis(int axis)
    {
      if (axis < 0 || axis >= MAX_AXIS)
        return false;
      return servo[axis] != NULL;
    }
    
  private:
    EthercatDevice_CiA402 *servo[MAX_AXIS];
    MyVirtualServo *vServo[MAX_AXIS];
    MyVirtualMpg *vMpg;
    MyVirtualEncoder *vEnc;

    int jogPins[MAX_AXIS + MAX_AXIS];
    bool jogPolarity;
    ioPolarity_t JogPins_polarity[MAX_AXIS + MAX_AXIS];
    
    int homePins[MAX_AXIS];
    unsigned long preMpgVal;
};

#endif