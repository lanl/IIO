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
#ifndef LVSMIIOBINARY_H
#define LVSMIIOBINARY_H

#include <lvsmIIOLib.h>         /* lvsm Library Header                */
/**************************************************************************************************/
/*  NI 9425 32-Channel Sinking Binary Input Card Structures and Definitions                       */
/**************************************************************************************************/

/*---------------------
 * NI 9425 Configuration Constants
 */
#define NI9425_NUM_CHANNEL            32                    /* 32 channels (bits) per module      */

/*---------------------
 * NI 9425 Data Buffer Structure
 */
typedef struct ni9425_DataBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsUInt32            Value;                           /* Readback values                    */
} ni9425_DataBuffer;

/*---------------------
 * NI 9425 Configuration Buffer Structure
 */
typedef struct ni9425_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
} ni9425_ConfigBuffer;

/**************************************************************************************************/
/*  LCS 0001 32-Channel Virtual Binary Input Card Structures and Definitions                       */
/**************************************************************************************************/
#define LCS0001_NUM_CHANNEL            32                    /* 32 channels (bits) per module      */
typedef ni9425_DataBuffer lcs0001_DataBuffer;
typedef ni9425_ConfigBuffer lcs0001_ConfigBuffer;

/**************************************************************************************************/
/*  NI 9477 32-Channel Sinking Binary Output Card Structures and Definitions                      */
/**************************************************************************************************/

/*---------------------
 * NI 9477 Configuration Constants
 */
#define NI9477_NUM_CHANNEL            32                    /* 32 channels (bits) per card        */

/*---------------------
 * NI 9477 Configuration Buffer Structure
 */
typedef struct ni9477_ConfigBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsInt32             CommandBufferIndex;              /* Index to start of command buffer   */
    epicsInt32             DataBufferIndex;                 /* Index to start of data buffer      */
    iio_BoConfigStruct     Config [NI9477_NUM_CHANNEL];     /* Binary command configuration data  */
} ni9477_ConfigBuffer;


/**************************************************************************************************/
/*  NI 9485 8-Channel Relay Binary Output Card Structures and Definitions                         */
/**************************************************************************************************/

/*---------------------
 * NI 9485 Configuration Constants
 */
#define NI9485_NUM_CHANNEL             8                    /* 8 channels (bits) per card         */

/*---------------------
 * NI 9485 Configuration Buffer Structure
 */
typedef struct ni9485_ConfigBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsInt32             CommandBufferIndex;              /* Index to start of command buffer   */
    epicsInt32             DataBufferIndex;                 /* Index to start of data buffer      */
    iio_BoConfigStruct     Config [NI9485_NUM_CHANNEL];     /* Binary command configuration data  */
} ni9485_ConfigBuffer;

/**************************************************************************************************/
/*  NI 9474 8-Channel Binary Output Card Structures and Definitions                               */
/**************************************************************************************************/

/*---------------------
 * NI 9474 Configuration Constants
 */
#define NI9474_NUM_CHANNEL             8                    /* 8 channels (bits) per card         */

/*---------------------
 * NI 9474 Configuration Buffer Structure
 */
typedef struct ni9474_ConfigBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsInt32             CommandBufferIndex;              /* Index to start of command buffer   */
    epicsInt32             DataBufferIndex;                 /* Index to start of data buffer      */
    iio_BoConfigStruct     Config [NI9474_NUM_CHANNEL];     /* Binary command configuration data  */
} ni9474_ConfigBuffer;


epicsUInt32   binCmdType             (iio_BoConfigStruct*, epicsInt32);

epicsUInt32   binCmdRbSlot           (iio_BoConfigStruct*, epicsInt32);

/*=====================
 * NI 9425 32-Channel Sinking Binary Input Card
 */

epicsStatus   ni9425_ReadBinary       (iio_SlotStruct *, epicsUInt32, epicsUInt32*);

/*=====================
 * LCS 0001 32-Channel Virtual Binary Input Card
 */

epicsStatus   lcs0001_ReadBinary       (iio_SlotStruct *, epicsUInt32, epicsUInt32*);

/*=====================
 * NI 9375 16-Channel Sinking Binary Input/16 Channel binary Output Card
 */
/*---------------------
 * NI 9375 Configuration Constants
 */
#define NI9375_NUM_CHANNEL             32                    /* 16 channels (bits) Input and output per card         */

/*---------------------
 * NI 9375 Configuration Buffer Structure
 */
typedef struct ni9375_ConfigBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsInt32             CommandBufferIndex;              /* Index to start of command buffer   */
    epicsInt32             DataBufferIndex;                 /* Index to start of data buffer      */
    iio_BoConfigStruct     Config [NI9375_NUM_CHANNEL/2];     /* Binary command configuration data  */
} ni9375_ConfigBuffer;

//epicsStatus   ni9375_ReadBinary       (iio_SlotStruct *, epicsUInt32, epicsUInt32*);


/**************************************************************************************************/
/*  Prototypes for Semi-Hardware-Specific Utility Routines                                        */
/**************************************************************************************************/

/*=====================
 * Any 32-Channel (or less) Binary Input or Output Card
 */

epicsStatus   iioBo32_ReadBinary     (iio_SlotStruct *, epicsUInt32, epicsUInt32*);

void          iioBo32_WriteBinary    (iio_SlotStruct*, epicsUInt32, epicsUInt32,
                                                epicsUInt8);

void          iioBo32_CommandChanges (iio_SlotStruct*, epicsUInt32*, epicsUInt32*);

void          iioBo32_Report         (iio_SlotStruct*);


#endif
