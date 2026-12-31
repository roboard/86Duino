/**
 * @file Motion86.h
 * @brief Main header file for Motion86 library.
 * @details DM&P Vortex86 Motion86 library
 * @ingroup group1
 * @author RoBoardGod
 * @copyright 
 * Copyright (c) 2019 RoBoardGod <roboardgod@dmp.com.tw>. All rights reserved.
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

#ifndef __MOTION86_H
#define __MOTION86_H

#include <Encoder.h>
#include "motion/MotInterface.h"


/**
 * @brief Defines the physical axis indices for the motion controller.
 */
enum machineAxis_t
{
    _MACHINE = -1,
    AXIS_X = 0, ///< X-axis index
    AXIS_Y = 1, ///< Y-axis index
    AXIS_Z = 2, ///< Z-axis index
    AXIS_U = 3, ///< U-axis index
    AXIS_V = 4, ///< V-axis index
    AXIS_W = 5, ///< W-axis index
    AXIS_A = 6, ///< A-axis index
    AXIS_B = 7, ///< B-axis index
    AXIS_C = 8, ///< C-axis index
};

/**
 * @brief Identifiers for axis groups (controller instances).
 * * This enum distinguishes between local hardware controllers and 
 * custom communication-based controllers.
 */
enum axisGroup_t
{
    MACHINE_UNUSED = -1,   ///< Will appear when MachineOn fails
    
    /* Local I/O Machines (Built-in) */
    MACHINE_0 = 0,         ///< Local Machine instance 0
    MACHINE_1 = 1,         ///< Local Machine instance 1
    MACHINE_2 = 2,         ///< Local Machine instance 2
    
    /* Custom Machines (User-defined via MotCustomDev) */
    CUSTOM_MACHINE_0 = 100, ///< Custom Machine instance 0 (e.g., EtherCAT/Modbus)
    CUSTOM_MACHINE_1 = 101, ///< Custom Machine instance 1 (e.g., EtherCAT/Modbus)
    CUSTOM_MACHINE_2 = 102, ///< Custom Machine instance 2 (e.g., EtherCAT/Modbus)
};

/**
 * @brief Logic polarity for I/O signals.
 */
enum ioPolarity_t
{
    ACTIVE_LOW  = 0, ///< Signal is active when voltage is low (Normally Closed)
    ACTIVE_HIGH = 1, ///< Signal is active when voltage is high (Normally Open)
};

/**
 * @brief Command types for reading Homing sensor signals.
 */
enum homeCommand_t
{
    READ_HOME_X = 0, ///< Read X-axis home sensor status
    READ_HOME_Y = 1, ///< Read Y-axis home sensor status
    READ_HOME_Z = 2, ///< Read Z-axis home sensor status
    READ_HOME_U = 3, ///< Read U-axis home sensor status
    READ_HOME_V = 4, ///< Read V-axis home sensor status
    READ_HOME_W = 5, ///< Read W-axis home sensor status
    READ_HOME_A = 6, ///< Read A-axis home sensor status
    READ_HOME_B = 7, ///< Read B-axis home sensor status
    READ_HOME_C = 8, ///< Read C-axis home sensor status
};

/**
 * @brief Command types for reading Manual Jog input signals.
 */
enum jogCommand_t
{
    READ_JOG_X_POSITIVE = 0,  ///< Read X+ jog signal status
    READ_JOG_X_NEGATIVE = 1,  ///< Read X- jog signal status
    READ_JOG_Y_POSITIVE = 2,  ///< Read Y+ jog signal status
    READ_JOG_Y_NEGATIVE = 3,  ///< Read Y- jog signal status
    READ_JOG_Z_POSITIVE = 4,  ///< Read Z+ jog signal status
    READ_JOG_Z_NEGATIVE = 5,  ///< Read Z- jog signal status
    READ_JOG_U_POSITIVE = 6,  ///< Read U+ jog signal status
    READ_JOG_U_NEGATIVE = 7,  ///< Read U- jog signal status
    READ_JOG_V_POSITIVE = 8,  ///< Read V+ jog signal status
    READ_JOG_V_NEGATIVE = 9,  ///< Read V- jog signal status
    READ_JOG_W_POSITIVE = 10, ///< Read W+ jog signal status
    READ_JOG_W_NEGATIVE = 11, ///< Read W- jog signal status
    READ_JOG_A_POSITIVE = 12, ///< Read A+ jog signal status
    READ_JOG_A_NEGATIVE = 13, ///< Read A- jog signal status
    READ_JOG_B_POSITIVE = 14, ///< Read B+ jog signal status
    READ_JOG_B_NEGATIVE = 15, ///< Read B- jog signal status
    READ_JOG_C_POSITIVE = 16, ///< Read C+ jog signal status
    READ_JOG_C_NEGATIVE = 17,  ///< Read C- jog signal status
};

/**
 * @brief Command types for reading Manual Pulse Generator (MPG) data.
 */
enum mpgCommand_t
{
    READ_MPG_COUNTER = 0, ///< Read raw MPG pulse counter value
    READ_MPG_RANGE   = 1  ///< Read MPG multiplier/scale setting (e.g., x1, x10, x100)
};


/**
 * @brief Motion controller class for DM&P Vortex86 platform.
 *
 * Provides high-level motion control API for multi-axis machines.
 * @note All methods require the machine to be valid and in the correct mode unless otherwise specified.
 */
class Machine : public IMotCB, public IKinematicsCB
{
  public:
    /**
     * @brief Construct a new Machine object.
     * @param axis_group Axis group to assign (default: @c MACHINE_0)
     * @note Only one Machine instance per axis group is allowed.
     * @note If using a CustomMachine, ensure the corresponding CustomMachine implementation is properly linked.
     */
    Machine(axisGroup_t axis_group = MACHINE_0);

    /**
     * @brief Construct a new Machine object (int overload).
     * @param axis_group Axis group as integer (will be cast to axisGroup_t)
     * @note axisGroup_t map:
     * | Constant            | Value | Description      |
     * | :------------------ | :---: | :--------------- |
     * | @c MACHINE_0        | 0     | Local Machine 0  |
     * | @c MACHINE_1        | 1     | Local Machine 1  |
     * | @c MACHINE_2        | 2     | Local Machine 2  |
     * | @c CUSTOM_MACHINE_0 | 100   | Custom Machine 0 |
     * | @c CUSTOM_MACHINE_1 | 101   | Custom Machine 1 |
     * | @c CUSTOM_MACHINE_2 | 102   | Custom Machine 2 |
     * 
     * @note Only one Machine instance per axis group is allowed.
     * @note If using a CustomMachine, ensure the corresponding CustomMachine implementation is properly linked.
     */
    Machine(int axis_group) : Machine((axisGroup_t)axis_group) {}

    /**
     * @brief Destroy the Machine object and release resources.
     * @note The destructor can be overridden by custom plugin.
     */
    virtual ~Machine();

    /* -------------------------------------------------------------------------------------- */
    /** @name Basic Method
     * @{ */

    /**
     * @brief Switch the Machine object to MachineOn mode.
     * @details You must enter MachineOn mode before you can use any motion control-related methods. You cannot configure config-related methods after you enter MachineOn mode.
     * @note This API can be overridden by a custom plugin to customize the initialization and startup behavior of machineOn.
     */
    virtual void machineOn();

    /**
     * @brief Switch the Machine object to MachineOff mode.
     * @details You must enter MachineOn mode before you can use any motion control-related methods. You cannot configure config-related methods after you enter MachineOn mode.
     * @note This API can be overridden by a custom plugin to customize the release and shutdown behavior during machineOff.
     */
    virtual void machineOff();

    /**
     * @brief Enter a G-Code command to control the Machine.
     * @details Motion86 supports the following G-Codes:
     * @details Please refer to [G-code Command Reference Table](@ref gcode_ref)
     * @param cmd The G-Code string to be sent.
     * @return @c true on success, @c false if not allowed
     */
    bool gcode(char *cmd);

    /**
     * 
     * @brief Returns the Machine to the home position.
     * @note If config_HomePins is configured, the machine moves in the negative direction of the X, Y, and Z axes until it touches the limit switch and sets that position as the home point.
     * @note If config_HomePins is not configured, the machine will take the current position as the home point.
     */
    void home();

    /**
     * @brief Causes an emergency stop of the Machine and clears all controls and planning.
     */
    void stop();

    /**
     * @brief When the Machine is in an emergency stop state, all controls and planning are cleared, and the Machine will not accept any commands until the emergency stop state is cleared.
     */
    void emgStop();

    /**
     * @brief Clear the emergency stop state of the Machine.
     */
    void clearEMGStop();

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name Write Configuration
     * @{ */

    /**
     * @brief Set the maximum speed for the machine to move.
     * @param axis The axis you want to set the maximum speed for, either @c AXIS_X , @c AXIS_Y or @c AXIS_Z .
     * @param max_feedrate_mps The maximum feedrate of the machine in the specified axis, in mm per second.
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_MaxVelocity(machineAxis_t axis, double max_feedrate_mps);

    /**
     * @brief Set the maximum acceleration for the machine to move.
     * @param max_acc The maximum feed acceleration of the machine in the specified axis, in mm per second^2.
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_MaxAcc(double max_acc);

    /**
     * @brief Set the maximum acceleration for the machine to move.
     * @param axis the axis of motion you want to set, can be @c AXIS_X , @c AXIS_Y or @c AXIS_Z .
     * @param max_acc The maximum feed acceleration of the machine in the specified axis, in mm per second^2.
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_MaxMotorAcc(machineAxis_t axis, double max_acc);

    /**
     * @brief Set the maximum Jerk for the machine to move.
     * @param axis the axis of motion you want to set, can be @c AXIS_X , @c AXIS_Y or @c AXIS_Z .
     * @param max_jerk The maximum jerk of the machine in the specified axis.
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_MaxJerk(machineAxis_t axis, double max_jerk);

    /**
     * @brief Set the delay time before the machine starts moving.
     * @param ms Delay time(ms).
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_StartUpDelay(int ms);

    /**
     * @brief Set the software limit range for the machine motion.
     * @param axis The axis to set the limit of the software, @c AXIS_X , @c AXIS_Y or @c AXIS_Z .
     * @param min Set the minimum position of the software for the axis, the unit depends on the PPU, usually is mm.
     * @param max Set the maximum position of the software for the axis, the unit depends on the PPU, usually in mm.
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_PosLimit(machineAxis_t axis, double min, double max);

    /**
     * @brief Set Pulses per Unit (PPU), this unit determines the distance the machine moves per unit of movement, 
     * i.e., how many pulses per unit of movement are required. For example, 80 pulses/mm.
     * @param axis the axis of motion you want to set, can be @c AXIS_X , @c AXIS_Y or @c AXIS_Z .
     * @param steps_per_mm the number of pulses to be output for the single motion distance of the axis, which is defined as pulses/mm.
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_PPU(machineAxis_t axis, double steps_per_mm);

    /**
     * @brief Reverse the direction of movement of the motion axis.
     * @param axis the axis of motion you want to set, can be @c AXIS_X , @c AXIS_Y or @c AXIS_Z .
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_ReverseDirection(machineAxis_t axis);

    /**
     * @brief Set the maximum speed of the machine output pulse.
     * @param pfhz The speed of the machine pulse output in pulses/s (HZ).
     * @return @c true on success, @c false if invalid state
     * @note This method only works on the local machine.
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_MaxPulseSpeed(int pfhz);

    /**
     * @brief Set the control mode of the Servo Module.
     * @param axis To set the axis of the control mode, you can set @c AXIS_X , @c AXIS_Y , @c AXIS_Z .
     * @param mode The control mode set for the machine in the specified axis.
     * @return @c true on success, @c false if invalid state
     * @note pulseMode_t options:
     * | Constant           | Value | Description |
     * | :----------------- | :---: | :---------- |
     * | @c MODE_STEP_DIR   | 0     | Step (Pulse) and Direction mode |
     * | @c MODE_CWCCW      | 1     | Clockwise and Counter-Clockwise pulses |
     * | @c MODE_AB_PHASE   | 2     | A/B Phase quadrature signal |
     * | @c MODE_CAPTURE    | 3     | Position capture mode |
     * | @c MODE_SSI        | 4     | Synchronous Serial Interface (Continuous mode, no interrupt) |
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
     bool config_PulseMode(machineAxis_t axis, pulseMode_t mode); 
 
     /**
     * @brief Set the pin of the hardware limit switch of the machine to define the Home point of the machine.
     * @param xLimit The pin of the hardware limit switch corresponding to the x axes of the machine.
     * @param yLimit The pin of the hardware limit switch corresponding to the y axes of the machine.
     * @param zLimit The pin of the hardware limit switch corresponding to the z axes of the machine.
     * @return @c true on success, @c false if invalid state
     * @note xLimit/yLimit/zLimit correspond to @c AXIS_X , @c AXIS_Y , @c AXIS_Z .
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_HomePins(int xLimit, int yLimit, int zLimit);

    /**
     * @brief Set the default feed rate of the machine.
     * @param feedrate The preset feedrate of each axis of the machine.
     * @note Only positive values are accepted.
     */
    void setDefaultFeedrate(double feedrate);

    /**
     * @brief A single parameter that sets the speed of x, y, and z axes of the machine to return to the Home point as feedrate.
     * @param feedrate A single parameter that sets the speed of x, y, and z axes of the machine to return to the Home point as feedrate.
     */
    void setHomeSpeed(double feedrate);

    /**
     * @brief A single parameter that sets the speed of x, y, and z axes of the machine to return to the Home point as feedrate.
     * @param xFeedrate set the speed of x axes to return to the Home point.
     * @param yFeedrate set the speed of y axes to return to the Home point.
     * @param zFeedrate set the speed of z axes to return to the Home point.
     */
    void setHomeSpeed(double xFeedrate, double yFeedrate, double zFeedrate);

    /**
     * @brief Plan the movement in relative increments.
     */
    void setRelative();

    /**
     * @brief The home point is used as the base, and absolute coordinates are used to plan the movement.
     */
    void setAbsolute();

    /**
     * @brief Select the active work coordinate system (same as G54 ~ G59).
     * @param wcs work coordinate system number, 1 ~ 6 for G54 ~ G59.
     * @return Return @c true if the command was accepted.
     */
    bool selectWorkCoord(int wcs);

    /**
     * @brief Get the active work coordinate system.
     * @note Reflects the commands already parsed, which may be ahead of the executing motion.
     * @return Return 1 ~ 6 for G54 ~ G59.
     */
    int getWorkCoord();

    /**
     * @brief Set the offset of a work coordinate system from the machine origin (same as G10 L2).
     * @details The offset is kept until it is changed again; home() does not clear it.
     * @param wcs work coordinate system number, 1 ~ 6 for G54 ~ G59.
     * @param x Offset of the X axis.
     * @param y Offset of the Y axis.
     * @param z Offset of the Z axis.
     * @return Return @c true if the command was accepted.
     */
    bool setWorkOffset(int wcs, double x, double y, double z);

    /**
     * @brief Get the offset of a work coordinate system from the machine origin.
     * @param wcs work coordinate system number, 1 ~ 6 for G54 ~ G59.
     * @param[out] x Directly use the reference to get the X axis offset.
     * @param[out] y Directly use the reference to get the Y axis offset.
     * @param[out] z Directly use the reference to get the Z axis offset.
     */
    void getWorkOffset(int wcs, double &x, double &y, double &z);

    /**
     * @brief Open the software limit.
     */
    void enableSoftLimit();

    /**
     * @brief Close the software limits.
     */
    void disableSoftLimit();

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name Read Configuration
     * @{ */

    /**
     * @brief Get the maximum speed limit of the specified axis.
     * @param axis the axis of motion to get the maximum speed, @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @return Return the maximum movement speed of the motion axis.
     */
    double getMaxVelocity(machineAxis_t axis);

    /**
     * @brief Obtain the maximum acceleration limit of the machine.
     * @return Return the maximum acceleration of the machine.
     */
    double getMaxAcc();

    /**
     * @brief Get the PPU value of the machine in the specified axis.
     * @param axis is the motion axis of the PPU, it can be @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @return Return the PPU value of the motion axis.
     */
    double getPPU(machineAxis_t axis);

    /**
     * @brief Get the position of the machine in the workspace.
     * @note The position is in program coordinates, i.e. the machine position minus the active work coordinate (G54 ~ G59) and G92 offsets.
     * @param axis the motion axis to get the position, it can be @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @return return the position of the motion axis.
     */
    double getActualPos(machineAxis_t axis);

    /**
     * @brief Get the position of the machine in the workspace.
     * @note The position is in program coordinates, i.e. the machine position minus the active work coordinate (G54 ~ G59) and G92 offsets.
     * @param[out] x Directly use the reference to get the X axis position.
     * @param[out] y Directly use the reference to get the Y axis position.
     * @param[out] z Directly use the reference to get the Z axis position.
     */
    void getActualPos(double &x, double &y, double &z);

    /**
     * @brief Get the position of the machine in machine coordinates.
     * @details Machine coordinates are defined by home() and are not affected by G92. Soft limits are checked in machine coordinates.
     * @param axis the motion axis to get the position, it can be @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @return return the position of the motion axis.
     */
    double getMachinePos(machineAxis_t axis);

    /**
     * @brief Get the position of the machine in machine coordinates.
     * @details Machine coordinates are defined by home() and are not affected by G92. Soft limits are checked in machine coordinates.
     * @param[out] x Directly use the reference to get the X axis position.
     * @param[out] y Directly use the reference to get the Y axis position.
     * @param[out] z Directly use the reference to get the Z axis position.
     */
    void getMachinePos(double &x, double &y, double &z);

    /**
     * @brief Set the machine position of all axes, e.g. the pose computed by forward kinematics from the encoder feedback.
     * @details Intended for kinematics / servo plugins: call once after machineOn() so the planner starts from the actual pose.
     * The G92 offsets are cleared, the work coordinate offsets (G54 ~ G59) are kept.
     * Inverse kinematics is seeded with the current actuator position, so the branch the machine is in is kept.
     * @param pos Machine position of every axis, an array of @c MAX_AXIS elements.
     * @return @c false if the machine is invalid, not MachineOn, moving, an attached EGear slave, or inverse kinematics fails.
     * Nothing is changed when it fails.
     * @note If an EGear slave is attached, the slave position is set to pos * EGear ratio.
     */
    bool setMachinePos(double *pos);

    /**
     * @brief Obtain the Servo Module control mode for the machine in the specified axis.
     * @param axis is the motion axis that you want to get the Servo Module control mode, @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @return The control mode set for the machine in the specified axis.
     * @note pulseMode_t options:
     * | Constant           | Value | Description |
     * | :----------------- | :---: | :---------- |
     * | @c MODE_STEP_DIR   | 0     | Step (Pulse) and Direction mode |
     * | @c MODE_CWCCW      | 1     | Clockwise and Counter-Clockwise pulses |
     * | @c MODE_AB_PHASE   | 2     | A/B Phase quadrature signal |
     * | @c MODE_CAPTURE    | 3     | Position capture mode |
     * | @c MODE_SSI        | 4     | Synchronous Serial Interface (Continuous mode, no interrupt) |
     */
    pulseMode_t getPulseMode(machineAxis_t axis);

    int getStepCount();

    /**
     * @brief How much space is used in the block buffer.
     * @details block buffer size is 1024.
     * @return block buffer How much space has been used.
     */
    int getBlockCount();

    /**
     * @brief How much space is left in the block buffer.
     * @details block buffer size is 1024.
     * @return Return how much space is left in block buffer.
     */
    int getFreeBlockCount();

    /**
     * @brief How much space is used in the command buffer.
     * @details command buffer size is 256kb.
     * @return command buffer How much space has been used.
     */
    int getCmdCount();

    /**
     * @brief How much space is left in the command buffer.
     * @details command buffer size is 256kb.
     * @return Return how much space is left in command buffer.
     */
    int getFreeCmdCount();

    /**
     * @brief Whether the machine is set to move in the reverse direction in the specified axis.
     * @param axis is the axis of motion to get information, can be @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @return 
     * * true: The axis is reverse motion.
     * * false: The axis is not reversed. Or the setting is wrong, which means the machine does not exist or the setting is done after the machine is started.
     */
    bool isDirectionReversed(machineAxis_t axis);

    /**
     * @brief Whether the machine is in motion.
     * @return 
     * * true: The machine is moving.
     * * false: The machine is not moving. Or the setting is wrong, which means the machine does not exist or was set after the machine was started.
     */
    bool isMoving();

    /**
     * @brief Whether the machine exists and was created successfully.
     * @return 
     * * true: The machine exists and was created successfully.
     * * false: The machine does not exist or failed to be created.
     */
    bool isValid();

    /**
     * @brief Whether the machine is currently driven by another machine as an EGear slave.
     * @details While attached, the slave follows its master only: gcode(), line(), arc(), home(),
     * jog / MPG and feedrateOverride() are rejected on the slave. stop() / emgStop() and position reading still work.
     * @return
     * * true: The machine is an attached EGear slave.
     * * false: Otherwise.
     */
    bool isEGearSlave();

    /**
     * @brief Whether command buffer is full or not.
     * @details size of this command buffer is 1024.
     * @return 
     * * true: The buffer is full.
     * * false: The buffer has space left.
     */
    bool isCmdBufferFull();

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name Basic Control
     * @{ */

    /**
     * @brief Linear motion at feed rate to the target point.
     * @details Please refer to [the motion method explanation page](@ref motion_methods) for more information on the various motion methods.
     * @param x Target X coordinates.
     * @param y Target Y coordinates.
     * @param z Target Z coordinates.
     * @param feedrate Feed rate, the last recorded feed rate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     */
    bool line(double x, double y, double z, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the Z-axis, where the circular motion occurs.
     * @details This method uses two different ways to control the arc path depending on the input parameters:
     * * Center mode – i.e., the center of the circle is given with the end point position to calculate the path of the arc.
     * * Radius mode – i.e., the radius and the end position are given to calculate the path of the arc.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cX The center X coordinate of the circle in center mode.
     * @param cY The center Y coordinate of the circle in center mode.
     * @param dstX Target X coordinate.
     * @param dstY Target Y coordinate.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     * @warning Note that either arc motion method may result in the target not being on the circle due to parameter setting error, which will cause the machine to have unintended motion.
     */
    bool arcXY(double cX, double cY, double dstX, double dstY, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the Z-axis, where the circular motion occurs.
     * @details This method uses two different ways to control the arc path depending on the input parameters:
     * * Center mode – i.e., the center of the circle is given with the end point position to calculate the path of the arc.
     * * Radius mode – i.e., the radius and the end position are given to calculate the path of the arc.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param r The radius of the circle in radius mode.
     * @param dstX The center X coordinate of the circle in center mode.
     * @param dstY the center Y coordinate of the circle in center mode.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     * @warning Note that either arc motion method may result in the target not being on the circle due to parameter setting error, which will cause the machine to have unintended motion.
     */
    bool arcXY(double r, double dstX, double dstY, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the Y-axis, where the circular motion occurs.
     * @details This method uses two different ways to control the arc path depending on the input parameters:
     * * Center mode – i.e., the center of the circle is given with the end point position to calculate the path of the arc.
     * * Radius mode – i.e., the radius and the end position are given to calculate the path of the arc.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cX The center X coordinate of the circle in center mode.
     * @param cZ The center Z coordinate of the circle in center mode.
     * @param dstX Target X coordinate.
     * @param dstZ Target Z coordinate.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     * @warning Note that either arc motion method may result in the target not being on the circle due to parameter setting error, which will cause the machine to have unintended motion.
     */
    bool arcXZ(double cX, double cZ, double dstX, double dstZ, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the Y-axis, where the circular motion occurs.
     * @details This method uses two different ways to control the arc path depending on the input parameters:
     * * Center mode – i.e., the center of the circle is given with the end point position to calculate the path of the arc.
     * * Radius mode – i.e., the radius and the end position are given to calculate the path of the arc.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param r The radius of the circle in radius mode.
     * @param dstX Target X coordinate.
     * @param dstZ Target Z coordinate.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     * @warning Note that either arc motion method may result in the target not being on the circle due to parameter setting error, which will cause the machine to have unintended motion.
     */
    bool arcXZ(double r, double dstX, double dstZ, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the X-axis, where the circular motion occurs.
     * @details This method uses two different ways to control the arc path depending on the input parameters:
     * * Center mode – i.e., the center of the circle is given with the end point position to calculate the path of the arc.
     * * Radius mode – i.e., the radius and the end position are given to calculate the path of the arc.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cY The center Y coordinate of the circle in center mode.
     * @param cZ The center Z coordinate of the circle in center mode.
     * @param dstY Target Y coordinate.
     * @param dstZ Target Z coordinate.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     * @warning Note that either arc motion method may result in the target not being on the circle due to parameter setting error, which will cause the machine to have unintended motion.
     */
    bool arcYZ(double cY, double cZ, double dstY, double dstZ, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the X-axis, where the circular motion occurs.
     * @details This method uses two different ways to control the arc path depending on the input parameters:
     * * Center mode – i.e., the center of the circle is given with the end point position to calculate the path of the arc.
     * * Radius mode – i.e., the radius and the end position are given to calculate the path of the arc.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param r The radius of the circle in radius mode.
     * @param dstY Target Y coordinate.
     * @param dstZ Target Z coordinate.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     * @warning Note that either arc motion method may result in the target not being on the circle due to parameter setting error, which will cause the machine to have unintended motion.
     */
    bool arcYZ(double r, double dstY, double dstZ, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the Z-axis, where the circular motion occurs.
     * @details This method uses the circle center mode to control the arc path and uses the positive and negative values of the rotation angle to select clockwise or counterclockwise.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cX The center X coordinate in center mode.
     * @param cY The center Y coordinate in center mode.
     * @param theta The angle to be rotated, positive value is used when clockwise, negative value is used when counterclockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     * @warning Note that either arc motion method may result in the target not being on the circle due to parameter setting error, which will cause the machine to have unintended motion.
     */
    bool arcXY_Theta(double cX, double cY, double theta, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the Y-axis, where the circular motion occurs.
     * @details This method uses the circle center mode to control the arc path and uses the positive and negative values of the rotation angle to select clockwise or counterclockwise.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cX The center X coordinate in center mode.
     * @param cZ The center Z coordinate in center mode.
     * @param theta The angle to be rotated, positive value is used when clockwise, negative value is used when counterclockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     * @warning Note that either arc motion method may result in the target not being on the circle due to parameter setting error, which will cause the machine to have unintended motion.
     */
    bool arcXZ_Theta(double cX, double cZ, double theta, double feedrate = -1.0);

    /**
     * @brief Use clockwise arcs or counterclockwise arcs to draw a circle. The direction is viewed from the positive direction of the X-axis, where the circular motion occurs.
     * @details This method uses the circle center mode to control the arc path and uses the positive and negative values of the rotation angle to select clockwise or counterclockwise.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cY The center Y coordinate in center mode.
     * @param cZ The center Z coordinate in center mode.
     * @param theta The angle to be rotated, positive value is used when clockwise, negative value is used when counterclockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     */
    bool arcYZ_Theta(double cY, double cZ, double theta, double feedrate = -1.0);

    /**
     * @brief Use clockwise arc or counterclockwise to draw a complete circle. The direction is viewed from the positive direction of the Z-axis, where the circular motion occurs.
     * @details This method uses a circular pattern to control the path of the arc, and because it is a complete circular motion, the target position will return to the starting position.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cX The center X coordinate in center mode.
     * @param cY The center Y coordinate in center mode.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     */
    bool circleXY(double cX, double cY, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arc or counterclockwise to draw a complete circle. The direction is viewed from the positive direction of the Y-axis, where the circular motion occurs.
     * @details This method uses a circular pattern to control the path of the arc, and because it is a complete circular motion, the target position will return to the starting position.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cX The center X coordinate in center mode.
     * @param cZ The center Z coordinate in center mode.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     */
    bool circleXZ(double cX, double cZ, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arc or counterclockwise to draw a complete circle. The direction is viewed from the positive direction of the X-axis, where the circular motion occurs.
     * @details This method uses a circular pattern to control the path of the arc, and because it is a complete circular motion, the target position will return to the starting position.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cY The center Y coordinate in center mode.
     * @param cZ The center Z coordinate in center mode.
     * @param revDir Reversing direction, use @c true when counterclockwise, use @c false when clockwise, default is clockwise.
     * @param feedrate Feedrate, the last recorded feedrate will be used when no parameter is passed.
     * @return @c true on success, @c false if not allowed
     */
    bool circleYZ(double cY, double cZ, bool revDir = false, double feedrate = -1.0);

    /**
     * @brief Use clockwise arc or counterclockwise to draw the spiral. The direction is viewed from the positive direction of the Z-axis where the circular motion occurs.
     * @details This method uses the circle center pattern to control the helix path and uses the positive and negative values of the rotation angle to select clockwise or counterclockwise.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cX The center X coordinate in center mode.
     * @param cY The center Y coordinate in center mode.
     * @param dstZ The target Z coordinate, i.e., the axis is moved to the target coordinate together with the arc motion.
     * @param theta The angle to be rotated, use positive value when clockwise, use negative value when counterclockwise.
     * @param feedrate The feedrate of the last recorded feedrate will be used when the parameter is not passed.
     * @return @c true on success, @c false if not allowed
     */
    bool helicalXY(double cX, double cY, double dstZ, double theta, double feedrate = -1.0);

    /**
     * @brief Use clockwise arc or counterclockwise to draw the spiral. The direction is viewed from the positive direction of the Y-axis where the circular motion occurs.
     * @details This method uses the circle center pattern to control the helix path and uses the positive and negative values of the rotation angle to select clockwise or counterclockwise.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cX The center X coordinate in center mode.
     * @param cZ The center Z coordinate in center mode.
     * @param dstY The target Y coordinate, i.e., the axis is moved to the target coordinate together with the arc motion.
     * @param theta The angle to be rotated, use positive value when clockwise, use negative value when counterclockwise.
     * @param feedrate The feedrate of the last recorded feedrate will be used when the parameter is not passed.
     * @return @c true on success, @c false if not allowed
     */
    bool helicalXZ(double cX, double cZ, double dstY, double theta, double feedrate = -1.0);

    /**
     * @brief Use clockwise arc or counterclockwise to draw the spiral. The direction is viewed from the positive direction of the X-axis where the circular motion occurs.
     * @details This method uses the circle center pattern to control the helix path and uses the positive and negative values of the rotation angle to select clockwise or counterclockwise.
     * @details For more information about the various motion methods, please refer to [the Motion Method Explanation page](@ref motion_methods).
     * @param cY The center Y coordinate in center mode.
     * @param cZ The center Z coordinate in center mode.
     * @param dstX The target X coordinate, i.e., the axis is moved to the target coordinate together with the arc motion.
     * @param theta The angle to be rotated, use positive value when clockwise, use negative value when counterclockwise.
     * @param feedrate The feedrate of the last recorded feedrate will be used when the parameter is not passed.
     * @return @c true on success, @c false if not allowed
     */
    bool helicalYZ(double cY, double cZ, double dstX, double theta, double feedrate = -1.0);

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name JOG / MPG Control
     * @{ */
    /**
     * @brief Jog mode is enabled, in which the Machine can do no other motion control, but can only be controlled using a drop-down switch connected outside the specified footprint.
     * @details The Jog mode is divided into the following two control behaviors.
     * @details Jog mode – press the switch (pull down) after the start of the movement, until the release (pull up) and then stop.
     * @details incJog mode – the switch is moved a unit distance by tapping it, and the distance can be set using setJogOffset().
     * @param incJog whether to enable incJog mode, default is @c false.
     */
    void beginJog(bool incJog = false);

    /**
     * @brief Jog mode is enabled, in which the Machine can do no other motion control, but can only be controlled using a drop-down switch connected outside the specified footprint.
     * @details The Jog mode is divided into the following two control behaviors.
     * @details Jog mode – press the switch (pull down) after the start of the movement, until the release (pull up) and then stop.
     * @details incJog mode – the switch is moved a unit distance by tapping it, and the distance can be set using setJogOffset().
     * @param pX Pin pin position corresponding to the positive direction of X-axis.
     * @param nX Pin pin position corresponding to the negative direction of X-axis.
     * @param pY Pin pin position corresponding to the positive direction of Y-axis.
     * @param nY Pin pin position corresponding to the negative direction of Y-axis.
     * @param pZ Pin pin position corresponding to the positive direction of Z-axis.
     * @param nZ Pin pin position corresponding to the negative direction of Z-axis.
     * @param incJog whether to enable incJog mode, default is @c false.
     * @param polarity Pin polarity, default is @c ACTIVE_HIGH.
     */
    void beginJog(int pX, int nX, int pY, int nY, int pZ, int nZ, bool incJog = false, ioPolarity_t polarity = ACTIVE_HIGH);

    /**
     * @brief End Jog mode and return to normal mode.
     */
    void endJog();

    /**
     * @brief Set the feed rate in Jog / incJog mode.
     * @param feedrate Feedrate.
     */
    void setJogSpeed(double feedrate);

    /**
     * @brief Set the distance to trigger the movement in incJog mode.
     * @param incPerMM How many millimeters to move per trigger.
     */
    void setJogOffset(double incPerMM);

    /**
     * @brief Corresponding pin positions for each axis.
     * @param pX Pin pin position corresponding to the positive direction of X-axis.
     * @param nX Pin pin position corresponding to the negative direction of X-axis.
     * @param pY Pin pin position corresponding to the positive direction of Y-axis.
     * @param nY Pin pin position corresponding to the negative direction of Y-axis.
     * @param pZ Pin pin position corresponding to the positive direction of Z-axis.
     * @param nZ Pin pin position corresponding to the negative direction of Z-axis.
     * @param polarity Pin polarity, default is @c ACTIVE_HIGH.
     */
    void setJogPins(int pX, int nX, int pY, int nY, int pZ, int nZ, ioPolarity_t polarity = ACTIVE_HIGH);

    /**
     * @brief Enable MPG mode, in this mode, the Machine can not do other motion control, 
     * @details only use the Encoder’s read back value and move the corresponding output axis according to the amount of change.
     */
    void beginMpg();

    /**
     * @brief Enable MPG mode, in this mode, the Machine can not do other motion control, 
     * @param encoder Is Encoder object.
     */
    void beginMpg(Encoder &encoder);

    /**
     * @brief End MPG mode and return to normal mode.
     */
    void endMpg();

    /**
     * @brief Enable MPG mode.
     */
    void setMpgOn();

    /**
     * @brief Disable MPG mode.
     */
    void setMpgOff();

    /**
     * @brief Set the feed rate in MPG mode.
     * @param feedrate Feedrate.
     */
    void setMpgSpeed(double feedrate);

    /**
     * @brief Set the corresponding output axis in MPG mode.
     * @param axis the corresponding output axis, can be @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     */
    void setMpgAxis(machineAxis_t axis);

    /**
     * @brief Set the Encoder change amount and distance multiplier in MPG mode.
     * @param rate the rate of Encoder change and distance, the value should be greater than 0.
     */
    void setMpgRatio(double rate);

    /**
     * @brief Get the target position of the machine in JOG / MPG mode.
     * @param axis the motion axis to get the position, it can be @c AXIS_X, @c AXIS_Y or @c AXIS_Z .
     * @return Return the position of the motion axis.
     */
    double getJogPos(machineAxis_t axis);

    /**
     * @brief Get the target position of the machine in JOG / MPG mode.
     * @param x Directly use the reference to get the X axis position.
     * @param y Directly use the reference to get the Y axis position.
     * @param z Directly use the reference to get the Z axis position.
     */
    void getJogPos(double &x, double &y, double &z);

    /** @} */
    /* -------------------------------------------------------------------------------------- */
    
    /* -------------------------------------------------------------------------------------- */
    /** @name Feedrate Override
     * @{ */

    /**
     * @brief Overwrite and recalculate the feed rate of the unexecuted blocks in the buffer.
     * @param ratio The ratio of feed rate override, the ratio should be greater than 0.
     */
    void feedrateOverride(double ratio);

    /**
     * @brief The feed rate overwrite ratio is obtained.
     * @return Feed rate overwrite ratio. (1.0 = 100%)
     */
    double getFeedrateOverride();

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    
    /* -------------------------------------------------------------------------------------- */
    /** @name Axis Following (Electronic Gear)
     * @{ */

    /**
     * @brief This function allows you to set the electronic gear ratio for axis following. 
     * @details When enabled, the target machine will follow the coordinate axis according to the electronic gear ratio.
     * @param target A Machine object, the target machine that will follow the coordinate axis according to the electronic gear ratio.
     * @param xRatio The electronic gear ratio for the X-axis.
     * @param yRatio The electronic gear ratio for the Y-axis.
     * @param zRatio The electronic gear ratio for the Z-axis.
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_EGearSlave(Machine &target, double xRatio, double yRatio, double zRatio);

    
    bool config_EGearSlave(axisGroup_t axis_group, double xRatio, double yRatio, double zRatio);

    /** @} */
    /* -------------------------------------------------------------------------------------- */

    /* -------------------------------------------------------------------------------------- */
    /** @name Calculation Tools
     * @{ */

    /**
     * @brief Compute steps per mm for belt drive.
     * @details The parameters need to measure the belt pitch and the number of teeth of the gears, as follows.
     * @image html computePPU_Belt.png "Schematic diagram" width=600px
     * @param pulses_per_revolution The number of pulses that the 86Duino needs to hit to make one revolution of the stepper motor.
     * @param belt_pitch The belt pitch in millimeters.
     * @param pulley_tooth_count The number of teeth of the gears that rotate synchronously with the stepper motor.
     * @return The PPU (Pulse per Unit) after the return calculation.
     */
    double computePPU_Belt(double pulses_per_revolution, double belt_pitch, double pulley_tooth_count);

    /**
     * @brief Compute steps per mm for lead screw drive.
     * @details The parameters need to be measured in the ratio of the guide screw pitch to the gearbox gears, as follows.
     * @image html computePPU_LeadScrew.png "Schematic diagram" width=600px
     * @param pulses_per_revolution The number of pulses that the 86Duino needs to hit to make one revolution of the stepper motor.
     * @param leadscrew_pitch The pitch of the leadscrew.
     * @param gear_ratio Gear ratio of the gearbox. The value of gear_ratio is the number of output gear teeth / number of input gear teeth, i.e., gear_ratio = Toutput / Tinput.
     * @return The PPU (Pulse per Unit) after the return calculation.
     */
    double computePPU_LeadScrew(double pulses_per_revolution, double leadscrew_pitch, double gear_ratio);

    /** @} */
    /* -------------------------------------------------------------------------------------- */


    /* -------------------------------------------------------------------------------------- */
    /** @name Custom Machine Tools
     * @{ */

    /**
     * @brief Set callback for home controller.
     * @details After setting this callback, the callback will be used to access when using the home function.
     * @details You can refer to the following examples to implement callbacks:
     * @snippet ReadGcodeFile_Ethercat.ino HomeCommand_Example
     * @details Please refer to @ref Custom_Machine for more information.
     * @param cb Callback function pointer (optional, default NULL)
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_HomeController_Callback(int (*cb)(homeCommand_t) = NULL);

    /**
     * @brief Set callback for jog controller.
     * @details After setting this callback, the callback will be used to access when using the jog function.
     * @details You can refer to the following examples to implement callbacks:
     * @snippet JogControl_Ethercat.ino JogCommand_Example
     * @details Please refer to @ref Custom_Machine for more information.
     * @param cb Callback function pointer (optional, default NULL)
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_JogController_Callback(int (*cb)(jogCommand_t) = NULL);

    /**
     * @brief Set callback for MPG controller.
     * @details After setting this callback, the callback will be used to access when using the mpg function.
     * @details You can refer to the following examples to implement callbacks:
     * @snippet MpgControl_Ethercat.ino MpgCommand_Example
     * @details Please refer to @ref Custom_Machine for more information.
     * @param cb Callback function pointer (optional, default NULL)
     * @return @c true on success, @c false if invalid state
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     */
    bool config_MpgController_Callback(unsigned long (*cb)(mpgCommand_t) = NULL);

    /**
     * @brief Set custom actuator callbacks for set/get axis position.
     * @details After setting this callback, the callback will be used to access when controlling the Machine.
     * @details You can refer to the following examples to implement callbacks:
     * @snippet BasicMove_Ethercat.ino CustomActuator_Example
     * @details Please refer to @ref Custom_Machine for more information.
     * @param setCB Callback function to set axis position:
     * - **Param 1 (int)**: Axis index (e.g., 0 for @c AXIS_X, 1 for @c AXIS_Y, 2 for @c AXIS_Z).
     * - **Param 2 (long)**: Target position value in pulses/counts.
     * @param getCB Callback function to get current axis position:
     * - **Param 1 (int)**: Axis index (e.g., 0 for @c AXIS_X, 1 for @c AXIS_Y, 2 for @c AXIS_Z).
     * - **Return (long)**: Current position value in pulses/counts.
     * @return @c true on success, @c false if invalid state or not a CustomMachine
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     * @note CustomActuators need to be used with updateAxes(). You must call updateAxes() at a fixed cycle time to ensure stable machine operation.
     */
    bool config_CustomActuators_Callbacks(void (*setCB)(int, long), long (*getCB)(int));

    bool config_CustomKinematics_Callbacks(bool (*ikCB)(double *, double *, double *), 
                                           bool (*fkCB)(double *, double *), 
                                           double (*jfCB)(double *, double *) = NULL);
    /**
     * @brief Set custom actuator cycle time.
     * @details Please refer to @ref Custom_Machine for more information.
     * @param period Cycle period in µs
     * @return @c true on success, @c false if invalid state or not a CustomMachine
     * @warning Please make sure that the machine exists and make sure that the machine is set up before starting the machine.
     * @note CustomActuators need to be used with updateAxes(). You must perform updateAxes() at a fixed cycle time to ensure stable machine operation.
     */
    bool config_CustomActuators_CycleTime(unsigned long period);

    /**
     * @brief Update the position of CustomMachine.
     * @details When using CustomMachine, you must ensure that the cycle time of this method call matches the cycle time set by config_CustomActuators_CycleTime(), typically using an interrupt.
     * @details Please refer to @ref Custom_Machine for more information.
     * @note CustomActuators need to be used with updateAxes(). You must perform updateAxes() at a fixed cycle time to ensure stable machine operation.
     */
    void updateAxes();

    /**
     * @brief This API is reserved for use by custom plugin override home controller function.
     * @details Please refer to @ref Custom_Machine for more information.
     * @param cmd Home command
     * @return IO state or result
     */
    virtual int homeIoHelper(homeCommand_t cmd);

    /**
     * @brief This API is reserved for use by custom plugin override jog controller function.
     * @details Please refer to @ref Custom_Machine for more information.
     * @param cmd Jog command
     * @return IO state or result
     */
    virtual int jogIoHelper(jogCommand_t cmd);

    /**
     * @brief This API is reserved for use by custom plugin override mpg controller function.
     * @details Please refer to @ref Custom_Machine for more information.
     * @param cmd MPG command
     * @return IO state or result
     */
    virtual unsigned long mpgIoHelper(mpgCommand_t cmd);

    /** @} */
    /* -------------------------------------------------------------------------------------- */

  protected:

    /* -------------------------------------------------------------------------------------- */
    /** @name Custom Machine Tools (protected)
     * @{ */
    
    /**
     * @brief This API is reserved for use by custom plugin override custom actuator function.
     * @details Please refer to @ref Custom_Machine for more information.
     * @param axis Axis index (e.g., 0 for @c AXIS_X, 1 for @c AXIS_Y, 2 for @c AXIS_Z).
     * @param pos Target position value in pulses/counts.
     * @note Please refer to Motion86_Ethercat.h and implement its contents.
     */
    void setAxisPosition(int axis, long pos) override;
    
    
    /**
     * @brief This API is reserved for use by custom plugin override custom actuator function.
     * @details Please refer to @ref Custom_Machine for more information.
     * @param axis Axis index (e.g., 0 for @c AXIS_X, 1 for @c AXIS_Y, 2 for @c AXIS_Z).
     * @return Current position value in pulses/counts.
     * @note Please refer to Motion86_Ethercat.h and implement its contents.
     */
    long getAxisPosition(int axis) override;

    bool __inverseKinematics(double *Cartesian, double *Motor, double *PreMotor) override;
    bool __forwardKinematics(double *Cartesian, double *Motor) override;
    double __junctionFactor(double *IncomingVector, double *OutgoingVector) override;

    /**
     * @brief Get the current machine status.
     * @return  machine status.
     * @note Provided only for use by child objects
     */
    machineMode_t getMachineMode();

    /**
     * @brief Readiness flag for the homing procedure.
     * * Subclasses must set this flag to @c true to authorize the homing process.
     * If @c false, the homing procedure will be aborted or skipped to ensure 
     * that all required configurations and safety checks have been properly initialized.
     */
    bool isHomePrepReady;
    
    /** @} */
    /* -------------------------------------------------------------------------------------- */
    
  private:
    int axis_group_number;
    double defaultFeedrate;
};

#endif