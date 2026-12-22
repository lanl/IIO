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
#ifndef LVSMIIOTHERM_H
#define LVSMIIOTHERM_H

#include <lvsmIIOLib.h>         /* lvsm Library Header                */

#define NI_TH_DATA_MASK              0x00FFFFFF /* data value bits */
#define NI_TH_SIGN_MASK              0x00800000 /* Sign bit */
#define NI_TH_OVERFLOW_MASK          0x01000000 /* out of range bit */
#define NI_TH_OPEN_MASK              0x02000000 /* open circuit bit */
#define NI_TH_LOLO_MASK              0x04000000 /* under limit bit */
#define NI_TH_HIHI_MASK              0x08000000 /* over limit bit */

/**************************************************************************************************/
/*  NI 9217 Analog Input (100 Ohm RTD 1mA excitation) Card Structures and Definitions             */
/**************************************************************************************************/

/*---------------------
 * NI 9217 Configuration Constants
 */
#define NI9217_NUM_CHANNEL            4
#define NI9217_NUM_RATE               2  /* 9208 has two input rates ( 2ms and 52 ms per channel) */


/*---------------------
 * NI 9217 Rate Values
 */
#define NI9217_RATE_HIGH_RESOLUTION   0    /*  200 ms per channel */
#define NI9217_RATE_HIGH_SPEED        1    /*  2.5 ms per channel  */

/*---------------------
 * NI 9217 Calibration Scale Factors
 */
#define NI9217_SCALE_LSB         1.0e-12    /* Scale value for Least Significant Bit Weight       */
#define NI9217_SCALE_OFFSET     -1.0e-06    /* Scale value for Offset                             */

/*---------------------
 * NI 9217 Data Buffer Structure
 */
typedef struct ni9217_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9217_NUM_CHANNEL];      /* Data values                        */
} ni9217_DataBuffer;

/*---------------------
 * NI 9217 Configuration Buffer Structure
 */
typedef struct ni9217_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    epicsUInt32          Rate;                              /* Rate for conversion */
    iio_IntCalStruct     CalInteger  [NI9217_NUM_CHANNEL];  /* Integer cal values for each channel */
    epicsUInt32          Pad1;                              /* Dummy long-word for alignment      */
    iio_DblCalStruct     CalDouble   [NI9217_NUM_CHANNEL];  /* Double cal values for each range   */
} ni9217_ConfigBuffer;


/**************************************************************************************************/
/*  NI 9213 Analog Input (+/-78mV) Thermocouple Card Structures and Definitions                                    */
/**************************************************************************************************/

/*---------------------
 * NI 9213 Configuration Constants
 */
#define NI9213_NUM_CHANNEL            16
#define NI9213_NUM_RATE               2    /* 9213 has two input rates ( 0.74 ms and 55 ms per channel)  */

/*---------------------
 * NI 9213 Rate Values
 */
#define NI9213_RATE_HIGH_SPEED        0    /*  740 microsec per channel  */
#define NI9213_RATE_HIGH_RESOLUTION   1    /*  55 ms per channel */

/*---------------------
 * NI 9213 Data Buffer Structure
 */
typedef struct ni9213_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9213_NUM_CHANNEL+1];      /* Data values                        */
} ni9213_DataBuffer;

/*---------------------
 * NI 9213 Configuration Buffer Structure
 */
typedef struct ni9213_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    epicsUInt32          Rate;                              /* Rate for conversion */
} ni9213_ConfigBuffer;


/*---------------------
 * NI 9211 Configuration Constants
 */
#define NI9211_NUM_CHANNEL            4

/*---------------------
 * NI 9211 Data Buffer Structure
 */
typedef struct ni9211_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9211_NUM_CHANNEL+1];      /* Data values                        */
} ni9211_DataBuffer;

/*---------------------
 * NI 9211 Configuration Buffer Structure
 */
typedef struct ni9211_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    epicsUInt32          Rate;                              /* Rate for conversion */
} ni9211_ConfigBuffer;

/*=====================
 * NI 9213 Analog Input (Thermocouple Input) Card
 */

void          ni9213_report           (iio_SlotStruct*);
epicsStatus   ni9213_ReadCalibrated   (iio_SlotStruct*, epicsInt32, epicsInt32*);

/*=====================
 * NI 9211 Analog Input (Thermocouple Input) Card
 */

void          ni9211_report           (iio_SlotStruct*);
epicsStatus   ni9211_ReadCalibrated   (iio_SlotStruct*, epicsInt32, epicsInt32*);


#endif 
