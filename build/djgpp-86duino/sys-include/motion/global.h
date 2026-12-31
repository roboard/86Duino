/*
  global.h - DM&P Vortex86 Motion86 library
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

#ifndef __MC_GLOBAL_H
#define __MC_GLOBAL_H
/*
  This header contains only constants for motion controllers.
*/

const int __LOCAL_MACHINE_CNT = 3;
const int __CUSTOM_MACHINE_CNT = 3;
const int __TOTAL_MACHINE_CNT = __LOCAL_MACHINE_CNT + __CUSTOM_MACHINE_CNT;
// Maximum no. of axes in one motion controller
const int MAX_AXIS = 9;

const int X_AXIS = 0;
const int Y_AXIS = 1;
const int Z_AXIS = 2;
const int U_AXIS = 3;
const int V_AXIS = 4;
const int W_AXIS = 5;
const int A_AXIS = 6;
const int B_AXIS = 7;
const int C_AXIS = 8;

const char __AXIS_CODES[10] = {'X','Y','Z','U','V','W','A','B','C', '\0'};
#endif