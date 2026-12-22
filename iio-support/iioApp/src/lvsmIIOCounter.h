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
#ifndef LVSMIIOCOUNTER_H
#define LVSMIIOCOUNTER_H

#include <lvsmIIOLib.h>         /* lvsm Library Header                */
/**************************************************************************************************/
/*  NI 9401C 8-Channel Counter Binary I/O Card Used as a Counter Module                          */
/**************************************************************************************************/

/*---------------------
 * NI 9401C Configuration Constants
 */
#define NI9401C_NUM_CHANNEL            8                    /* 8 channels per module              */

/*---------------------
 * NI 9401C Data Buffer Structure
 */
typedef struct ni9401C_DataBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsUInt32            Value [NI9401C_NUM_CHANNEL];     /* Readback values                    */
} ni9401C_DataBuffer;

/*---------------------
 * NI 9401C Configuration Buffer Structure
 */
typedef struct ni9401C_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    epicsInt32           CountTime [NI9401C_NUM_CHANNEL];   /* Count time for each channel        */
} ni9401C_ConfigBuffer;


/*=====================
 * NI 9401 8-Channel Binary Input/Output Card
 */
void         ni9401_report            (iio_SlotStruct*);
epicsStatus  ni9401_Read              (iio_SlotStruct*, epicsInt32, epicsInt32*);


/**************************************************************************************************/
/*  NI 9425C 32-Channel Counter Binary I/O Card Used as a Counter Module                          */
/**************************************************************************************************/

/*---------------------
 * NI 9425C Configuration Constants
 */
#define NI9425C_NUM_CHANNEL            32                   /* 32 channels per module              */

/*---------------------
 * NI 9425C Data Buffer Structure
 */
typedef struct ni9425C_DataBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsUInt32            Value [NI9425C_NUM_CHANNEL];     /* Readback values                    */
} ni9425C_DataBuffer;

/*---------------------
 * NI 9425C Configuration Buffer Structure
 */
typedef struct ni9425C_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    epicsInt32           CountTime [NI9425C_NUM_CHANNEL];   /* Count time for each channel        */
} ni9425C_ConfigBuffer;


/*=====================
 * NI 9425 32-Channel Binary Input/Output Card
 */
void         ni9425_report            (iio_SlotStruct*);
epicsStatus  ni9425_Read              (iio_SlotStruct*, epicsInt32, epicsInt32*);


#endif
