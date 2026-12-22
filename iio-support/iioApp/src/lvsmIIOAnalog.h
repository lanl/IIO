/* © 2009/2026. Triad National Security, LLC. All rights reserved.
This program was produced under U.S. Government contract 89233218CNA000001 for
Los Alamos National Laboratory (LANL), which is operated by Triad National Security, LLC for the
U.S. Department of Energy/National Nuclear Security Administration. All rights in the program are 
reserved by Triad National Security, LLC, and the U.S. Department of Energy/National Nuclear
Security Administration. The Government is granted for itself and others acting on its behalf a 
nonexclusive, paid-up, irrevocable worldwide license in this material to reproduce, prepare. 
derivative works, distribute copies to the public, perform publicly and display publicly, and to 
permit others to do so.

(End of Notice) */
#ifndef LVSMIIOANALOG_H
#define LVSMIIOANALOG_H

#include <lvsmIIOLib.h>         /* lvsm Library Header                */

/**************************************************************************************************/
/*  NI 9401M 8-Channel Binary I/O Card Used as a 16 channel Manchester Module                     */
/**************************************************************************************************/

/*---------------------
 * NI 9401M Configuration Constants
 */
#define NI9401M_NUM_CHANNEL            16                   /* 8 channels per module              */

/*---------------------
 * NI 9401M Data Word Fields
 */
#define NI9401M_FIRST_WORD_MASK         0xffff0000
#define NI9401M_FIRST_WORD_SHIFT        16
#define NI9401M_FIRST_WORD_TYPE         epicsInt16

#define NI9401M_SECOND_WORD_MASK        0x0000ffff
#define NI9401M_SECOND_WORD_SHIFT       0
#define NI9401M_SECOND_WORD_TYPE        epicsInt16

/*---------------------
 * NI 9401M Data Buffer Structure
 */
typedef struct ni9401M_DataBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsUInt32            Value [NI9401M_NUM_CHANNEL/2];    /* Readback values                   */
    epicsUInt32            Error [NI9401M_NUM_CHANNEL/2];    /* Error status                      */
} ni9401M_DataBuffer;

/*---------------------
 * NI 9401M Configuration Buffer Structure
 */
typedef struct ni9401M_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
} ni9401M_ConfigBuffer;


/*=====================
 * NI 9401 16-Channel Binary Input/Output Card
 */
void         ni9401M_report            (iio_SlotStruct*);
epicsStatus  ni9401M_Read              (iio_SlotStruct*, epicsInt32, epicsInt32*);

/**************************************************************************************************/
/*  NI 9208 Analog Input (+/-21mA) Card Structures and Definitions                                    */
/**************************************************************************************************/

/*---------------------
 * NI 9208 Configuration Constants
 */
#define NI9208_NUM_CHANNEL            16
#define NI9208_NUM_RATE               2    /* 9208 has two input rates ( 2ms and 52 ms per channel)  */

/*---------------------
 * NI 9208 Rate Values
 */
#define NI9208_RATE_HIGH_SPEED        0    /*  2 ms per channel  */
#define NI9208_RATE_HIGH_RESOLUTION   1    /*  52 ms per channel */

/*---------------------
 * NI 9208 Data Buffer Structure
 */
typedef struct ni9208_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9208_NUM_CHANNEL];      /* Data values                        */
} ni9208_DataBuffer;

/*---------------------
 * NI 9208 Configuration Buffer Structure
 */
typedef struct ni9208_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    epicsUInt32          Rate;                              /* Rate for conversion */
} ni9208_ConfigBuffer;


/**************************************************************************************************/
/*  NI 9205 Analog Input (ADC) Card Structures and Definitions                                    */
/**************************************************************************************************/

/*---------------------
 * NI 9205 Configuration Constants
 */
#define NI9205_NUM_CHANNEL            16    /* We use differential inputs, so only have 16 chans  */
#define NI9205_NUM_RANGE               4    /* 9205 has four input ranges (10, 5, 1, 0.2 Volt)    */
#define NI9205_NUM_COEF                4    /* 9205 has four linearization coefficients           */

/*---------------------
 * NI 9205 Range Values
 */
#define NI9205_RANGE_10_VOLT           0    /* Plus/Minus 10 volt range                           */
#define NI9205_RANGE_5_VOLT            1    /* Plus/Minus 5 volt range (not used at LANSCE)       */
#define NI9205_RANGE_1_VOLT            2    /* Plus/Minus 1 volt range                            */
#define NI9205_RANGE_200_MV            3    /* Plus/Minus 200 millivolt range (we use 100 mv)      */
 
/*---------------------
 * NI 9205 Calibration Scale Factors
 */
#define NI9205_SCALE_LSB         1.0e-12    /* Scale value for Least Significant Bit Weight       */
#define NI9205_SCALE_OFFSET     -1.0e-09    /* Scale value for Offset                             */

/*---------------------
 * NI 9205 Data Word Fields
 */
#define NI9205_FIRST_WORD_MASK         0xffff0000
#define NI9205_FIRST_WORD_SHIFT        16
#define NI9205_FIRST_WORD_TYPE         epicsInt16

#define NI9205_SECOND_WORD_MASK        0x0000ffff
#define NI9205_SECOND_WORD_SHIFT       0
#define NI9205_SECOND_WORD_TYPE        epicsInt16

/*---------------------
* NI 9205 OPTION BITS
*/
#define NI9205_RANGE_LIMITS       1

/*---------------------
 * NI 9205 Data Buffer Structure
 */
typedef struct ni9205_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9205_NUM_CHANNEL/2];      /* Data values                        */
    epicsUInt32          InRange;                           /* Data is within hard-coded limits   */
} ni9205_DataBuffer;

/*---------------------
 * NI 9205 Configuration Buffer Structure
 */
typedef struct ni9205_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    epicsUInt32          TriggerDelay;                      /* Delay (in uSec) for triggered reads*/
    iio_IntCalStruct     CalInteger  [NI9205_NUM_RANGE];    /* Integer cal values for each range  */
    epicsFloat32         Coefficient [NI9205_NUM_COEF];     /* Common linearization coefficients  */
    epicsUInt32          Range       [NI9205_NUM_CHANNEL];  /* Range setting for each channel     */
    epicsUInt32          Options;                           /* Bit mapped options                 */
    iio_DblCalStruct     CalDouble   [NI9205_NUM_RANGE];    /* Double cal values for each range   */
} ni9205_ConfigBuffer;


/**************************************************************************************************/
/*  NI 9264 16-Channel Analog Output (DAC) Card Structures and Definitions                        */
/**************************************************************************************************/

/*---------------------
 * NI 9264 Configuration Constants
 */
#define NI9264_NUM_CHANNEL            16

/*---------------------
 * NI 9264 Calibration Scale Factors
 */
#define NI9264_SCALE_LSB         1.0e-09    /* Scale value for Least Significant Bit Weight       */
#define NI9264_SCALE_OFFSET      1.0e-09    /* Scale value for Offset                             */
#define NI9264_SCALE_RAW         3276.80    /* 10 Volt to raw scale factor                        */

/*---------------------
 * NI 9264 Data Word Fields
 */
#define NI9264_FIRST_WORD_MASK         0xffff0000
#define NI9264_FIRST_WORD_SHIFT        16
#define NI9264_FIRST_WORD_TYPE         epicsInt16

#define NI9264_SECOND_WORD_MASK        0x0000ffff
#define NI9264_SECOND_WORD_SHIFT       0
#define NI9264_SECOND_WORD_TYPE        epicsInt16

/*---------------------
 * NI 9264 Command Buffer Structure
 */
typedef struct ni9264_CommandBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9264_NUM_CHANNEL/2];      /* Command values                     */
} ni9264_CommandBuffer;

/*---------------------
 * NI 9264 Data Buffer Structure
 */
typedef struct ni9264_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9264_NUM_CHANNEL/2];      /* Data values                        */
} ni9264_DataBuffer;

/*---------------------
 * NI 9264 Configuration Buffer Structure
 */
typedef struct ni9264_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           CommandBufferIndex;                /* Index to start of command buffer   */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    iio_IntCalStruct     CalInteger  [NI9264_NUM_CHANNEL];  /* Int cal values for each channel    */
    epicsUInt32          InitVal     [NI9264_NUM_CHANNEL/2];/* Initial values at startup          */
    epicsUInt32          Pad1;                              /* Dummy long-word for alignment      */
    iio_DblCalStruct     CalScaled   [NI9264_NUM_CHANNEL];  /* Scaled cal values for each channel */
} ni9264_ConfigBuffer;

/**************************************************************************************************/
/*  NI 9265 4-Channel Analog Current Output (DAC) Card Structures and Definitions                        */
/**************************************************************************************************/

/*---------------------
 * NI 9265 Configuration Constants
 */
#define NI9265_NUM_CHANNEL            4

/*---------------------
 * NI 9265 Calibration Scale Factors
 */
#define NI9265_SCALE_LSB         1.0e-09    /* Scale value for Least Significant Bit Weight       */
#define NI9265_SCALE_OFFSET      1.0e-09    /* Scale value for Offset                             */
#define NI9265_SCALE_RAW         3276.75    /* 20 mA to raw scale factor                          */

/*---------------------
 * NI 9265 Data Word Fields
 */
#define NI9265_FIRST_WORD_MASK         0xffff0000
#define NI9265_FIRST_WORD_SHIFT        16
#define NI9265_FIRST_WORD_TYPE         epicsUInt16

#define NI9265_SECOND_WORD_MASK        0x0000ffff
#define NI9265_SECOND_WORD_SHIFT       0
#define NI9265_SECOND_WORD_TYPE        epicsUInt16

/*---------------------
 * NI 9265 Command Buffer Structure
 */
typedef struct ni9265_CommandBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9265_NUM_CHANNEL];        /* Command values                     */
} ni9265_CommandBuffer;

/*---------------------
 * NI 9265 Data Buffer Structure
 */
typedef struct ni9265_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9265_NUM_CHANNEL];        /* Data values                        */
} ni9265_DataBuffer;

/*---------------------
 * NI 9265 Configuration Buffer Structure
 */
typedef struct ni9265_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           CommandBufferIndex;                /* Index to start of command buffer   */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    iio_IntCalStruct     CalInteger  [NI9265_NUM_CHANNEL];  /* Int cal values for each channel    */
    epicsUInt32          InitVal     [NI9265_NUM_CHANNEL];  /* Initial values at startup          */
    epicsUInt32          Pad1;                              /* Dummy longword for alignment       */
    iio_DblCalStruct     CalScaled   [NI9265_NUM_CHANNEL];  /* Scaled cal values for each channel */
} ni9265_ConfigBuffer;

/**************************************************************************************************/
/*  NI 9237 Analog Input (ADC) Card Structures and Definitions                                    */
/**************************************************************************************************/

/*---------------------
 * NI 9237 Configuration Constants
 */
#define NI9237_NUM_CHANNEL       4    	    /* We use differential inputs, so only have 4 chans  */
#define NI9237_FULL_SCALE	25          /* Scaling coefficient 2.9802 nV/V per LSB x 2^23 = 25 mV/V Full Scale */

#define NI9237_SCALE_LSB 0.0000000001    	    /* 1 x 10^-10 mV/V per LSB	 */
#define NI9237_SCALE_OFFSET 0.0000000000001 /* 100 x 10^-15					 */

/*--------------------- 
 * NI 9237 Data Word Fields
 */
#define NI9237_FIRST_WORD_MASK         0xffff0000
#define NI9237_FIRST_WORD_SHIFT        16
#define NI9237_FIRST_WORD_TYPE         epicsInt16

#define NI9237_SECOND_WORD_MASK        0x0000ffff
#define NI9237_SECOND_WORD_SHIFT       0
#define NI9237_SECOND_WORD_TYPE        epicsInt16


/*---------------------
 * NI 9237 Data Buffer Structure
 */
typedef struct ni9237_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9237_NUM_CHANNEL];        /* Data values                        */
    epicsUInt32          InRange;                           /* Data is within hard-coded limits   */
} ni9237_DataBuffer;

/*---------------------
 * NI 9237 Configuration Buffer Structure
 */
typedef struct ni9237_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header    3 uint32          */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    epicsUInt32          ExcitationVoltage;                 /* Excitation voltage 	 	  */
    epicsUInt32		 HalfBridgeEnable;                      /* Half Bridge Enabled		  */
    iio_IntCalStruct     CalInteger[NI9237_NUM_CHANNEL];    /* Integer cal values for each channel*/
    /* below here is internal for code */
	/* if CalInteger removed, don't need CalDouble */
    iio_DblCalStruct     CalDouble[NI9237_NUM_CHANNEL];     /* Double cal values for each range */
} ni9237_ConfigBuffer;


/*=====================
 * NI 9217 Analog Input (RTD Input) Card
 */

void          ni9217_report           (iio_SlotStruct*);
epicsStatus   ni9217_ReadCalibrated   (iio_SlotStruct*, epicsInt32, epicsInt32*);

/*=====================
 * NI 9208 Analog Input (Current Input) Card
 */

void          ni9208_report           (iio_SlotStruct*);
epicsStatus   ni9208_ReadCalibrated   (iio_SlotStruct*, epicsInt32, epicsInt32*);
/*=====================
 * NI 9205 Analog Input (ADC) Card
 */

void          ni9205_report           (iio_SlotStruct*);
epicsStatus   ni9205_ReadCalibrated   (iio_SlotStruct*, epicsInt32, epicsInt32*);

/*=====================
 * NI 9264 Analog Output (DAC) Card
 */
void          ni9264_report           (iio_SlotStruct*);
epicsStatus   ni9264_ReadCalibrated   (iio_SlotStruct*, epicsInt32, epicsInt32*);
epicsStatus   ni9264_WriteCalibrated  (iio_SlotStruct*, epicsInt32, epicsInt32);

/*=====================
 * NI 9265 4-Channel Analog Current Output (DAC) Card
 */
void          ni9265_report           (iio_SlotStruct*);
epicsStatus   ni9265_ReadCalibrated   (iio_SlotStruct*, epicsInt32, epicsInt32*);
epicsStatus   ni9265_WriteCalibrated  (iio_SlotStruct*, epicsInt32, epicsInt32);

/*=====================
 * NI 9237 Analog Input (ADC) Card
 */

void          ni9237_report           (iio_SlotStruct*);
epicsStatus   ni9237_ReadCalibrated   (iio_SlotStruct*, epicsInt32, epicsInt32*);

#endif 
