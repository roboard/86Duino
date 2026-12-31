/*
  g_code.h - DM&P Vortex86 Motion86 library
  Copyright (c) 2019 RoBoardGod <roboardgod@dmp.com.tw>. All right reserved.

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

#ifndef __G_CODE_H
#define __G_CODE_H

#include "global.h"
#include "setting.h"
#include "blockqueue.h"
#include "stepperqueue.h"
#include "planner.h"
#include "interpolator.h"

#define MAX_COMMAND_LENGTH  255
#define COMMAND_QUEUE_SIZE  256*1024
#define MAX_WCS             6        // G54 ~ G59

enum workPlane_t
{
  XY_PLANE = 0,
  XZ_PLANE = 1,
  YZ_PLANE = 2
};

class MotGcode
{
  public:
    MotGcode(MotSetting *_setting, MotBlockQueue *_bqueue, MotStepperQueue *_squeue, MotPlanner *_planner, MotInterpolator *_interpolator);

    void process_commands(char *cmdbuffer);

    //softlimit
    void SetAxisLimitPos(int axis, double min, double max);
    void SetSoftLimit(int Enable);
    bool GetSoftLimitMode();

    void SetAxisStepsPerMM(int axis, double steps_per_mm);
    double GetAxisStepsPerMM(int axis);
    void SetMotorAcceleration(int axis, double max_acc);
    double GetMotorAcceleration(int axis);
    void SetAcceleration(double max_acc);
    double GetAcceleration(void);
    void SetAxisMaxFeedRate(int axis, double max_feedrate_mps);
    double GetAxisMaxFeedRate(int axis);
    void SetMotorDirInvert(int axis, int invert);
    int GetMotorDirInvert(int axis);

    void SetEMGStatus(bool status);

    double GetCurrentPos(int axis);
    void GetCurrentPos(double *pos);
    double GetMachinePos(int axis);
    void GetMachinePos(double *pos);
    bool SetMachinePosition(double *pos, int axisCount);
    int GetWorkCoord(void);
    double GetWorkOffset(int wcs, int axis);

    void SetFeedrateRatio(double ratio);
    double GetFeedrateRatio();
    void SetFeedrate(double feedrate);
    bool IsFinishMove(void);

    int getBlockCount();
    int getFreeBlockCount();
    bool IsBlockFull(void);

    void helical_Theta(workPlane_t mode, double planeA, double planeB, double vertical, double theta, double feedrate);
    bool IsRelativeMode();
    void ComputeDst(double cA, double cB, double theta, double *dstA, double *dstB);

    void SetJogFeedrate(double feedrate);
    bool prepare_jog_move(double* vector);
    double GetJogPos(int axis);
    void GetJogPos(double *pos);

    void AttachEGear(MotPlanner *target);
    void DettachEGear();
    bool isEGearAttached();
    
    void enableCmdBuffer();
    void disableCmdBuffer();
    void clearCommandBuffer();
    int getCmdBufferSize();
    int getCmdBufferFreeSize();
    
    int getCmdBufferCount();
    int getCmdBufferFreeCount();
    bool IsCmdBufferFull(void);
    void UpdateCommandBuffer();
  private:
    MotSetting *setting;
    MotBlockQueue *bqueue;
    MotStepperQueue *squeue;
    MotPlanner *planner;
    MotInterpolator *interpolator;
    /*****CMD*****/
    char *cmdbuffer;
    char *strchr_pointer = 0;
    int max_cmd_size;
    /*****end CMD*****/
    bool relative_mode = false;  //Determines Absolute or Relative Coordinates
    bool arc_distance_mode = true;
    double destination[MAX_AXIS] = {0.0};
    double current_position[MAX_AXIS] = {0.0}; // machine coordinates
    double g92_offset[MAX_AXIS] = {0.0};       // machine = program + wcs_offset[active_wcs] + g92_offset
    double wcs_offset[MAX_WCS][MAX_AXIS] = {{0.0}};
    int active_wcs = 0;                        // 0 ~ 5 : G54 ~ G59
    double offset[MAX_AXIS] = {0.0};
    long circle = 1;
    double radius = 0;
    double feedrate = 600.0;
    double jogFeedrate = 600.0;
    double periodPerMM = 0;  // jog distance per period, per machine (machines run in separate helper tasks)
    char clockflag = 0;
    // Set by emergency_stop() to abort the command being executed (the command buffer is cleared separately).
    // Cleared when a new command / jog move starts.
    volatile bool abort_current = false;

    void gcode_parse(char *);
    double code_value();
    long code_value_long();
    bool code_seen(char code);
    void get_coordinates();
    void get_arc_coordinates();
    
    void prepare_move(void);
    void prepare_linear_move(void);
    void prepare_arc_move(void);
    void state_wait_delay(void);
    bool is_aborted(void);
    bool wait_for_block_space(void);
    void set_work_offset(void);
    double program_offset(int axis);
    void emergency_stop(void);
    void EGear_plan_buffer_line(double* dest, double feed, bool lookahead = true);

    void line(double x, double y, double z, double feedrate);
    void set_arc_plane(workPlane_t mode);
    void arc(workPlane_t mode, double refA, double refB, double dstA, double dstB, double dstC, bool revDir, double feedrate);
    int arc_axis_map[MAX_AXIS] = { X_AXIS, Y_AXIS, Z_AXIS };

    char commandQueue[COMMAND_QUEUE_SIZE];
    char executingCommand[MAX_COMMAND_LENGTH + 1];
    bool cmdExecuting;
    bool cmdBufEnable = false;
    unsigned long cmdUpdateT;
    size_t cmdBufHead;
    size_t cmdBufTail;
    size_t cmdCount;
    bool pushCommand(char* usercmd);
    bool popCommand(char *dst, size_t dstCapacity);
    
    MotPlanner *EGear_planner = NULL;
};

#endif
