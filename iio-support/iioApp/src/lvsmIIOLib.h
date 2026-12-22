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
/***************************************************************************************************
|* lvsmIIOLib.h -- LabVIEW Shared Memory Interface for LANSCE Industrial I/O cRIO Applications
|*
|*--------------------------------------------------------------------------------------------------
|* Authors:  Eric Bjorklund (LANSCE)
|* Date:     26 March 2009
|*
|*--------------------------------------------------------------------------------------------------
|* MODIFICATION HISTORY:
|* 26 Mar 2009  E.Bjorklund     Original
|* 18 May 2010  E.Bjorklund     Add support for long output records
|* 26 May 2010  E.Bjorklund     Added data buffer index to 9474SM configuration buffer
|* 01 Feb 2011  E.Bjorklund     Created symbolic names for common error conditions.
|* 09 Feb 2011  E.Bjorklund     Separated momentary binary outputs into momentary normally open
|*                              and momentary normally closed types.
|* 18 Feb 2011  E.Bjorklund     Added support for NI 9264 16-Channel DAC card.
|*                              Added support for triggered ADC modules
|* 25 Feb 2011  E.Bjorklund     Added support for NI 9401 Binary Input/Output Cards configured
|*                              as counter modules.
|* 04 Mar 2011  E.Bjorklund     Added support for long inputs
|* 08 Mar 2011  E.Bjorklund     Added support for configurable speed stepper motors
|* 28 Mar 2011  E.Bjorklund     Added LabVIEW shared library calls for reading and setting
|*                              the reconfiguration request flag.
|* 27 May 2011  E.Bjorklund     Added iioGetErrorString() routine.
|* 14 Dec 2011  E.Bjorklund     Add configurable pulse width to stepper motors.
|* 14 May 2012  S.Baily         Add support for NI 9208 16-Channel Current Input card.
|* 05 Jul 2012  S.Baily         Add support for NI 9213 16-Channel Thermocouple Input card
|* 01 Jul 2013  S.Baily         Add support for NI 9211 4-Channel Thermocouple Input card
|*
|*--------------------------------------------------------------------------------------------------
|* MODULE DESCRIPTION:
|*
|* This module provides the global constants, structures, macros and routine definitions used
|* by the LabVIEW side of the EPICS/LabVIEW shared memory interface for the LANSCE Industrial I/O
|* library.
|*
\**************************************************************************************************/
#ifndef LVSM_IIO_LIB_H
#define LVSM_IIO_LIB_H

/**************************************************************************************************/
/*  Other Header Files Required by This File                                                      */
/**************************************************************************************************/

#include <epicsTypes.h>         /* EPICS Architecture-independent type definitions                */

/**************************************************************************************************/
/*  Common Configuration Constants                                                                */
/**************************************************************************************************/

#define IIO_BUFFER_SIZE   1024  /* Size of shared buffers (in 32-bit words)                       */
#define IIO_MSG_BUFFER_SIZE   256  /* Size of msg buffer (in 32-bit words)                       */
#define IIO_MAX_SLOTS        8  /* Maximum number of slots on backplane                           */

/**************************************************************************************************/
/*                                Common Structures and Definitions                               */
/*                                                                                                */


/**************************************************************************************************/
/*  Error Conditions Returned from LabVIEW Code                                                   */
/**************************************************************************************************/

#define IIO_ERROR_NOT_CONFIGURED      -1      /* No card configured for the specified slot        */
#define IIO_ERROR_FIFO_TIMEOUT        -2      /* FIFO read timeout                                */
#define IIO_ERROR_OVERFLOW            -3      /* Counter, thermocouple or DAC overflow error      */
#define IIO_ERROR_RECONFIGURE         -4      /* Module has been reconfigured                     */
#define IIO_ERROR_HIRANGE             -5      /* Analog High limit exceeded                       */
#define IIO_ERROR_LORANGE             -6      /* Analog Low limit exceeded                        */
#define IIO_ERROR_BUSY                -7      /* Device Busy                                      */
#define IIO_ERROR_TRIGGER_TIMEOUT     -8      /* Trigger timeout on triggered analog input module */
#define IIO_ERROR_NULL                -9      /* null command                                     */

#define IIO_ERROR_NO_CARD          65536      /* No card in this slot                             */
#define IIO_ERROR_WRONG_CARD       65537      /* Wrong card in this slot                          */
#define IIO_ERROR_POWER_SUPPLY     65543      /* Power supply out of range                        */
#define IIO_ERROR_DISCONNECTED     65542      /* Wiring is open circuit                           */

/**************************************************************************************************/
/*  Slot Definition Structure                                                                     */
/**************************************************************************************************/

typedef struct iio_SlotStruct {
    epicsUInt16    CardID;              /* Which card type (model) is in this slot                */
    epicsUInt8     ioType;              /* What type of module is in this slot                    */
    epicsUInt8     NumChan;             /* Number of channels for this card                       */
    epicsStatus    SlotStatus;          /* Slot configuration status                              */
    epicsUInt32   *ConfigBuffer;        /* Address of the configuration buffer for this module    */
    epicsUInt32   *CommandBuffer;       /* Address of the command buffer for this module          */
    epicsUInt32   *DataBuffer;          /* Address of the data buffer for this module             */
    epicsUInt32   *MiscBuffer;          /* Address of miscellaneous data for this module          */
} iio_SlotStruct;


/**************************************************************************************************/
/*  Shared Buffer Area Header Structure Definitions                                               */
/**************************************************************************************************/

/*---------------------
 * Define the structure of the buffer header
 */
typedef struct iio_BufferHeader {
    epicsUInt32  Header;        /* Contains buffer type, card type, slot num, and buffer size     */
    epicsUInt32  CardID;        /* The National Instruments module ID for this buffer's card      */
    epicsInt32   Status;        /* Hardware/Software error status for information in this buffer  */
} iio_BufferHeader;

#define IIO_HEADER_SIZE               3                 /* Header is 3 words long                 */

/*---------------------
 * Define the fields in the first word of the buffer header
 */
#define IIO_HEADER_BUFFER_TYPE_MASK   0xff000000        /* What type of buffer this is            */
#define IIO_HEADER_BUFFER_TYPE_SHIFT  24
#define IIO_HEADER_BUFFER_TYPE_TYPE   epicsUInt8

#define IIO_HEADER_SLOT_MASK          0x00ff0000        /* Physical slot number of module         */
#define IIO_HEADER_SLOT_SHIFT         16
#define IIO_HEADER_SLOT_TYPE          epicsUInt8

#define IIO_HEADER_IO_TYPE_MASK       0x0000ff00        /* What type of I/O does buffer handle    */
#define IIO_HEADER_IO_TYPE_SHIFT      8
#define IIO_HEADER_IO_TYPE_TYPE       epicsUInt8

#define IIO_HEADER_COUNT_MASK         0x000000ff        /* Number of words of data in buffer      */
#define IIO_HEADER_COUNT_SHIFT        0
#define IIO_HEADER_COUNT_TYPE         epicsUInt8

/*---------------------
 * Define legal values for the buffer type field
 */
#define IIO_BUFFER_TYPE_CONFIGURE     0xCF              /* Buffer contains configuration info     */
#define IIO_BUFFER_TYPE_COMMAND       0xC0              /* Buffer contains command values         */
#define IIO_BUFFER_TYPE_DATA          0xDA              /* Buffer contains readback (data) values */

/*---------------------
 * Define values for the I/O type field
 */
#define IIO_IO_TYPE_ANALOG_IN         0                 /* Analog input (ADC) buffer              */
#define IIO_IO_TYPE_ANALOG_OUT        1                 /* Analog output (DAC) buffer             */
#define IIO_IO_TYPE_BINARY_IN         2                 /* Binary input buffer                    */
#define IIO_IO_TYPE_BINARY_OUT        3                 /* Binary output buffer                   */
#define IIO_IO_TYPE_STEPPER_MOTOR     4                 /* Stepper motor control buffer           */
#define IIO_IO_TYPE_COUNTER           5                 /* Binary counter                         */
#define IIO_IO_TYPE_THERMOCOUPLE      6                 /* Analog Thermocouple input              */
#define IIO_IO_TYPE_BINARYIO          7                 /* Binary input and output                */
#define IIO_IO_TYPE_WAVE_OUT          8                 /* waveform DAC output                    */
#define IIO_NUM_IO_TYPES              9                 /* Number of I/O types                    */

/**************************************************************************************************/
/*  Common Analog Data Calibration Structures                                                     */
/**************************************************************************************************/

typedef struct iio_IntCalStruct {               /* Integer Calibration Values                     */
    epicsInt32    LSB;                          /*   Weight of Least Significant Bit (slope)      */
    epicsInt32    Offset;                       /*   Callibration Offset                          */
} iio_IntCalStruct;

typedef struct iio_DblCalStruct {               /* Double-Precision Calibration Values            */
    epicsFloat64  LSB;                          /*   Weight of Least Significant Bit (slope)      */
    epicsFloat64  Offset;                       /*   Callibration Offset                          */
} iio_DblCalStruct;


/**************************************************************************************************/
/*  Common Binary Output Configuration Structure Definitions                                      */
/**************************************************************************************************/

/*---------------------
 * Common Binary Output Configuration Structure
 */
typedef struct iio_BoConfigStruct {
    epicsUInt32   CommandInfo;                  /* Command config info (type and hold time)       */
    epicsUInt32   ReadBackChan;                 /* Readback value (card and channel number)       */
} iio_BoConfigStruct;

/*---------------------
 * Define the Sub-Fields Of The CommandInfo Field
 */
#define IIO_BIN_CMD_TYPE_MASK         0xffff0000        /* Type of binary command                 */
#define IIO_BIN_CMD_TYPE_SHIFT        16
#define IIO_BIN_CMD_TYPE_TYPE         epicsUInt16

#define IIO_BIN_HOLD_TIME_MASK        0x0000ffff        /* Hold time (in milliseconds)            */
#define IIO_BIN_HOLD_TIME_SHIFT       0
#define IIO_BIN_HOLD_TIME_TYPE        epicsUInt16

/*---------------------
 * Define the Sub-Fields Of The ReadBackChan Field
 */
#define IIO_BIN_RBCK_CARD_MASK        0x00ff0000        /* Slot number for readback channel       */
#define IIO_BIN_RBCK_CARD_SHIFT       16
#define IIO_BIN_RBCK_CARD_TYPE        epicsUInt8

#define IIO_BIN_RBCK_CHAN_MASK        0x000000ff        /* Channel number for readback channel    */
#define IIO_BIN_RBCK_CHAN_SHIFT       0
#define IIO_BIN_RBCK_CHAN_TYPE        epicsUInt8

#define IIO_ILCK_CARD_MASK            0xff000000        /* Slot number for interlock channel       */
#define IIO_ILCK_CARD_SHIFT           24
#define IIO_ILCK_CARD_TYPE            epicsUInt8
#define IIO_ILCK_CHAN_MASK            0x0000ff00        /* Channel number for interlock channel    */
#define IIO_ILCK_CHAN_SHIFT           8
#define IIO_ILCK_CHAN_TYPE            epicsUInt8

/*---------------------
 * Supported Binary Command Types
 */
#define IIO_BIN_CMD_CMD_ONLY          0                 /* Command only channel (no readback)     */
#define IIO_BIN_CMD_MOMENTARY_NO      1                 /* Momentary command (Normally Open)      */
#define IIO_BIN_CMD_MOMENTARY_NC      2                 /* Momentary command (Normally Closed)    */
#define IIO_BIN_CMD_LATCHBACK         3                 /* Latch back the readback channel        */

#define IIO_NUM_BIN_CMD_TYPES         4


/**************************************************************************************************/
/*  Common Structure Definitions for Binary Output Cards With 32 or Fewer Channels                */
/**************************************************************************************************/

/*---------------------
 * Command Buffer Structure
 */
typedef struct iioBo32_CommandBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsUInt32            CommandVals;                     /* Mask of commanded values           */
} iioBo32_CommandBuffer;

/*---------------------
 * Readback Buffer Structure
 */
typedef struct iioBo32_DataBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsUInt32            StatusMask;                      /* Mask of readback status values     */
    epicsUInt32            ReadbackVals;                    /* Mask of readback values            */
} iioBo32_DataBuffer;

/*---------------------
 * Configuration Buffer Structure
 */
typedef struct iioBo32_ConfigBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsInt32             CommandBufferIndex;              /* Index to start of command buffer   */
    epicsInt32             DataBufferIndex;                 /* Index to start of data buffer      */
    iio_BoConfigStruct     Config [32];                     /* Binary output configuration data   */
} iioBo32_ConfigBuffer;


/**************************************************************************************************/
/*  Common Structure Definitions for Long Input Cards                                             */
/**************************************************************************************************/

/*---------------------
 * Command Buffer Structure
 */
typedef struct iioLi_DataBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsInt32             Values;                          /* Array of data value                */
} iioLi_DataBuffer;

/**************************************************************************************************/
/*  Common Structure Definitions for Long Output Cards                                            */
/**************************************************************************************************/

/*---------------------
 * Command Buffer Structure
 */
typedef struct iioLo_CommandBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsInt32             CommandVals;                     /* Array of command values            */
} iioLo_CommandBuffer;

/**************************************************************************************************/
/*  Common Stepper Motor Configuration Structure Definitions                                      */
/**************************************************************************************************/

/*---------------------
 * Configuration Buffer Structure
 */
typedef struct iioSm_ConfigBuffer {
    iio_BufferHeader         Header;                        /* Buffer header                      */
    epicsInt32               CommandBufferIndex;            /* Index to start of command buffer   */
    epicsInt32               DataBufferIndex;               /* Index to start of data buffer      */
    epicsUInt32              Config;                        /* Array of configuration words       */
} iioSm_ConfigBuffer;

/*---------------------
 * Define the Sub-Fields Of The Configuration Word
 */
#define IIO_SM_TABLE_MASK             0xff000000        /* Acceleratation Table Index             */
#define IIO_SM_TABLE_SHIFT            24                /*   0 = Constant velocity                */
#define IIO_SM_TABLE_TYPE             epicsUInt8        /*   1 = RICE (400 pps in 100 ms)         */

#define IIO_SM_WIDTH_MASK             0x00ff0000        /* Pulse width (in microseconds)          */
#define IIO_SM_WIDTH_SHIFT            16                /*   0 = Default (50 microseconds)        */
#define IIO_SM_WIDTH_TYPE             epicsUInt8
#define IIO_SM_WIDTH_DEFAULT          50

#define IIO_SM_VELOCITY_MASK          0x0000ffff        /* Final Velocity (actually the inverse)  */
#define IIO_SM_VELOCITY_SHIFT         0                 /*  specified in microseconds between     */
#define IIO_SM_VELOCITY_TYPE          epicsUInt16       /*  pulses                                */


/*---------------------
 * NI 9213 and 9211 Thermocouple types
 */
 
#define UNASSIGNED_THERMOCOUPLE       0
#define TYPE_K_THERMOCOUPLE           1
#define TYPE_J_THERMOCOUPLE           2
#define TYPE_T_THERMOCOUPLE           3

#define NUM_IIO_THERMOCOUPLE_TYPES    4

/*---------------------
 * NI 9217 RTD types
 */
 
#define UNASSIGNED_RTD       0
#define TYPE_100E            1
#define TYPE_1000E           2
#define TYPE_OHMS            3
#define TYPE_100A            4
#define TYPE_1000A           5

#define NUM_IIO_RTD_TYPES    6


/**************************************************************************************************/
/*                            Module Specific Structures and Definitions                          */
/*                                                                                                */
/**************************************************************************************************/


















/**************************************************************************************************/
/*  NI 9474SM Binary Output (Stepper Motor) Card Structures and Definitions                       */
/**************************************************************************************************/

/*---------------------
 * NI 9474SM Configuration Constants
 */
#define NI9474SM_NUM_CHANNEL           4                    /* 4 stepper motor channels           */

/*---------------------
 * NI 9474SM Command Buffer Structure
 */
typedef struct ni9474SM_CommandBuffer {
    iio_BufferHeader       Header;                          /* Buffer header                      */
    epicsInt32             Command [NI9474SM_NUM_CHANNEL];  /* Command Values                     */
} ni9474SM_CommandBuffer;

/*---------------------
 * NI 9474SM Configuration Buffer Structure
 */
typedef struct ni9474SM_ConfigBuffer {
    iio_BufferHeader         Header;                        /* Buffer header                      */
    epicsInt32               CommandBufferIndex;            /* Index to start of command buffer   */
    epicsInt32               DataBufferIndex;               /* Index to start of data buffer      */
    epicsUInt32              Config [NI9474SM_NUM_CHANNEL]; /* Speed & ramp configuration         */
} ni9474SM_ConfigBuffer;



/**************************************************************************************************/
/*                                     Macro Definitions                                          */
/*                                                                                                */

/**************************************************************************************************/
/*  Special Macros to Document Global Vs. Local Routines and Data                                 */
/*  (note that these values can be overridden in the invoking module)                             */
/**************************************************************************************************/

/*---------------------
 * Globally accessible routines
 */
#ifndef GLOBAL_RTN
#define GLOBAL_RTN
#endif

/*---------------------
 * Routines that are normally only locally accessible
 */
#ifndef LOCAL_RTN
#define LOCAL_RTN static
#endif

/*---------------------
 * Data that is normally only locally accessible
 */
#ifndef LOCAL
#define LOCAL static
#endif

/**************************************************************************************************/
/*  Special Macros to Define Symbolic Success/Error Return Codes                                  */
/*  (note that these values can be overridden in the invoking module)                             */
/**************************************************************************************************/

#ifndef OK
#define OK     (0)
#endif

#ifndef ERROR
#define ERROR  (-1)
#endif

#ifndef NULL
#define NULL   ('\0')
#endif

/**************************************************************************************************
|* iioGetSubField () -- Extract Sub-Field From 32-bit Word
|*-------------------------------------------------------------------------------------------------
|*
|* This macro routine extracts a sub-field from a 32-bit word in a byte-order-independent way
|* by using the "TYPE", "MASK", and "SHIFT" field definition macros defined in this header file.
|* The "MASK" and "SHIFT" macros are used to extract the desired field from the word, and the
|* "TYPE" macro is used to typecast the value to the desired type.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      value = iioGetSubField (word, field)
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      word       = The 32-bit word from which the sub-field is to be extracted.
|*      field      = The name of the sub-field to be extracted. This name consists of the
|*                   common prefix (excluding the "_MASK", "_SHIFT", and "_TYPE" characters
|*                   at the end) of the field definition macros that define the desired sub-field.
|*
\**************************************************************************************************/

#define iioGetSubField(word,field) \
    (field##_TYPE) ((word & field##_MASK) >> field##_SHIFT)


/**************************************************************************************************
|* iioPutSubField () -- Modify Sub-Field In A 32-bit Word
|*-------------------------------------------------------------------------------------------------
|*
|* This macro routine writes to a sub-field of a 32-bit word in a byte-order-independent way
|* by using the "MASK", and "SHIFT" field definition macros defined in this header file.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioPutSubField (word, value, field)
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      value      = The value to write into the sub-field.
|*      field      = The name of the sub-field to be written. This name consists of the
|*                   common prefix (excluding the "_MASK", and "_SHIFT", characters at the end)
|*                   of the field definition macros that define the desired sub-field.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      word       = The 32-bit word containing the sub-field to be modified
|*
\**************************************************************************************************/

#define iioPutSubField(word,value,field) \
    word = (word & ~field##_MASK) | ((value << field##_SHIFT) & field##_MASK)

/**************************************************************************************************/
/*  Exported Function Prototypes                                                                  */
/**************************************************************************************************/

epicsUInt8       iioGetConfigure          ();
epicsUInt8       iioSetConfigure          (epicsUInt8);

iio_SlotStruct  *iioGetSlotStruct         (epicsInt32);
void             iioGetAnalogRange        (iio_SlotStruct*, epicsFloat64*, epicsFloat64*);
epicsStatus      iioReadCalibratedAnalog  (iio_SlotStruct*, epicsInt32,    epicsInt32*);
epicsStatus      iioWriteCalibratedAnalog (iio_SlotStruct*, epicsInt32,    epicsInt32);
epicsStatus      iioReadBinary            (iio_SlotStruct*, epicsUInt32,   epicsUInt32*);
void             iioWriteBinary           (iio_SlotStruct*, epicsUInt32,   epicsUInt32, epicsUInt8);
epicsStatus      iioReadLong              (iio_SlotStruct*, epicsUInt32,   epicsInt32*);
void             iioWriteLong             (iio_SlotStruct*, epicsInt32,    epicsInt32);
void             iioBinCmdChanges         (iio_SlotStruct*, epicsUInt32*,  epicsUInt32*);
epicsUInt16      iioGetBinCmdType         (iio_SlotStruct*, epicsInt32);
epicsUInt16      iioGetBinRbSlot          (iio_SlotStruct*, epicsInt32);
epicsStatus      iioChassisReport         (epicsInt32);
epicsStatus      iioCAPIDriverInit        (void);
void             iioGetErrorString        (epicsStatus,     char*);
void             iioPrintError            (epicsStatus);

void             iioLockBuffers           ();
void             iioUnlockBuffers         ();
void             iioWaitDataReady         ();

epicsStatus      iioWriteWave             (iio_SlotStruct* pSlot, epicsUInt32* values, epicsUInt32 channel, epicsUInt32 length);
#endif
