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
|* lvsmIIOLib.c -- LabVIEW Shared Memory Interface for LANSCE Industrial I/O cRIO Applications
|*
|*--------------------------------------------------------------------------------------------------
|* Authors:  Eric Bjorklund (LANSCE)
|* Date:     11 May 2009
|*
|*--------------------------------------------------------------------------------------------------
|* MODIFICATION HISTORY:
|* 11 May 2009  E.Bjorklund     Original
|* 18 May 2010  E.Bjorklund     Add support for long output records
|* 26 May 2010  E.Bjorklund     Added data buffer index to 9474SM configuration buffer
|* 09 Feb 2011  E.Bjorklund     Separated momentary binary outputs into momentary normally open
|*                              and momentary normally closed types.
|* 18 Feb 2011  E.Bjorklund     Added support for NI 9264 16-Channel DAC card.
|* 25 Feb 2011  E.Bjorklund     Added support for NI 9401 8-Channel Binary Input/Output card.
|* 28 Feb 2011  E.Bjorklund     Added configuration error checking and support for DAC
|*                              re-writes after reconfiguration.
|* 04 Mar 2011  E.Bjorklund     Added support for long inputs
|* 08 Mar 2011  E.Bjorklund     Added support for configurable speed stepper motors
|* 28 Mar 2011  E.Bjorklund     Added LabVIEW shared library calls for reading and setting
|*                              the reconfiguration request flag.
|* 27 May 2011  E.Bjorklund     Added iioGetErrorString() routine.
|* 14 Dec 2011  E.Bjorklund     Add configurable pulse width to stepper motors.
|* 14 May 2011  S.Baily     IIO_BUFFER_TYPE_COMMAND    Add support for NI 9208 16-Channel Current Input card.
|* 05 Jul 2012  S.Baily         Add support for NI 9213 16-Channel Thermocouple Input card.
|* 01 Jul 2013  S.Baily         Update documentation to include NI 9265 0-20mA DAC.
|* 01 Jul 2013  S.Baily         Add support for NI 9211 4-Channel Thermocouple Input card.
|* 28 Sep 2016  V.King		Add support for NI 9237 4 channel  Bridge Analog Input Device
|*
|*--------------------------------------------------------------------------------------------------
|* MODULE DESCRIPTION:
|*    This module contains the LabVIEW and NI hardware- specific portions of the EPICS/LabVIEW
|*    shared memory interface for LANSCE Industrial I/O applications.
|*
|*    Three routines are provided for interfacing to the LabVIEW "Call Library Function Node" VI.
|*      o iioGetConfiguration - Read hardware configuration and calibration data provided by the
|*                              FPGA VI.
|*      o iioGetReadbackData  - Get readback data values sent up from the FPGA VI.
|*      o iioSendCommandData  - Send pending EPICS commands to the FPGA VI.
|*
|*    The following NI Compact RIO cards are currently supported by the LANSCE Industrial I/O
|*    Shared Memory Application:
|*      o NI 9205:  16 channel multiplexed ADC (differential input mode only)
|*      o NI 9213:  16 channel multiplexed thermocouple input
|*      o NI 9211:   4 channel multiplexed thermocouple input
|*      o NI 9208:  16 channel multiplexed +/- 22mA current input
|*      o NI 9264:  16 channel +/- 10 volt DAC
|*      o NI 9265:   4 channel  0-20 mA current DAC
|*      o NI 9401    8 channel binary input/output
|*      o NI 9425:  32 channel sinking binary input
|*      o LCS 0001: 32 channel virtual binary input
|*      o NI 9474:   8 channel sourcing binary output (configured for 4 channel stepper motor
|*                     controller)
|*      o NI 9477:  32 channel sinking binary output
|*      o NI 9485    8 channel relay binary output
|*      o NI 9474    8 channel binary output
|*      o NI 9237:   4 channel Bridge Analog Input Device
|*
\**************************************************************************************************/

/**************************************************************************************************/
/*  Other Header Files Required by This File                                                      */
/**************************************************************************************************/

#include <stdlib.h>             /* Standard C library routines and definitions                    */
#include <stdio.h>              /* Standard C I/O routines and definitions                        */
#include <string.h>             /* Standard C string and memory manipulation routines             */

#include <epicsTypes.h>         /* EPICS Architecture-independent type definitions                */
#include <epicsMutex.h>
#include <epicsEvent.h>
#include <epicsThread.h>
#include <errlog.h> 
#include <iocsh.h>

#include <lvsmIIOLib.h>         /* LabVIEW/EPICS Industrial I/O shared memory interface library   */
#include <lvsmIIOTherm.h>       /*  temperature sensing module routines                           */
#include <lvsmIIOAnalog.h>      /*  Analog I/O module routines                                    */
#include <lvsmIIOBinary.h>      /*  Binary I/O module routines                                    */
#include <lvsmIIOCounter.h>     /*  Counter input module routines                                 */
#include <lvsmIIOaao.h>         /*  Array Analog output module routines                           */
#include <epicsExport.h> 

#ifndef WIN32
#define CAPI
#endif

#ifdef CAPI
#include <NiFpga.h>
#endif
/**************************************************************************************************/
/*                                Common Data Area Definitions                                    */
/*                                                                                                */

#ifdef vxWorks

/*---------------------
 * VxWorks-Specific Headers
 */
#include <semLib.h>                     /* VxWorks semaphore library definitions                  */

/*---------------------
 * Routine Scoping for the vxWorks Library
 */
#define LABVIEW_RTN   GLOBAL_RTN        /* LabVIEW interface routines are global                  */
#define EPICS_RTN     GLOBAL_RTN        /* EPICS interface routines are global                    */

/*---------------------
 * VxWorks Constructor Semantics
 */
#define CONSTRUCTOR_RTN(name,priority)      _WRS_CONSTRUCTOR(name,priority)
#define CONSTRUCTOR_RETURN

/*---------------------
 * VxWorks Semaphore Definitions
 */
#define LOCK_BUFFERS(sem)    semTake (sem, WAIT_FOREVER)
#define UNLOCK_BUFFERS(sem)  semGive (sem)
#define SIGNAL_EPICS(sem)    semGive (sem)
#define WAIT_LABVIEW(sem)    semTake (sem, WAIT_FOREVER)


/**************************************************************************************************/
/*  Windows Environment-Specific Definitions                                                      */
/**************************************************************************************************/

#else

#ifdef WIN32
/*---------------------
 * Windows-Specific Headers
 */
#include "windows.h"                            /* Windows definitions                            */

/*---------------------
 * Routine Scoping for the Windows .DLL
 */
#define LABVIEW_RTN   GLOBAL_RTN __declspec(dllexport)     /* LabVIEW interface routines are exported          */
#define EPICS_RTN     GLOBAL_RTN __declspec(dllexport)     /* EPICS interface routines are local             */

/*---------------------
 * Windows Constructor Semantics
 */
#define CONSTRUCTOR_RTN(name,priority) \
         BOOL APIENTRY DllMain( HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)

#define CONSTRUCTOR_RETURN   return TRUE
#else 

#define LABVIEW_RTN   GLOBAL_RTN
#define EPICS_RTN     GLOBAL_RTN

// Linux Constructor Semantics 
#define CONSTRUCTOR_RTN(name,priority) \
         void __attribute__ ((constructor)) name(void)
#define CONSTRUCTOR_RETURN

#endif
/*---------------------
 * Windows Semaphore Definitions (not used)
 */
#define LOCK_BUFFERS(sem) epicsMutexMustLock (sem)
#define UNLOCK_BUFFERS(sem) epicsMutexUnlock (sem)
#define SIGNAL_EPICS(sem) epicsEventSignal (sem)
#define WAIT_LABVIEW(sem) epicsEventMustWait (sem)

#ifndef FALSE
#define FALSE 0
#endif
#ifndef TRUE
#define TRUE 1
#endif

#endif


/**************************************************************************************************/
/*  Shared Memory Data Areas                                                                      */
/**************************************************************************************************/

LOCAL epicsUInt32      CommandBuffer [IIO_BUFFER_SIZE]; /* Command buffer shared memory area      */
LOCAL epicsUInt32      DataBuffer    [IIO_BUFFER_SIZE]; /* Data buffer shared memory area         */
LOCAL epicsUInt32      ConfigBuffer  [IIO_BUFFER_SIZE]; /* Config buffer shared memory area       */
LOCAL epicsUInt32      MsgFIFOBuffer [IIO_MSG_BUFFER_SIZE]; /* Config buffer shared memory area       */

LOCAL iio_SlotStruct   SlotStruct    [IIO_MAX_SLOTS+1]; /* Card/Slot Information                  */

LOCAL epicsInt32       CommandBufferSize;               /* Number of words in the CommandBuffer   */
LOCAL epicsUInt8       ConfigureFlag = FALSE;           /* Reconfiguration request flag           */
LOCAL epicsUInt8       DriverInitialized=FALSE;         /* Configuration data read once flag      */
/**************************************************************************************************/
/*  LabVIEW/EPICS Synchronization Semaphores                                                      */
/**************************************************************************************************/
#ifdef vxWorks
LOCAL void* iioBufferLock = NULL;     /* Mutex to guard the shared memory buffers               */
LOCAL void* iioDataReady  = NULL;     /* Signal EPICS that data is ready                        */
#else
LOCAL epicsMutexId iioBufferLock = NULL;     /* Mutex to guard the shared memory buffers               */
LOCAL epicsEventId iioDataReady  = NULL;     /* Signal EPICS that data is ready                        */
#endif
/**************************************************************************************************/
/*  Text Descriptions For Enumerated Types                                                        */
/**************************************************************************************************/

/*=====================
 * Card I/O Type
 */
LOCAL char  *iioTypeString [IIO_NUM_IO_TYPES] = {
    "Analog Input",
    "Analog Output",
    "Binary Input",
    "Binary Output",
    "Stepper Motor Control",
    "Counter",
    "Thermocouple Input",
    "Binary I/O",
    "Waveform"
};


/*=====================
 * Stepper Motor Acceleration Table Definitions
 */
#define IIO_NUM_SM_TABLES    2

LOCAL char *iioSmTableString [IIO_NUM_SM_TABLES] = {
    "Constant Velocity",
    "RICE (400 pps in 100 ms)"
};

/**************************************************************************************************/
/*  Module-Specific Constants                                                                     */
/**************************************************************************************************/


/**************************************************************************************************/
/*                              Local Function Prototype Definitions                              */
/*                                                                                                */


/**************************************************************************************************/
/*  Prototypes for Local Utility Routines                                                         */
/**************************************************************************************************/

LOCAL_RTN void          buildBufferHeader      (iio_BufferHeader*, epicsUInt8, epicsUInt8,
                                                epicsUInt8, epicsUInt8, epicsUInt32);
                                                
LOCAL_RTN void buildMsgHeader (epicsUInt32 *pHeader, epicsUInt8 MsgType, epicsUInt8 SlotNumber,
                               epicsUInt8 Msg, epicsUInt8 WordCount);

LOCAL_RTN epicsStatus   iioLi_ReadLong         (iio_SlotStruct*, epicsInt32, epicsInt32*);

LOCAL_RTN void          iioLo_WriteLong        (iio_SlotStruct*, epicsInt32, epicsInt32);

LOCAL_RTN void          iioSm_Report           (iio_SlotStruct*);

/**************************************************************************************************/
/*  Prototypes for Hardware-Specific Utility Routines                                             */
/**************************************************************************************************/

/*=====================
 * NI 9474 8-Channel Sourcing Binary Output Card
 */

LOCAL_RTN void          ni9474SM_ClearCommands  (iio_SlotStruct *);

/**************************************************************************************************/
/*                                 Library Initialization Code                                    */
/*                                                                                                */


/**************************************************************************************************
|* lvsmIIOLibInit () -- Initialize the Shared Memory Library
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   o Create the mutex and signal semaphores used to synchronize between LabVIEW and EPICS.
|*   o Zero out the shared memory buffers.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the operating system when the lvsmIIOLib library is loaded
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT OUTPUTS:
|*      CommandBufferSize = (epicsInt32)       Number of command buffer words to send to the FPGA VI
|*      CommandBuffer     = (epicsUInt32[])    Command Buffer shared memory area
|*      DataBuffer        = (epicsUInt32[])    Data Buffer shared memory area.
|*      ConfigBuffer      = (epicsUInt32[])    Configuration Buffer shared memory area
|*      SlotStruct        = (iio_SlotStruct[]) Slot/Card information shared memory area
|*      ConfigureFlag     = (epicsUInt8)       Reconfiguration request flag
|*      iioBufferLock     = (SEM_ID)           Mutex for locking shared buffers
|*      iioDataReady      = (SEM_ID)           Binary semaphore to signal data ready
|*
\**************************************************************************************************/

CONSTRUCTOR_RTN (lvsmIIOLibInit, 101)
{
#ifdef vxWorks

   /*---------------------
    * Create the mutual exclusion and signaling semaphores
    */
    iioBufferLock = semMCreate (SEM_Q_PRIORITY | SEM_INVERSION_SAFE | SEM_DELETE_SAFE);
    iioDataReady  = semBCreate (SEM_Q_FIFO, SEM_EMPTY);
#else

    iioBufferLock = epicsMutexMustCreate();
    iioDataReady  = epicsEventMustCreate(epicsEventEmpty);
#endif

   /*---------------------
    * Zero out the shared memory buffers
    */
    memset (CommandBuffer, 0, sizeof(CommandBuffer));
    memset (DataBuffer,    0, sizeof(DataBuffer));
    memset (ConfigBuffer,  0, sizeof(ConfigBuffer));
    memset (SlotStruct,    0, sizeof(SlotStruct));

   /*---------------------
    * Clear the reconfiguration request flag
    */
    ConfigureFlag = FALSE;

   /*---------------------
    * Display initialization complete message and return
    */
    printf ("lvsmIIOLib Library Initialized\n");
    CONSTRUCTOR_RETURN;

}/*end lvsmIIOLibInit()*/
/**************************************************************************************************/
/*                        Routines Called From the LabVIEW RTC VI                                 */
/*                                                                                                */

/**************************************************************************************************
|* iioGetConfigure () -- Retrieve the Value of the Reconfiguration Request Flag
|*-------------------------------------------------------------------------------------------------
|*
|* This routine can be called from the LabVIEW RTC VI, EPICS device support, or the vxWorks kernel.
|* It is called by the LabVIEW RTC VI to monitor the reconfiguration request flag.  If it finds
|* the request flag set, the RTC VI will initiate an IIO reconfiguration request.  When the
|* When the reconfiguration completes, the RTC VI will reset the value of the reconfiguration
|* request flag.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      flag = iioGetConfigure ();
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      flag                = (epicsUInt8)    Set to TRUE to initiate a reconfiguration request.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      flag                = (epicsUInt8)    The value of the reconfiguration request flag
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT INPUTS:
|*      ConfigureFlag       = (epicsUInt8)    Reconfiguration request flag
|*                                            (a shared memory resource)
|*
\**************************************************************************************************/

LABVIEW_RTN
epicsUInt8 iioGetConfigure () {

    epicsUInt8   flag;         /* Configuration request flag value                                */

   /*====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    LOCK_BUFFERS (iioBufferLock);

    flag = ConfigureFlag;

    UNLOCK_BUFFERS (iioBufferLock);
   /*
    * End of Critical Section:
    *====================================================================*/

   /*---------------------
    * Return the value of the configuration request flag
    */
    return flag;

}/*end iioGetConfigure()*/

/**************************************************************************************************
|* iioSetConfigure () -- Set/Reset the Value of the Reconfiguration Request Flag
|*-------------------------------------------------------------------------------------------------
|*
|* This routine can be called from the LabVIEW RTC VI, EPICS device support, or the vxWorks kernel.
|* The reconfiguration request flag is monitored by the LabVIEW RTC VI.  When it is externally set
|* (e.g from an EPICS record), the RTC VI will initiate an IIO reconfiguration request.  When the
|* When the reconfiguration completes, the RTC VI will reset the value of the reconfiguration
|* request flag.
|*
|* This routine returns the previous value of the reconfiguration request flag in case it is
|* ever needed for a "test and set" operation.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      previous = iioSetConfigure (flag);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      flag                = (epicsUInt8)    Set to TRUE to initiate a reconfiguration request.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      previous            = (epicsUInt8)    Previous value of the reconfiguration request flag
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT OUTPUTS:
|*      ConfigureFlag       = (epicsUInt8)    Reconfiguration request flag
|*                                            (a shared memory resource)
|*
\**************************************************************************************************/

LABVIEW_RTN
epicsUInt8 iioSetConfigure (epicsUInt8 flag) {

    epicsUInt8   oldFlag;       /* Previous configuration request flag value                      */

   /*====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    LOCK_BUFFERS (iioBufferLock);

   /*---------------------
    * Get the old value of the flag and set the new value
    */
    oldFlag = ConfigureFlag;
    ConfigureFlag = flag ? TRUE : FALSE;

    UNLOCK_BUFFERS (iioBufferLock);
   /*
    * End of Critical Section:
    *====================================================================*/

   /*---------------------
    * Return the previous value of the configuration request flag
    */
    return oldFlag;

}/*end iioSetConfigure()*/

/**************************************************************************************************
|* iioGetConfiguration () -- Read Configuration Data From the LabVIEW RTC VI
|*-------------------------------------------------------------------------------------------------
|*
|* This routine is called from the LabVIEW RTC VI at the end of a configuration (or reconfiguration)
|* cycle.  It reads the configuration data from the LabVIEW VI, parses it, and makes it available
|* to the EPICS Device Support routines.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   o Zero out the shared ConfigBuffer and SlotStruct shared memory areas
|*   o Copy the configuration buffer from the LabVIEW VI into the ConfigBuffer shared memory area.
|*   o Parse the configuration buffer and re-build the SlotStruct shared memory area.
|*   o Build the buffer header structures for all command buffers.
|*   o Compute the number of command buffer words to send to the FPGA VI.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioGetConfiguration (LabVIEW_Status, &LabVIEW_ConfigBuffer, NumWords);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      LabVIEW_Status        = (epicsInt32)       Status value from the LabVIEW Data FIFO read.
|*
|*      LabVIEW_ConfigBuffer  = (epicsUInt32 *)    Pointer to the configuration buffer from the
|*                                                 LabVIEW RTC VI.
|*
|*      NumWords              = (epicsInt32)       Number of 32-bit words to transfer from the
|*                                                 LabVIEW RTC VI's configuration buffer.
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT OUTPUTS:
|*      CommandBufferSize     = (epicsInt32)       Size of CommandBuffer are in 32-bit words
|*      ConfigBuffer          = (epicsUInt32[])    Configuration Buffer shared memory area
|*      SlotStruct            = (iio_SlotStruct[]) Slot/Card information shared memory area
|*
\**************************************************************************************************/

LABVIEW_RTN
void iioGetConfiguration (

   /*---------------------
    * Argument declarations
    */
    epicsInt32    LabVIEW_Status,               /* Status of the LabVIEW FIFO read                */
    epicsUInt32  *LabVIEW_ConfigBuffer,         /* Address of the data read from the Data FIFO    */
    epicsInt32    NumWords)                     /* Number of 32-bit words read from the data FIFO */
{
   /*---------------------
    * Local Variables
    */
    epicsInt32              BufferEnd;          /* Ending index for slots command buffer area     */
    epicsUInt8              BufferFound;        /* TRUE when a valid card config buffer is found  */
    epicsUInt8              BufferType;         /* "Buffer Type" field from the header            */
    epicsUInt8              Count;              /* "Data Word Count" field from the header        */
    iio_BufferHeader       *Header;             /* Pointer to the card config buffer's header     */
    epicsInt32              i;                  /* Loop counter                                   */
    epicsInt32              index;              /* Index into the ConfigBuffer shared memory area */
    epicsUInt8              ioType;             /* "I/O Type" field from the header               */
    epicsUInt8              SlotNum;            /* "Slot Number" field from the header            */
    iio_SlotStruct         *pSlot;              /* Pointer to a slot structure                    */
    epicsUInt32*            MiscBuffer[IIO_MAX_SLOTS+1];   /* Pointers to Misc Buffers            */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Sanity check on the number of words to transfer
    */
    if (NumWords > IIO_BUFFER_SIZE)
        NumWords = IIO_BUFFER_SIZE;

   /*====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    LOCK_BUFFERS (iioBufferLock);


    for (i=0;  i <= IIO_MAX_SLOTS;  i++) MiscBuffer[i]= SlotStruct[i].MiscBuffer; /* Store pointers to Misc buffers incase this is a reconfigure */
   /*---------------------
    * Erase the current contents of the configuration buffer and slot information shared buffers
    */
    memset (ConfigBuffer, 0, sizeof(ConfigBuffer));
    memset (SlotStruct,   0, sizeof(SlotStruct));

   /*---------------------
    * Initialize slot status to "Not Configured"
    */
    for (i=0;  i <= IIO_MAX_SLOTS;  i++) {
        SlotStruct[i].SlotStatus = IIO_ERROR_NOT_CONFIGURED;
        SlotStruct[i].MiscBuffer = MiscBuffer[i]; /* restore pointers to Misc buffers in case this is a reconfigure */
    }

   /*---------------------
    * If the RTC VI got an error reading the Config Out FIFO, then just quit.
    */
    if (0 != LabVIEW_Status) {
        for (i=0;  i <= IIO_MAX_SLOTS;  i++)
            SlotStruct[i].SlotStatus = LabVIEW_Status;

        UNLOCK_BUFFERS (iioBufferLock);
        return;
    }/*end if RTC VI had an error reading the Config Out FIFO*/

   /*---------------------
    * Always send at least one word of command data, since that is what the protocol expects.
    */
    CommandBufferSize = 1;

   /*---------------------
    * Copy the configuration buffer from LabVIEW to our shared memory buffer.
    */
    for (index=0;  index < NumWords;  index++) {
        ConfigBuffer[index] = LabVIEW_ConfigBuffer[index];
    }/*end copying the LabVIEW configuration buffer*/

   /*---------------------
    * Loop to reconstruct the ConfigBuffer and SlotStruct shared memory areas from the configuration
    * information we just read from LabVIEW.
    */
    index = 0;
    while (index < NumWords) {

       /*---------------------
        * At this point in the code, we should always be pointing to a valid card
        * configuration buffer.
        */
        BufferFound = FALSE;
        Header = (iio_BufferHeader *) &(ConfigBuffer[index]);

       /*---------------------
        * Extract the buffer type, slot number, card I/O type, and data word count
        * from the buffer header.
        */
        BufferType = iioGetSubField (Header->Header, IIO_HEADER_BUFFER_TYPE);
        SlotNum    = iioGetSubField (Header->Header, IIO_HEADER_SLOT);
        ioType     = iioGetSubField (Header->Header, IIO_HEADER_IO_TYPE);
        Count      = iioGetSubField (Header->Header, IIO_HEADER_COUNT);

       /*---------------------
        * Make sure that the buffer type is "Configuration Buffer"
        */
        if (IIO_BUFFER_TYPE_CONFIGURE != BufferType) {
            index++;
            continue;
        }/*end if this is not a configuration buffer*/

       /*---------------------
        * Make sure the slot number is valid.
        */
        if (SlotNum > IIO_MAX_SLOTS) {
            index++;
            continue;
        }/*end if slot number is not valid*/

       /*---------------------
        * Set pointer to the Slot Structure we wish to initialize.
        * Store the configuration status.
        * Perform card-specific initialization.
        */
        pSlot = &SlotStruct[SlotNum];
        pSlot->SlotStatus = Header->Status;

        switch (Header->CardID) {

            /**************************************************************************************/
            /* NI 9213 Thermocouple Input (ADC) Card                                              */
            /**************************************************************************************/

            case 9213:
                if (IIO_IO_TYPE_THERMOCOUPLE == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9213_ConfigBuffer *pBuffer9213 = (ni9213_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9213_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9213->DataBufferIndex]);
                    BufferFound = TRUE;

                }/*end if this is a confirmed 9213 thermocouple input configuration buffer*/

                break;
            /**************************************************************************************/
            /* NI 9211 Thermocouple Input (ADC) Card                                              */
            /**************************************************************************************/

            case 9211:
                if (IIO_IO_TYPE_THERMOCOUPLE == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9211_ConfigBuffer *pBuffer9211 = (ni9211_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9211_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9211->DataBufferIndex]);
                    BufferFound = TRUE;

                }/*end if this is a confirmed 9211 thermocouple input configuration buffer*/

                break;
                 
            /**************************************************************************************/
            /* NI 9217 Analog Input (ADC) Card                                                    */
            /**************************************************************************************/

            case 9217:
                if (IIO_IO_TYPE_THERMOCOUPLE == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9217_ConfigBuffer *pBuffer9217 = (ni9217_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9217_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9217->DataBufferIndex]);

                   /*---------------------
                    * Compute the calibration factors for each channel
                    */
                    for (i = 0;  i < NI9217_NUM_CHANNEL;  i++) {
                        pBuffer9217->CalDouble[i].LSB
                            = pBuffer9217->CalInteger[i].LSB * NI9217_SCALE_LSB;
                        pBuffer9217->CalDouble[i].Offset
                            = pBuffer9217->CalInteger[i].Offset * NI9217_SCALE_OFFSET;
                    }/*end compute calibration for each range*/

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9217 thermometer input configuration buffer*/

               
            /**************************************************************************************/
            /* NI 9208 Analog Input (ADC) Card                                                    */
            /**************************************************************************************/

            case 9208:
                if (IIO_IO_TYPE_ANALOG_IN == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9208_ConfigBuffer *pBuffer9208 = (ni9208_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9208_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9208->DataBufferIndex]);
                     
                    BufferFound = TRUE;

                }/*end if this is a confirmed 9208 analog input configuration buffer*/

                break;

            
            /**************************************************************************************/
            /* NI 9205 Analog Input (ADC) Card                                                    */
            /**************************************************************************************/

            case 9205:
                if (IIO_IO_TYPE_ANALOG_IN == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9205_ConfigBuffer *pBuffer9205 = (ni9205_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9205_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9205->DataBufferIndex]);

                   /*---------------------
                    * Compute the calibration factors for each range
                    */
                    for (i = 0;  i < NI9205_NUM_RANGE;  i++) {
                        pBuffer9205->CalDouble[i].LSB
                            = pBuffer9205->CalInteger[i].LSB * NI9205_SCALE_LSB;
                        pBuffer9205->CalDouble[i].Offset
                            = pBuffer9205->CalInteger[i].Offset * NI9205_SCALE_OFFSET;
                    }/*end compute calibration for each range*/
                       
                    BufferFound = TRUE;

                }/*end if this is a confirmed 9205 analog input configuration buffer*/

                break;

            /**************************************************************************************/
            /* NI 9264 Analog Output (DAC) Card                                                   */
            /**************************************************************************************/

            case 9264:
                if (IIO_IO_TYPE_ANALOG_OUT == ioType) {

                   /*---------------------
                    * Get pointers to the configuration, command, and data buffers for this card
                    */
                    ni9264_ConfigBuffer   *pConfigBuffer  =  /* Pointer to 9264 config buffer     */
                      (ni9264_ConfigBuffer *)Header;

                    ni9264_CommandBuffer  *pCommandBuffer =  /* Pointer to 9264 command buffer    */
                      (ni9264_CommandBuffer *) &(CommandBuffer[pConfigBuffer->CommandBufferIndex]);

                    ni9264_DataBuffer     *pDataBuffer    =  /* Pointer to 9264 data buffer       */
                      (ni9264_DataBuffer *) &(DataBuffer[pConfigBuffer->DataBufferIndex]);

                   /*---------------------
                    * Initialize the slot structure
                    */
                    pSlot->NumChan       = NI9264_NUM_CHANNEL;
                    pSlot->CommandBuffer = (epicsUInt32 *)pCommandBuffer;
                    pSlot->DataBuffer    = (epicsUInt32 *)pDataBuffer;

                   /*---------------------
                    * Compute the scaled calibration factors for each channel
                    */
                    for (i = 0;  i < NI9264_NUM_CHANNEL;  i++) {
                        pConfigBuffer->CalScaled[i].LSB =
                              pConfigBuffer->CalInteger[i].LSB
                            * NI9264_SCALE_LSB
                            * NI9264_SCALE_RAW;
                        pConfigBuffer->CalScaled[i].Offset =
                              pConfigBuffer->CalInteger[i].Offset
                            * NI9264_SCALE_OFFSET
                            * NI9264_SCALE_RAW;
                    }/*end compute calibration for each range*/
                       
                   /*---------------------
                    * Copy the current DAC settings into the command and data buffers
                    */
                    for (i = 0;  i < NI9264_NUM_CHANNEL/2;  i++) {
                        pCommandBuffer->Value[i] = pConfigBuffer->InitVal[i];
                        pDataBuffer->Value[i]    = pConfigBuffer->InitVal[i];
                    }/*end copy DAC settings*/

                   /*---------------------
                    * Build the Command Buffer Header
                    */
                    buildBufferHeader (
                        (iio_BufferHeader *)pSlot->CommandBuffer, /* Buffer Header Address        */
                        IIO_BUFFER_TYPE_COMMAND,                  /* Buffer Type = "Command"      */
                        SlotNum,                                  /* Card's slot number           */
                        ioType,                                   /* Card's I/O type              */
                        NI9264_NUM_CHANNEL,                       /* Command Values               */
                        Header->CardID);                          /* Card's card ID number        */

                   /*---------------------
                    * If there was no configuration error, Mark this slot as needing
                    * a reconfiguration re-write to set all the channels using the
                    * (possibly) new calibration constants.
                    */
                    if (0 == pSlot->SlotStatus)
                        pSlot->SlotStatus = IIO_ERROR_RECONFIGURE;

                   /*---------------------
                    * Compute the ending index for this slot's command buffer
                    * and use it to compute the number of CommandBuffer words
                    * to send to the FPGA VI.
                    */
                    BufferEnd = pConfigBuffer->CommandBufferIndex +
                                IIO_HEADER_SIZE +
                                NI9264_NUM_CHANNEL;
                    if (BufferEnd > CommandBufferSize)
                        CommandBufferSize = BufferEnd;

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9264 analog input configuration buffer*/

                break;
            case 9265:
                if (IIO_IO_TYPE_ANALOG_OUT == ioType) {

                   /*---------------------
                    * Get pointers to the configuration, command, and data buffers for this card
                    */
                    ni9265_ConfigBuffer   *pConfigBuffer  =  /* Pointer to 9265 config buffer     */
                      (ni9265_ConfigBuffer *)Header;

                    ni9265_CommandBuffer  *pCommandBuffer =  /* Pointer to 9265 command buffer    */
                      (ni9265_CommandBuffer *) &(CommandBuffer[pConfigBuffer->CommandBufferIndex]);

                    ni9265_DataBuffer     *pDataBuffer    =  /* Pointer to 9265 data buffer       */
                      (ni9265_DataBuffer *) &(DataBuffer[pConfigBuffer->DataBufferIndex]);

                   /*---------------------
                    * Initialize the slot structure
                    */
                    pSlot->NumChan       = NI9265_NUM_CHANNEL;
                    pSlot->CommandBuffer = (epicsUInt32 *)pCommandBuffer;
                    pSlot->DataBuffer    = (epicsUInt32 *)pDataBuffer;

                   /*---------------------
                    * Compute the scaled calibration factors for each channel
                    */
                    for (i = 0;  i < NI9265_NUM_CHANNEL;  i++) {
                        pConfigBuffer->CalScaled[i].LSB =
                              pConfigBuffer->CalInteger[i].LSB
                            * NI9265_SCALE_LSB
                            * NI9265_SCALE_RAW;
                        pConfigBuffer->CalScaled[i].Offset =
                              pConfigBuffer->CalInteger[i].Offset
                            * NI9265_SCALE_OFFSET
                            * NI9265_SCALE_RAW;
                    }/*end compute calibration for each range*/
                       
                   /*---------------------
                    * Copy the current DAC settings into the command and data buffers
                    */
                    for (i = 0;  i < NI9265_NUM_CHANNEL;  i++) {
                        pCommandBuffer->Value[i] = pConfigBuffer->InitVal[i];
                        pDataBuffer->Value[i]    = pConfigBuffer->InitVal[i];
                    }/*end copy DAC settings*/

                   /*---------------------
                    * Build the Command Buffer Header
                    */
                    buildBufferHeader (
                        (iio_BufferHeader *)pSlot->CommandBuffer, /* Buffer Header Address        */
                        IIO_BUFFER_TYPE_COMMAND,                  /* Buffer Type = "Command"      */
                        SlotNum,                                  /* Card's slot number           */
                        ioType,                                   /* Card's I/O type              */
                        NI9265_NUM_CHANNEL,                       /* Command Values               */
                        Header->CardID);                          /* Card's card ID number        */

                   /*---------------------
                    * If there was no configuration error, Mark this slot as needing
                    * a reconfiguration re-write to set all the channels using the
                    * (possibly) new calibration constants.
                    */
                    if (0 == pSlot->SlotStatus)
                        pSlot->SlotStatus = IIO_ERROR_RECONFIGURE;

                   /*---------------------
                    * Compute the ending index for this slot's command buffer
                    * and use it to compute the number of CommandBuffer words
                    * to send to the FPGA VI.
                    */
                    BufferEnd = pConfigBuffer->CommandBufferIndex +
                                IIO_HEADER_SIZE +
                                NI9265_NUM_CHANNEL;
                    if (BufferEnd > CommandBufferSize)
                        CommandBufferSize = BufferEnd;

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9265 analog input configuration buffer*/

                break;
            /**************************************************************************************/
            /* NI 9401 Binary Input Card Configured As An 8-Channel Frequency Counter             */
            /**************************************************************************************/

            case 9401:
                if (IIO_IO_TYPE_COUNTER == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9401C_ConfigBuffer *pBuffer9401C = (ni9401C_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9401C_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9401C->DataBufferIndex]);

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9401 counter configuration buffer*/
                if (IIO_IO_TYPE_ANALOG_IN == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9401M_ConfigBuffer *pBuffer9401M = (ni9401M_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9401M_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9401M->DataBufferIndex]);

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9401 manchester configuration buffer*/

                break;

            /**************************************************************************************/
            /* NI 9425 Binary Input Card                                                          */
            /**************************************************************************************/

            case 9425:
                if (IIO_IO_TYPE_BINARY_IN == ioType) {
                    ni9425_ConfigBuffer *pBuffer9425 = (ni9425_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9425_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9425->DataBufferIndex]);
                    BufferFound = TRUE;
                }/*end if this is a confirmed 9425 binary input configuration buffer*/
		
                if (IIO_IO_TYPE_COUNTER == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9425C_ConfigBuffer *pBuffer9425C = (ni9425C_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9425C_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9425C->DataBufferIndex]);

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9425 counter configuration buffer*/

                break;
            case 9262:
                if (IIO_IO_TYPE_WAVE_OUT == ioType) {
                    ni9262_ConfigBuffer *pBuffer9262 = (ni9262_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9262_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9262->DataBufferIndex]);
                    printf ("9262 data buffer &(DataBuffer[pBuffer9262->DataBufferIndex]).\n");
                    
                   /*---------------------
                    * Compute the calibration factors for each channel
                    */
                    for (i = 0;  i < NI9262_NUM_CHANNEL;  i++) {
                        pBuffer9262->CalScaled[i].LSB
                            = pBuffer9262->CalInteger[i].LSB * NI9262_SCALE_LSB * NI9262_SCALE_RAW;
                        pBuffer9262->CalScaled[i].Offset
                            = pBuffer9262->CalInteger[i].Offset * NI9262_SCALE_OFFSET * NI9262_SCALE_RAW;
                    }/*end compute calibration for each range*/
                    
                    BufferFound = TRUE;
                }/*end if this is a confirmed 9262 wave out configuration buffer*/

                break;

            /**************************************************************************************/
            /* LCS 0001 Binary Input Card                                                         */
            /**************************************************************************************/

            case 0001:
                if (IIO_IO_TYPE_BINARY_IN == ioType) {
                    lcs0001_ConfigBuffer *pBuffer0001 = (lcs0001_ConfigBuffer *)Header;
                    pSlot->NumChan = LCS0001_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer0001->DataBufferIndex]);
                    BufferFound = TRUE;
                }/*end if this is a confirmed 0001 binary input configuration buffer*/

                break;

            /**************************************************************************************/
            /* NI 9475 Binary Input/Output Card                                                          */
            /**************************************************************************************/

            case 9375:
                if (IIO_IO_TYPE_BINARYIO == ioType) {
                    ni9375_ConfigBuffer *pBuffer9375 = (ni9375_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9375_NUM_CHANNEL;
                    pSlot->CommandBuffer =  &(CommandBuffer[pBuffer9375->CommandBufferIndex]);
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9375->DataBufferIndex]);
                    
                    /*---------------------
                    * Build the Command Buffer Header
                    */
                    buildBufferHeader (
                        (iio_BufferHeader *)pSlot->CommandBuffer, /* Buffer Header Address        */
                        IIO_BUFFER_TYPE_COMMAND,                  /* Buffer Type = "Command"      */
                        SlotNum,                                  /* Card's slot number           */
                        ioType,                                   /* Card's I/O type              */
                        1,                                        /* Command Values               */
                        Header->CardID);                          /* Card's card ID number        */

                   /*---------------------
                    * Compute the ending index for this slot's command buffer
                    * and use it to compute the number of CommandBuffer words
                    * to send to the FPGA VI.
                    */
                    BufferEnd = pBuffer9375->CommandBufferIndex +
                                IIO_HEADER_SIZE +
                                1;
                    if (BufferEnd > CommandBufferSize)
                        CommandBufferSize = BufferEnd;                  
                    
                    BufferFound = TRUE;
                }/*end if this is a confirmed 9375 binary I/O configuration buffer*/

                break;
            
            /**************************************************************************************/
            /* NI 9474 Binary Output Card Used As Stepper Motor Controller or Binary output       */
            /**************************************************************************************/

            case 9474:
                if (IIO_IO_TYPE_STEPPER_MOTOR == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */

                    ni9474SM_ConfigBuffer *pBuffer9474SM = (ni9474SM_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9474SM_NUM_CHANNEL;
                    pSlot->CommandBuffer = &(CommandBuffer[pBuffer9474SM->CommandBufferIndex]);
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9474SM->DataBufferIndex]);

                   /*---------------------
                    * Build the Command Buffer Header
                    */
                    buildBufferHeader (
                        (iio_BufferHeader *)pSlot->CommandBuffer, /* Buffer Header Address        */
                        IIO_BUFFER_TYPE_COMMAND,                  /* Buffer Type = "Command"      */
                        SlotNum,                                  /* Card's slot number           */
                        ioType,                                   /* Card's I/O type              */
                        NI9474SM_NUM_CHANNEL,                     /* 1 command word per channel   */
                        Header->CardID);                          /* Card's card ID number        */

                   /*---------------------
                    * Compute the ending index for this slot's command buffer
                    * and use it to compute the number of CommandBuffer words
                    * to send to the FPGA VI.
                    */
                    BufferEnd = pBuffer9474SM->CommandBufferIndex +
                                IIO_HEADER_SIZE +
                                NI9474SM_NUM_CHANNEL;
                    if (BufferEnd > CommandBufferSize)
                        CommandBufferSize = BufferEnd;

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9474 stepper motor configuration buffer*/
                else if (IIO_IO_TYPE_BINARY_OUT == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9474_ConfigBuffer *pBuffer9474 = (ni9474_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9474_NUM_CHANNEL;
                    pSlot->CommandBuffer = &(CommandBuffer[pBuffer9474->CommandBufferIndex]);
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9474->DataBufferIndex]);

                   /*---------------------
                    * Build the Command Buffer Header
                    */
                    buildBufferHeader (
                        (iio_BufferHeader *)pSlot->CommandBuffer, /* Buffer Header Address        */
                        IIO_BUFFER_TYPE_COMMAND,                  /* Buffer Type = "Command"      */
                        SlotNum,                                  /* Card's slot number           */
                        ioType,                                   /* Card's I/O type              */
                        1,                                        /* Command Values               */
                        Header->CardID);                          /* Card's card ID number        */

                   /*---------------------
                    * Compute the ending index for this slot's command buffer
                    * and use it to compute the number of CommandBuffer words
                    * to send to the FPGA VI.
                    */
                    BufferEnd = pBuffer9474->CommandBufferIndex +
                                IIO_HEADER_SIZE +
                                1;
                    if (BufferEnd > CommandBufferSize)
                        CommandBufferSize = BufferEnd;

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9474 binary output configuration buffer*/

                break;

            /**************************************************************************************/
            /* NI 9477 Binary Output Card                                                         */
            /**************************************************************************************/

            case 9477:
                if (IIO_IO_TYPE_BINARY_OUT == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9477_ConfigBuffer *pBuffer9477 = (ni9477_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9477_NUM_CHANNEL;
                    pSlot->CommandBuffer = &(CommandBuffer[pBuffer9477->CommandBufferIndex]);
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9477->DataBufferIndex]);

                   /*---------------------
                    * Build the Command Buffer Header
                    */
                    buildBufferHeader (
                        (iio_BufferHeader *)pSlot->CommandBuffer, /* Buffer Header Address        */
                        IIO_BUFFER_TYPE_COMMAND,                  /* Buffer Type = "Command"      */
                        SlotNum,                                  /* Card's slot number           */
                        ioType,                                   /* Card's I/O type              */
                        1,                                        /* Command Values               */
                        Header->CardID);                          /* Card's card ID number        */

                   /*---------------------
                    * Compute the ending index for this slot's command buffer
                    * and use it to compute the number of CommandBuffer words
                    * to send to the FPGA VI.
                    */
                    BufferEnd = pBuffer9477->CommandBufferIndex +
                                IIO_HEADER_SIZE +
                                1;
                    if (BufferEnd > CommandBufferSize)
                        CommandBufferSize = BufferEnd;

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9477 binary output configuration buffer*/

                break;

            /**************************************************************************************/
            /* NI 9485 Binary Output Card                                                         */
            /**************************************************************************************/

            case 9485:
                if (IIO_IO_TYPE_BINARY_OUT == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9485_ConfigBuffer *pBuffer9485 = (ni9485_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9485_NUM_CHANNEL;
                    pSlot->CommandBuffer = &(CommandBuffer[pBuffer9485->CommandBufferIndex]);
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9485->DataBufferIndex]);

                   /*---------------------
                    * Build the Command Buffer Header
                    */
                    buildBufferHeader (
                        (iio_BufferHeader *)pSlot->CommandBuffer, /* Buffer Header Address        */
                        IIO_BUFFER_TYPE_COMMAND,                  /* Buffer Type = "Command"      */
                        SlotNum,                                  /* Card's slot number           */
                        ioType,                                   /* Card's I/O type              */
                        1,                                        /* Command Values               */
                        Header->CardID);                          /* Card's card ID number        */

                   /*---------------------
                    * Compute the ending index for this slot's command buffer
                    * and use it to compute the number of CommandBuffer words
                    * to send to the FPGA VI.
                    */
                    BufferEnd = pBuffer9485->CommandBufferIndex +
                                IIO_HEADER_SIZE +
                                1;
                    if (BufferEnd > CommandBufferSize)
                        CommandBufferSize = BufferEnd;

                    BufferFound = TRUE;

                }/*end if this is a confirmed 9485 binary output configuration buffer*/

                break;
     	    /**************************************************************************************/
            /* NI 9237 Analog Input (ADC) Card                                                    */
            /**************************************************************************************/

            case 9237:
                if (IIO_IO_TYPE_ANALOG_IN == ioType) {

                   /*---------------------
                    * Initialize the slot structure
                    */
                    ni9237_ConfigBuffer *pBuffer9237 = (ni9237_ConfigBuffer *)Header;
                    pSlot->NumChan = NI9237_NUM_CHANNEL;
                    pSlot->CommandBuffer = NULL;
                    pSlot->DataBuffer = &(DataBuffer[pBuffer9237->DataBufferIndex]);

                   /*---------------------
                    * Compute the calibration factors for each range
                    */
                    for (i = 0;  i < NI9237_NUM_CHANNEL;  i++) {
                        pBuffer9237->CalDouble[i].LSB
                            = pBuffer9237->CalInteger[i].LSB * NI9237_SCALE_LSB;
                        pBuffer9237->CalDouble[i].Offset
                            = pBuffer9237->CalInteger[i].Offset * NI9237_SCALE_OFFSET;
                    }/*end compute calibration for each range*/
                       
                    BufferFound = TRUE;

                }/*end if this is a confirmed 9237 analog input configuration buffer*/

                break;

            /**************************************************************************************/
            /* Unsupported Card Type                                                              */
            /**************************************************************************************/

            default:
                BufferFound = FALSE;

        }/*end switch on card ID*/

       /*---------------------
        * If we found a valid card configuration buffer, finish initializing
        * the slot structure, then advance the index to the next buffer header.
        */
        if (BufferFound) {
            pSlot->ConfigBuffer = (epicsUInt32 *)Header;
            pSlot->ioType = ioType;
            pSlot->CardID = Header->CardID;
            index += IIO_HEADER_SIZE + Count;
        }/*end if we found a valid card configuration buffer*/

       /*---------------------
        * If we didn't find a valid card configuration buffer, try looking in the next word.
        */
        else index++;

    }/*end while more words in configuration buffer*/

    UNLOCK_BUFFERS (iioBufferLock);
   /*
    * End of Critical Section:
    *====================================================================*/
     DriverInitialized=TRUE;
}/*end iioGetConfiguration()*/

/**************************************************************************************************
|* iioGetReadbackData () -- Get Readback Data From the LabVIEW RTC VI
|*-------------------------------------------------------------------------------------------------
|*
|* This routine is called from the LabVIEW RTC VI when new readback data is available from the
|* Data FIFO. It reads the data from the LabVIEW VI,signals to EPICS device support that new
|* readback data is available, and returns an array of status codes for each configured slot.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioGetReadbackData (LabVIEW_Status, &LabVIEW_DataBuffer, NumWords, &StatusArray);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      LabVIEW_Status      = (epicsInt32)    Status value from the LabVIEW Data FIFO read.
|*      LabVIEW_DataBuffer  = (epicsUInt32 *) Pointer to the data buffer from the LabVIEW RTC VI.
|*      NumWords            = (epicsInt32)    Number of 32-bit words to transfer from the
|*                                            LabVIEW RTC VI's data buffer.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      StatusArray         = (epicsInt32 *)  Array of status values for each configured slot.
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT OUTPUTS:
|*      DataBuffer          = (epicsUInt32[]) Data Buffer shared memory area.
|*
\**************************************************************************************************/

LABVIEW_RTN
void iioGetReadbackData (

   /*---------------------
    * Argument declarations
    */
    epicsInt32    LabVIEW_Status,       /* Status of the LabVIEW FIFO read                        */
    epicsUInt32  *LabVIEW_DataBuffer,   /* Address of the data read from the Data FIFO            */
    epicsInt32    NumWords,             /* Number of 32-bit words read from the data FIFO         */
    epicsInt32   *StatusArray)          /* Array of readback status codes for each slot           */
{
   /*---------------------
    * Local Variables
    */
    epicsInt32         index;           /* Index into the DataBuffer shared memory area           */
    iio_BufferHeader  *pHeader;         /* Address of the Data Buffer Header for this slot        */
    iio_SlotStruct    *pSlot;           /* Address of the Slot Structure for this slot            */
    epicsInt32         slot;            /* Index into the SlotStruct array                        */
    epicsInt32         status;          /* LabVIEW status value for the card in this slot         */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Sanity check on the number of words to transfer
    */
    if (NumWords > IIO_BUFFER_SIZE)
        NumWords = IIO_BUFFER_SIZE;

   /*---------------------
    * If the RTC VI got an error reading the Data FIFO, then don't read in the data array and
    * set the LabVIEW error code as the status for each slot.
    */
    if (0 != LabVIEW_Status) {

       /*=====================================================================
        * Critical Section:
        * Lock Access to the Shared Memory Buffers.
        */
        LOCK_BUFFERS (iioBufferLock);

       /*---------------------
        * Loop to set the status from the Data FIFO read as the status for each
        * defined slot.
        */
        for (slot = 0;  slot <= IIO_MAX_SLOTS;  slot++ ) {
            pSlot = &(SlotStruct[slot]);

           /*---------------------
            * If there is a data buffer, then there is also a card defined for this slot.
            * Return the status word sent back for this card from the FPGA.
            */
            if (NULL != (pHeader = (iio_BufferHeader *)pSlot->DataBuffer)) {
                pHeader->Status = LabVIEW_Status;
                StatusArray[slot] = LabVIEW_Status;
            }/*end if there was a slot defined*/

           /*---------------------
            * If there is no data buffer, then it is assumed that there is no card to return
            * a status code.  Just store the "no card" condition.
            */
            else StatusArray[slot] = IIO_ERROR_NOT_CONFIGURED;

        }/*end for each slot in the slot structure array*/

        UNLOCK_BUFFERS (iioBufferLock);
       /*
        * End of Critical Section:
        *====================================================================*/

       /*---------------------
        * Signal EPICS that new data is ready
        * (even if it isn't any good)
        */
        SIGNAL_EPICS (iioDataReady);
        return;

    }/*end if the LabVIEW Data FIFO read failed*/

   /*=====================================================================
    * No error reading the Data FIFO
    * Transfer the data from the FIFO to the DataBuffer shared memory area.
    *=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    LOCK_BUFFERS (iioBufferLock);

   /*---------------------
    * Copy the data buffer from LabVIEW to our shared memory buffer.
    */
    for (index=0;  index < NumWords;  index++) {
        DataBuffer[index] = LabVIEW_DataBuffer[index];
    }/*end copying the LabVIEW data buffer*/

   /*---------------------
    * Loop to extract the return status from the returned data buffers for each slot.
    */
    for (slot = 0;  slot <= IIO_MAX_SLOTS;  slot++) {
        pSlot = &(SlotStruct[slot]);

       /*---------------------
        * If there is a data buffer, then there is also a card defined for this slot.
        * Return the status word sent back for this card from the FPGA.
        */
        if (NULL != (pHeader = (iio_BufferHeader *)pSlot->DataBuffer))
             status = pHeader->Status;

       /*---------------------
        * If there is no data buffer, then it is assumed that there is no card to return
        * a status code.  Just return the "no card" condition.
        */
        else status = IIO_ERROR_NOT_CONFIGURED;
        
        StatusArray[slot] = status;
    }/*end for each slot in the slot structure array*/

    UNLOCK_BUFFERS (iioBufferLock);
   /*
    * End of Critical Section:
    *====================================================================*/

   /*---------------------
    * Signal EPICS that new data is ready
    */
    SIGNAL_EPICS (iioDataReady);

}/*end iioGetReadbackData()*/

/**************************************************************************************************
|* iioSendCommandData () -- Send Command Data To the LabVIEW RTC VI
|*-------------------------------------------------------------------------------------------------
|*
|* This routine is called from the LabVIEW RTC VI when it is ready to send command data to the
|* Command FIFO. It reads the data from the LabVIEW VI,signals to EPICS device support that new
|* readback data is available, and returns an array of status codes for each configured slot.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   o Copy the contents of the CommandBuffer shared memory area to the LabVIEW RTC VI.
|*   o Output the size (in 32-bit words) of the CommandBuffer shared memory area.
|*   o Zero out the "Status" field in all the slot command buffer headers to indicate that
|*     pending EPICS commands have been sent down to the FPGA..
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioSendCommandData (&LabVIEW_CommandBuffer, &NumWords);
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      LabVIEW_CommandBuffer  = (epicsUInt32 *) Pointer to the LabVIEW RTC VI command buffer.
|*      NumWords               = (epicsInt32 *)  Number of 32-bit words to transfer to the
|*                                               LabVIEW RTC VI's command buffer.
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT INPUTS:
|*      CommandBuffer          = (epicsUInt32[]) Command Buffer shared memory area.
|*      CommandBufferSize      = (epicsInt32)    Size (in 32-bit words) of the CommandBuffer
|*                                               shared memory area.
|*
\**************************************************************************************************/

LABVIEW_RTN
void iioSendCommandData (epicsUInt32 *LabVIEW_CommandBuffer, epicsInt32 *NumWords)
{
   /*---------------------
    * Local Variables
    */
    epicsInt32         index;           /* Index into Command Buffer arrays                       */
    iio_BufferHeader  *pHeader;         /* Address of the Command Buffer Header for this slot     */
    iio_SlotStruct    *pSlot;           /* Address of the Slot Structure for this slot            */
    epicsInt32         slot;            /* Index into SlotStruct array                            */

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    LOCK_BUFFERS (iioBufferLock);

   /*---------------------
    * Loop to transfer the CommandBuffer shared memory area to the RTC VI
    */
    *NumWords = CommandBufferSize;
    for (index = 0;  index < CommandBufferSize;  index++)
        LabVIEW_CommandBuffer[index] = CommandBuffer[index];

   /*---------------------
    * Clear the status field on all slot command buffers.
    *   Note that since the CommandBuffer is sent to the FPGA, the status field in the
    *   buffer header does not represent a hardware status (that value is returned from
    *   the FPGA in the slot's data buffer).  Instead, the command buffer status field
    *   is used to indicate if any of the channels for that card have new command values
    *   from EPICS.
    */
    for (slot = 0;  slot <= IIO_MAX_SLOTS;  slot++ ) {
        pSlot = &(SlotStruct[slot]);

       /*---------------------
        * Clear the Command Buffer Status word
        */
        if (NULL != (pHeader = (iio_BufferHeader *)pSlot->CommandBuffer))
            pHeader->Status = 0;

       /*---------------------
        * Also clear the pulse counts on all stepper motor channels
        */
        if (9474 == pSlot->CardID)
            ni9474SM_ClearCommands (pSlot);

    }/*end for each slot*/

    UNLOCK_BUFFERS (iioBufferLock);
   /*
    * End of Critical Section:
    *====================================================================*/

}/*end iioSendCommandData()*/

/**************************************************************************************************/
/*                        Routines Called by EPICS Device Support                                 */
/*                                                                                                */


/**************************************************************************************************
|* iioGetSlotStruct () -- Get cRIO Slot Structure
|*-------------------------------------------------------------------------------------------------
|*
|* This routine is called from EPICS Device Support to get the address of the SlotStruct structure
|* for the requested slot.  The SlotStruct structure provides information about the card in the
|* specified slot, including the module ID number, the card type (analog in, binary in, etc.) the
|* number of channels the card can handle, and the addresses of the card's command, data, and
|* configuration buffers.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      pSlot = iioGetSlotStruct (Slot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Slot    = (epicsInt32)        The slot number (1 thru 8) of the slot for which we want
|*                                    the SlotStruct structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      pSlot   = (iio_SlotStruct *)  Address of the SlotStruct structure.
|*                                    NULL if the slot number is out of range.
|*
\**************************************************************************************************/

EPICS_RTN
iio_SlotStruct  *iioGetSlotStruct (epicsInt32 Slot)
{
   /*---------------------
    * If the slot number is out of range, return NULL
    */
    if ((Slot < 0) || (Slot > IIO_MAX_SLOTS))
        return NULL;
    
   /*---------------------
    * Return the address of the requested slot structure
    */
    return &(SlotStruct[Slot]);

}/*end iioGetSlotStruct()*/

/**************************************************************************************************
|* iioGetAnalogRange () -- Get Range and Midpoint Values from Analog Input or Output Cards
|*-------------------------------------------------------------------------------------------------
|*
|* This routine is called from EPICS Device Support to get the range and midpoint values for
|* analog input and output cards.  This information is used to set the linear conversion parameters
|* (ESLO and EOFF) for ai and ao records.
|*
|* Values are card dependent.  If this routine is called for a card we do not recoginze,
|* it will return 0.0 for both the range and the midpoint.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*     iioGetAnalogRange (pSlot, &Range, &MidPoint);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot    = (iio_SlotStruct *)  Address of the SlotStruct structure.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Range    = (epicsFloat64)      The full dynamic range for this card.
|*      MidPoint = (epicsFloat64)      The midpoint of the full dynamic range
|*                                     (for bipolar cards, this is the highest positive value)
|*                                     (for unipolar cards, this is the highest positive value, i.e., Range=Midpoint)
|*
\**************************************************************************************************/

EPICS_RTN
void  iioGetAnalogRange (iio_SlotStruct *pSlot, epicsFloat64 *Range, epicsFloat64 *MidPoint)
{
   /*---------------------
    * Switch on card type
    */
    switch (pSlot->CardID) {

       /*---------------------
        * 32-bit card reads in milli degrees C
        */
        case 9217:      /* TYPE_OHMS reads in milliOhms in stead of milli degrees C*/
        case 9213:
        case 9211:
            *Range    = 4294967294.0;
            *MidPoint = 2147483647.0;
            break;
       /*---------------------
        * 24-bit ADC card
        */
        case 9237:
        case 9208:
            *Range    = 16777214.0;
            *MidPoint = 8388607.0;
            break;

       /*---------------------
        * 16-bit ADC and DAC cards
        */
        case 9205:
        case 9264:
            *Range    = 65534.0;
            *MidPoint = 32767.0;
            break;
        case 9265:
            *Range    = 65535.0;
            *MidPoint = 65535.0;
            break;

       /*---------------------
        * Unknown card type.  No range information.
        */
        default:
            *Range = 0.0;
            *MidPoint = 0.0;

    }/*end switch on card type*/

}/*end iioGetAnalogRange()*/

/**************************************************************************************************
|* iioReadCalibratedAnalog () -- Get Calibrated Raw Data Value
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the calibrated and linearized (when applicable) raw value from an analog input
|*   (ADC) or analog output (DAC) channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = iioReadCalibratedAnalog (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot     = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel   = (epicsInt32)        The analog channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw       = (epicsInt32 *)      Address of word to receive the calibrated raw value
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status    = (epicsStatus)       OK    If the card has no hardware errors.
|*                                      ERROR If there was a hardware error.
|*
\**************************************************************************************************/

EPICS_RTN
epicsStatus iioReadCalibratedAnalog (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct  *pSlot,             /* Pointer to the Slot Structure for the card to read     */
    epicsInt32       Channel,           /* Which channel we should read                           */
    epicsInt32      *Raw)               /* Calibrated raw value                                   */
{
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/
    if (!pSlot->ConfigBuffer) return ERROR; //no configuration
    if (!pSlot->DataBuffer) return ERROR;  //no data
   /*---------------------
    * Switch on card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9213 16-Channel  Analog (Thermocouple) Input Card
        */
        case 9213:
            return ni9213_ReadCalibrated (pSlot, Channel, Raw);
            break;
       /*---------------------
        * NI 9211 4-Channel  Analog (Thermocouple) Input Card
        */
        case 9211:
            return ni9211_ReadCalibrated (pSlot, Channel, Raw);
            break;
            
       /*---------------------
        * NI 9217 4-Channel  Analog (RTD) Input Card
        */
        case 9217:
            return ni9217_ReadCalibrated (pSlot, Channel, Raw);
            break;

       /*---------------------
        * NI 9208 16-Channel  Analog (Current) Input Card
        */
        case 9208:
            return ni9208_ReadCalibrated (pSlot, Channel, Raw);
            break;
       /*---------------------
        * NI 9205 16-Channel (Differential) Analog Input Card
        */
        case 9205:
            return ni9205_ReadCalibrated (pSlot, Channel, Raw);
            break;

        /*---------------------
        * NI 9237 16-Channel (Differential) Analog Input Card
        */
        case 9237:
            return ni9237_ReadCalibrated (pSlot, Channel, Raw);
            break;

       /*---------------------
        * NI 9401 8-Channel Binary Input/Output Card (configured as a counter or manchester module)
        */
        case 9401:
            if (IIO_IO_TYPE_ANALOG_IN == pSlot->ioType) return ni9401M_Read (pSlot, Channel, Raw);
            if (IIO_IO_TYPE_COUNTER == pSlot->ioType) return ni9401_Read (pSlot, Channel, Raw);
            else return ERROR;
            break;
       /*---------------------
        * NI 9425 32-Channel Binary Input/Output Card (configured as a counter module)
        */
        case 9425:
            return ni9425_Read (pSlot, Channel, Raw);
            break;

       /*---------------------
        * NI 9262 6-Channel waveform output Card
        */
        case 9262:
            return ni9262_ReadCalibrated (pSlot, Channel, Raw);
            break;
       /*---------------------
        * NI 9264 16-Channel Analog Output (DAC) Card
        */
        case 9264:
            return ni9264_ReadCalibrated (pSlot, Channel, Raw);
            break;
       /*---------------------
        * NI 9265 4-Channel Analog Current Output (DAC) Card
        */
        case 9265:
            return ni9265_ReadCalibrated (pSlot, Channel, Raw);
            break;
       /*---------------------
        * Unsupported card, return ERROR and zero value.       .
        */
        default:
            *Raw     = 0.0;
            return ERROR;

    }/*end switch on card ID*/

}/*end iioReadCalibratedAnalog()*/

/**************************************************************************************************
|* iioWriteCalibratedAnalog () -- Write Calibrated Raw Data Value
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Calibrate the raw output value based on card and channel-specific requirements and write
|*   the value to the appropriate command buffer.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = iioWriteCalibratedAnalog (pSlot, Channel, Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot     = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel   = (epicsInt32)        The channel we wish to write.
|*      Raw       = (epicsInt32)        Uncalibrated raw value.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status    = (epicsStatus)       OK    If the card has no hardware errors.
|*                                      ERROR If there was a hardware error.
|*
\**************************************************************************************************/

EPICS_RTN
epicsStatus iioWriteCalibratedAnalog (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct  *pSlot,             /* Pointer to the Slot Structure for the card to write    */
    epicsInt32       Channel,           /* Which channel we should write                          */
    epicsInt32       Raw)               /* Calibrated raw value                                   */
{
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Switch on card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9264 16-Channel Analog Output (DAC) Card
        */
        case 9264:
            return ni9264_WriteCalibrated (pSlot, Channel, Raw);
            break;

       /*---------------------
        * NI 9265 4-Channel Analog Current Output (DAC) Card
        */
        case 9265:
            return ni9265_WriteCalibrated (pSlot, Channel, Raw);
            break;
       /*---------------------
        * Unsupported card, return ERROR
        */
        default:
            return ERROR;

    }/*end switch on card ID*/

}/*end iioWriteCalibratedAnalog()*/

/**************************************************************************************************
|* iioReadBinary () -- Get Readback Values and Status From a Binary Output Data Buffer
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the desired readback bit setting(s) from the Data Buffer for this record's slot.
|*   Only the bit(s) specified in the "Mask" parameter are returned.
|*
|*   Reading a "Binary Output" card will return the value of the assigned readback channel (unless
|*   it is a "Command Only" channel).  The returned status mask will reflect the maximum of the
|*   readback channel status and the output channel status.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = iioReadBinary (pSlot, Mask, &Value);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot       = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Mask        = (epicsUInt32)       Mask of which bit(s) to return
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Value       = (epicsUInt32 *)     Address of word to receive the readback value
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status      = (epicsStatus)       OK    If neither the binary output card or the readback
|*                                               bit(s) had errors.
|*                                        ERROR If there was either an output card or a readback
|*                                              error.
|*
\**************************************************************************************************/

EPICS_RTN
epicsStatus  iioReadBinary (iio_SlotStruct *pSlot, epicsUInt32 Mask, epicsUInt32 *Value)
{

   /*---------------------
    * Switch on the card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9425 32-Channel Sinking Binary Input Card
        */
        case 9425:
            return ni9425_ReadBinary (pSlot, Mask, Value);
       /*---------------------
        * LCS 0001 32-Channel Virtual Binary Input Card
        */
        case 0001:
            return lcs0001_ReadBinary (pSlot, Mask, Value);


       /*---------------------
        * NI 9477 32-Channel Sinking Binary Output Card
        * NI 9485 8-Channel Relay Binary Output Card
        * NI 9375 16-Channel Binary Input 16 Channel Binary Output Card
        */
        case 9477:
        case 9485:
        case 9375:
        case 9474:
            return iioBo32_ReadBinary (pSlot, Mask, Value);

       /*---------------------
        * Unknown card type, return ERROR
        */
        default:
            *Value = 0;
            return ERROR;

    }/*end switch on card ID*/

}/*end iioReadBinary()*/

/**************************************************************************************************
|* iioWriteBinary () -- Set Current Output State in the Binary Output Command Buffer
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Set a new binary setpoint for the selected bit(s) in the Command Buffer for this record's slot.
|*   The function is moderated by the Command Buffer's "status" field.
|*
|*   The "status" field of a Binary Output Command Buffer does not contain hardware status (since
|*   the buffer is sent *to* the hardware).  Hardware status (both for the command and the readback)
|*   is returned in the Binary Output Data Buffer.  Instead, the "status" field in the Binary
|*   Output Command Buffer is used to indicate which bits have pending EPICS commands.
|*
|*   Commands originating from writing to the VAL field of the bo record (EPICS commands) will
|*   cause the corresponding bits of the Binary Output Command Buffer "status" field to be set.
|*   This communicates to the FPGA VI when there is a new EPICS command, as opposed to just an
|*   echo of the previous setpoint.  New EPICS commands will override previous EPICS commands.
|*
|*   Command changes originating from changes in the readback value (for Latchback and Momentary
|*   command channels) will not set the corresponding bits in the Binary Output Command Buffer's
|*   "status" field and will not be set at all if there is still a pending EPICS command for 
|*   that bit(s).
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioWriteBinary (pSlot, Mask, Value, NewCmd);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot       = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Mask        = (epicsUInt32)       Mask of which bits are settable by this write
|*      Value       = (epicsUInt32)       New bit values to be set by this write
|*      NewCmd      = (epicsUInt32)       If TRUE,  This call represents an EPICS command.
|*                                                  Set the relevant bit(s) in the command buffer
|*                                                  status word to indicate that these bits were
|*                                                  set by an EPICS command.
|*                                        If FALSE, This call represents a readback change.
|*                                                  Do not set the relevant bits in the command
|*                                                  buffer's status word.  This is just an
|*                                                  acknowledgement of a change in the readback
|*                                                  value.
|*
\**************************************************************************************************/

EPICS_RTN
void iioWriteBinary (iio_SlotStruct *pSlot, epicsUInt32 Mask, epicsUInt32 Value, epicsUInt8 NewCmd)
{

   /*---------------------
    * Switch on the card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9477 32-Channel Sinking Binary Output Card
        * NI 9485 8-Channel Relay Binary Output Card
        * NI 9485 8-Channel Binary Output Card
        */
        case 9375:
//            Mask >>= 15; /* can only command the last 16 of 32 channels */
        case 9477:
        case 9485:
        case 9474:
            iioBo32_WriteBinary (pSlot, Mask, Value, NewCmd);
            break;

       /*---------------------
        * Unknown card type
        */
        default:
            break;

    }/*end switch on card ID*/

}/*end iioWriteBinary()*/

/**************************************************************************************************
|* iioBinCmdChanges () -- Return Mask of New Command Setpoints and Statuses
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   This routine returns a mask of binary command channel readbacks that are different from
|*   (and hence, potential replacements for) the current binary command setpoits.  It also returns
|*   a bitmap of the error state of each of the readback values.  The caller can use these two
|*   masks to determine which binary command setpoints need to be changed in order to reflect
|*   the current readback value and status.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioBinCmdChanges (pSlot, &ChangeMask, &StatusMask);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot       = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      ChangeMask  = (epicsUInt32 *)     Address of word to receive the change mask
|*      StatusMask  = (epicsUInt32 *)     Address of word to receive the readback status mask
|*
|*-------------------------------------------------------------------------------------------------
|* NOTES:
|* o This routine assumes that it has been called with the shared memory buffers locked.
|*
\**************************************************************************************************/

EPICS_RTN
void iioBinCmdChanges (iio_SlotStruct *pSlot, epicsUInt32 *ChangeMask, epicsUInt32 *StatusMask)
{
   /*---------------------
    * Switch on card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9477 32-Channel Sinking Binary Output Card
        * NI 9485 8-Channel Relay Binary Output Card
        * NI 9474 8-Channel Binary Output Card
        */
        case 9477:
        case 9485:
        case 9375:
        case 9474:
            iioBo32_CommandChanges (pSlot, ChangeMask, StatusMask);
            return;

       /*---------------------
        * Unsupported card, return no changes and no errors.
        */
        default:
            *ChangeMask = 0;
            *StatusMask = 0;
            return;
    }/*end switch on card ID*/

}/*end iioBinCmdChanges()*/

/**************************************************************************************************
|* iioGetBinCmdType () -- Return The Binary Command Type
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*    Return the binary output channel's command type (Command Only, Momentary NO, Momentary NC,
|*    Latchback)
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      type = iioGetBinCmdType (pSlot, Channel);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel = (epicsInt32)        Channel number of the desired output channel.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      type    = (epicsUInt16)       ERROR (-1) if this is not a binary output card or
|*                                    the channel number is out of range.
|*
|*                                    Otherwise, returns the type of binary output command that,
|*                                    this channel implements (Command Only, Momentary NO,
|*                                    Momentary NC, Latchback)
|*
\**************************************************************************************************/

EPICS_RTN
epicsUInt16 iioGetBinCmdType (iio_SlotStruct *pSlot, epicsInt32 Channel)
{
   /*---------------------
    * Local Variables
    */
    iioBo32_ConfigBuffer  *pBuffer;             /* Pointer to configuration structure             */

   /*---------------------
    * Sanity check on card type and channel number
    */
    if ((IIO_IO_TYPE_BINARY_OUT != pSlot->ioType) && (IIO_IO_TYPE_BINARYIO != pSlot->ioType) )
        return ERROR;

    if ((Channel < 0) || (Channel >= pSlot->NumChan))
        return ERROR;
    if ((IIO_IO_TYPE_BINARYIO == pSlot->ioType) && (Channel <(pSlot->NumChan>>1)))
        return ERROR;

   /*---------------------
    * Switch based on card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9477 32-Channel Sinking Binary Output Card
        * NI 9485 8-Channel Relay Binary Output Card
        * NI 94 8-C74hannel Binary Output Card
        */
        case 9375:
            Channel >>= 1; /* can only command the last 16 of 32 channels */
        case 9477:
        case 9485:
        case 9474:
            if (NULL != (pBuffer = (iioBo32_ConfigBuffer *)pSlot->ConfigBuffer))
                return binCmdType (pBuffer->Config, Channel);

       /*---------------------
        * Unknown card type (assume command only)
        */
        default:
            return IIO_BIN_CMD_CMD_ONLY;

    }/*end switch on card ID*/

}/*end iioGetBinCmdType()*/

/**************************************************************************************************
|* iioGetBinRbSlot () -- Return The Slot Number of the Binary Command Readback Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*    Return the slot number of the binary command's readback channel.
|*    If the slot number is zero, there is no readback channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      type = iioGetBinRbSlot (pSlot, Channel);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel = (epicsInt32)        Channel number of the desired output channel.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      type    = (epicsUInt16)       ERROR (-1) if this is not a binary output card or
|*                                    the channel number is out of range.
|*
|*                                    Otherwise, returns the slot number of the command's
|*                                    readback channel.
|*
\**************************************************************************************************/

EPICS_RTN
epicsUInt16 iioGetBinRbSlot (iio_SlotStruct *pSlot, epicsInt32 Channel)
{
   /*---------------------
    * Local Variables
    */
    iioBo32_ConfigBuffer  *pBuffer;             /* Pointer to configuration structure             */

   /*---------------------
    * Sanity check on card type and channel number
    */
    if ((IIO_IO_TYPE_BINARY_OUT != pSlot->ioType) && (IIO_IO_TYPE_BINARYIO != pSlot->ioType) )
        return ERROR;

    if ((Channel < 0) || (Channel >= pSlot->NumChan))
        return ERROR;
    if ((IIO_IO_TYPE_BINARYIO == pSlot->ioType) && (Channel <(pSlot->NumChan>>1)))
        return ERROR;

   /*---------------------
    * Switch based on card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9477 32-Channel Sinking Binary Output Card
        * NI 9485 8-Channel Relay Binary Output Card
        * NI 9474 8-Channel Binary Output Card
        */
        case 9375:
                Channel >>= 1; /* can only command the last 16 of 32 channels */
        case 9477:
        case 9485:
        case 9474:
            if (NULL != (pBuffer = (iioBo32_ConfigBuffer *)pSlot->ConfigBuffer))
                return binCmdRbSlot (pBuffer->Config, Channel);

       /*---------------------
        * Unknown card type (assume readback channel not supported)
        */
        default:
            return 0;

    }/*end switch on card ID*/

}/*end iioGetBinRbSlot()*/

/**************************************************************************************************
|* iioReadLong () -- Read a Value from a Long Input Data Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Read a value from a longword integer channel
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioReadLong (pSlot, Channel, &Value);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot       = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel     = (epicsInt32)        Which channel on the card to read
|*      Value       = (epicsInt32 *)      Pointer to location to receive the value
|*
\**************************************************************************************************/

EPICS_RTN
epicsStatus iioReadLong (iio_SlotStruct *pSlot, epicsUInt32 Channel, epicsInt32 *Value)
{

   /*---------------------
    * Switch on the card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9401 8-channel binary input card used to count TTL pulses
        */
        case 9401:
            if (IIO_IO_TYPE_COUNTER == pSlot->ioType) return ni9401_Read (pSlot, Channel, Value);
            else return ERROR;
            break;
       /*---------------------
        * NI 9425 32-Channel Binary Input/Output Card (configured as a counter module)
        */
        case 9425:
            return ni9425_Read (pSlot, Channel, Value);
            break;

       /*---------------------
        * Unknown card type
        */
        default:
          return iioLi_ReadLong (pSlot, Channel, Value);
          break;

    }/*end switch on card ID*/

}/*end iioReadLong()*/

/**************************************************************************************************
|* iioWriteLong () -- Write a New Value to a Long Output Command Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Write a new value to a long output command channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioWriteLong (pSlot, Channel, Value);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot       = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel     = (epicsInt32)        Which channel on the card to write to
|*      Value       = (epicsInt32)        New value to write
|*
\**************************************************************************************************/

EPICS_RTN
void iioWriteLong (iio_SlotStruct *pSlot, epicsInt32 Channel, epicsInt32 Value)
{

   /*---------------------
    * Switch on the card ID
    */
    switch (pSlot->CardID) {

       /*---------------------
        * NI 9474SM 8-channel sourcing binary output card used to control four
        *           stepper motor channels.
        */
        case 9474:
            iioLo_WriteLong (pSlot, Channel, Value);
            break;

       /*---------------------
        * Unknown card type
        */
        default:
            break;

    }/*end switch on card ID*/

}/*end iioWriteLong()*/

/**************************************************************************************************
|* iioGetErrorString () -- Retrieve Error Text String
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Lookup the error text associated with the specified error code and write the text to the
|*   specified string variable.
|*   If we can not find any associated text, print a generic message dispalying the error code
|*   and the fact that it was not recognized.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioGetErrorString (Code, Text);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Code = (epicsStatus) The error code to look up and print
|*      Text = (char *)      Address of the character string in which to store the error text.
|*
|*-------------------------------------------------------------------------------------------------
|* NOTES:
|*     o The string to receive the error text must be at least 40 bytes long.
|*     o In order to accomodate stringin records, error texts may not be longer than 39 characters.
|*
\**************************************************************************************************/

EPICS_RTN
void iioGetErrorString (epicsStatus Code, char *Text)
{
   /*---------------------
    * Switch on the specified error code
    */
    switch (Code) {

        case 0:
            strcpy (Text, "OK");
            break;

        case IIO_ERROR_NOT_CONFIGURED:
            strcpy (Text, "No Card Configured For This Slot");
            break;

        case IIO_ERROR_FIFO_TIMEOUT:
            strcpy (Text, "Timeout On FIFO Transfer From FPGA");
            break;

        case IIO_ERROR_OVERFLOW:
            strcpy (Text, "Counter Overflow");
            break;

        case IIO_ERROR_RECONFIGURE:
            strcpy (Text, "Card Was Recently Reconfigured");
            break;

        case IIO_ERROR_TRIGGER_TIMEOUT:
            strcpy (Text, "Timeout Waiting For Trigger");
            break;

        case IIO_ERROR_NO_CARD:
            strcpy (Text, "No Card Detected In This Slot");
            break;

        case IIO_ERROR_WRONG_CARD:
            strcpy (Text, "Wrong Card In This Slot");
            break;
        case IIO_ERROR_POWER_SUPPLY:
            strcpy (Text, "Power Supply Fault For This Slot");
            break;
        default:
            sprintf (Text, "Unrecognized Error Code %d", Code);
            break;

    }/*end switch on error code*/

}/*end iioGetErrorString()*/

/**************************************************************************************************
|* iioPrintError () -- Print Error Text
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Lookup the error text associated with the specified error code and print it.
|*   If we can not find any associated text, print a generic message dispalying the error code
|*   and the fact that it was not recognized.
|*
|*   Note that the printed error text contains no carriage control characters.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioPrintError (Code);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Code = (epicsStatus) The error code to look up and print
|*
\**************************************************************************************************/

EPICS_RTN
void iioPrintError (epicsStatus Code)
{
   /*---------------------
    * Local Variables
    */
    char   ErrorString [64];            /* Text message corresponding to the specified code       */

   /*---------------------
    * Print the error text and exit
    */
    iioGetErrorString (Code, ErrorString);
    printf ("%s", ErrorString);

}/*end iioPrintError()*/

/**************************************************************************************************
|* iioLockBuffers () -- Lock Access to the Shared Memory Buffers
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioLockBuffers ();
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT INPUTS:
|*      iioBufferLock  = (SEM_ID)  Mutex semaphore for locking the shared memory buffers.
|*
\**************************************************************************************************/

EPICS_RTN
void iioLockBuffers()
{
    LOCK_BUFFERS (iioBufferLock);

}/*end iioLockBuffers()*/

/**************************************************************************************************
|* iioUnlockBuffers () -- Release Exclusive Access to the Shared Memory Buffers
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioUnlockBuffers ();
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT INPUTS:
|*      iioBufferLock  = (SEM_ID)  Mutex semaphore for locking the shared memory buffers.
|*
\**************************************************************************************************/

EPICS_RTN
void iioUnlockBuffers()
{
    UNLOCK_BUFFERS (iioBufferLock);

}/*end iioUnlockBuffers()*/

/**************************************************************************************************
|* iioWaitDataReady () -- Wait for Data Ready Signal From LabVIEW
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioDataReady ();
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT INPUTS:
|*      iioDataReady  = (SEM_ID)  Binary semaphore used to signal when LabVIEW data is ready
|*
\**************************************************************************************************/

EPICS_RTN
void iioWaitDataReady ()
{
    WAIT_LABVIEW (iioDataReady);

}/*end iioWaitDataReady()*/

/**************************************************************************************************/
/*                                Diagnostic and Report Routines                                  */
/*                                                                                                */


/**************************************************************************************************
|* iioPrintSlot () -- Print The Contents Of The Specified Slot Structure
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*    This routine can be called from the vxWorks kernel shell.  It will produce a formatted dump
|*    of the contents of the SlotStruct structure for the specified slot number.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioPrintSlot (Slot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Slot    = (epicsInt32)        The slot number (1 thru 8) that we wish to print the
|*                                    the SlotStruct information for.
|*
\**************************************************************************************************/

EPICS_RTN
void iioPrintSlot (epicsInt32 Slot)
{
   /*---------------------
    * Local Variables
    */
    iio_SlotStruct    *pSlot;           /* Pointer to slot structure                              */
    iio_BufferHeader  *pHeader;         /* Pointer to data buffer header                          */
    epicsStatus        Status;          /* Slot status                                            */

   /*---------------------
    * Get the address of the slot structure.
    * Abort if slot number out of range.
    */
    if (NULL == (pSlot = iioGetSlotStruct (Slot))) {
        printf ("Slot number %d is out of range (0-8)\n", Slot);
        return;
    }/*end if slot not in range*/

   /*---------------------
    * Abort if no card has been configured for this slot.
    */
    if (0 == pSlot->CardID) {
        printf ("Slot %d was not configured\n", Slot);
        return;
    }/*end if no card is configured for the slot*/

   /*---------------------
    * Extract the slot configuration status.
    * If the configuration status is OK, use the status
    * from the data buffer instead.
    */
    Status = pSlot->SlotStatus;
    if ((OK == Status) && (NULL != (pHeader = (iio_BufferHeader *)pSlot->DataBuffer))) {
        Status = pHeader->Status;
    }/*end if we should use the data buffer status*/

   /*---------------------
    * Print the SlotStruct fields
    */
    printf ("Slot %d:  NI %d, %s, %d Channels\n",
            Slot, pSlot->CardID, iioTypeString[pSlot->ioType], pSlot->NumChan);
    printf ("         Config Buffer Address:  %8p\n", pSlot->ConfigBuffer);
    printf ("         Command Buffer Address: %8p\n", pSlot->CommandBuffer);
    printf ("         Data Buffer Address:    %8p\n", pSlot->DataBuffer);
    printf ("         Misc Buffer Address:    %8p\n", pSlot->MiscBuffer);
    printf ("         Slot Status:            ");      iioPrintError(Status);
    printf ("\n");

}/*end iioPrintSlot()*/

static void printBuffer (epicsUInt32* buffer, epicsUInt32 size)
{
    int i;
    if (buffer!=NULL) {
        for (i = 0; i < size;i++) {
            printf("%08x\t",(unsigned int) buffer[i]);
        }
    }
    printf("\n");
}

EPICS_RTN void iioPrintBuffers(void)
{
    printf ("Command buffer:\n");
    printBuffer(CommandBuffer,IIO_BUFFER_SIZE);
    printf ("Data buffer:\n");
    printBuffer(DataBuffer,IIO_BUFFER_SIZE);
    printf ("Config buffer:\n");
    printBuffer(ConfigBuffer,IIO_BUFFER_SIZE);
    return;
}/*end iioPrintBuffers()*/


/**************************************************************************************************
|* iioChassisReport () -- Print a Report of All the Configured Cards in the cRIO Chassis
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*    This routine can be called from the vxWorks kernel shell.  It can also serve as device
|*    report routine in an EPICS "Driver Support Entry Table").  
|*
|*    It will print a report of all the cards configured for LANSCE Industrial I/O in the
|*    Compact RIO chassis.  The standard report includes slot number, card ID, card type,
|*    and number of channels.  Additional information about card configuration is reported
|*    when the report level is greater than 1.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = iioChassisReport (Level);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Level   = (epicsInt32)  1 or Less:   Basic report (slot, card, type, number of channels)
|*                              2 or Higher: Detailed report (card configuration information)
|*
\**************************************************************************************************/

EPICS_RTN
epicsStatus iioChassisReport (epicsInt32 Level)
{
   /*---------------------
    * Local variables
    */
    iio_BufferHeader      *pDataHeader;         /* Pointer to data buffer header                  */
    epicsUInt16            CardID;              /* Manufacturer's card ID number                  */
    epicsUInt8             ioType;              /* Generic card type (analog in, binary out, etc. */
    epicsUInt8             NumChan;             /* Number of channels in card                     */
    epicsInt32             NumFound;            /* Number of configured cards we found            */
    iio_SlotStruct        *pSlot;               /* Pointer to slot structure                      */
    epicsInt32             Slot;                /* Slot structure index                           */
    epicsStatus            Status;

   /*---------------------
    * Output the Report Header
    */
    NumFound = 0;
    printf ("\n--------------------- Compact RIO Chassis Report ---------------------\n");

   /*---------------------
    * Loop to check the SlotStruct array for slots with configured cards.
    */
    for (Slot = 0;  Slot <= IIO_MAX_SLOTS;  Slot++) {
        pSlot = &SlotStruct[Slot];

       /*---------------------
        * If we found a configured card in this slot, output its basic information
        */
        if (0 != (CardID = pSlot->CardID)) {
            NumFound++;

           /*---------------------
            * Get the card type, number of channels, and configuration status
            */
            ioType = pSlot->ioType;
            NumChan = pSlot->NumChan;
            Status = pSlot->SlotStatus;

           /*---------------------
            * If there is no error in configuration, display the status
            * from the data buffer instead.
            */
            if (0 == Status) {
                if (NULL != (pDataHeader = (iio_BufferHeader *)pSlot->DataBuffer)) {
                    Status = pDataHeader->Status;
                }/*end if a data buffer was configured*/
            }/*end if no slot configuration errors*/

           /*---------------------
            * Print the basic information for the card in this slot
            */
            printf ("Slot %d:  NI%d (%s), %d Channels  Status: ",
                    Slot, CardID, iioTypeString[ioType], NumChan);
            iioPrintError (Status);
            printf ("\n");

           /*---------------------
            * If the report level is higher than 1, output more detailed card-specific information
            */
            if (Level > 1) {
                switch (CardID) {

                   /*---------------------
                    * NI 9213 Analog Input Card-Specific Information
                    */
                    case 9213:
                        ni9213_report (pSlot);
                        break;
                   /*---------------------
                    * NI 9211 Analog Input Card-Specific Information
                    */
                    case 9211:
                        ni9211_report (pSlot);
                        break;
                                  
                   /*---------------------
                    * NI 9217 Analog Input Card-Specific Information
                    */
                    case 9217:
                        ni9217_report (pSlot);
                        break;

                   /*---------------------
                    * NI 9208 Analog Input Card-Specific Information
                    */
                    case 9208:
                        ni9208_report (pSlot);
                        break;
          
                   /*---------------------
                    * NI 9205 Analog Input Card-Specific Information
                    */
                    case 9205:
                        ni9205_report (pSlot);
                        break;

		    /*---------------------
                    * NI 9237 Analog Input Card-Specific Information
                    */
                    case 9237:
                        ni9237_report (pSlot);
                        break;

                   /*---------------------
                    * NI 9262 Waveform Output Card-Specific Information
                    */
                    case 9262:
                        ni9262_report (pSlot);
                        break;

                   /*---------------------
                    * NI 9264 Analog Output Card-Specific Information
                    */
                    case 9264:
                        ni9264_report (pSlot);
                        break;

                   /*---------------------
                    * NI 9265 Analog Output Card-Specific Information
                    */
                    case 9265:
                        ni9265_report (pSlot);
                        break;

                   /*---------------------
                    * NI 9401 Binary Input/Output Card-Specific Information
                    */
                    case 9401:
                        if (IIO_IO_TYPE_COUNTER == pSlot->ioType) ni9401_report (pSlot);
                        if (IIO_IO_TYPE_ANALOG_IN == pSlot->ioType) ni9401M_report (pSlot);
                        break;
                    case 9425:
                        if (IIO_IO_TYPE_COUNTER == pSlot->ioType) ni9425_report (pSlot);
                        break;
                   /*---------------------
                    * NI 9474 Binary Output Card-Specific Information
                    * NI 9477 Binary Output Card-Specific Information
                    * NI 9485 Binary Output Card-Specific Information
                    */
                    case 9474:
                    case 9477:
                    case 9485:
                    case 9375:

                       /*---------------------
                        * Report for binary output cards
                        */
                        if ((IIO_IO_TYPE_BINARY_OUT == pSlot->ioType) || (IIO_IO_TYPE_BINARYIO == pSlot->ioType)) {
                            iioBo32_Report (pSlot);
                            break;
                        }/*end if card is used as binary output card*/

                       /*---------------------
                        * Report on stepper motor controller cards
                        */
                        if (IIO_IO_TYPE_STEPPER_MOTOR == pSlot->ioType) {
                            iioSm_Report (pSlot);
                            break;
                        }/*end if card is used as a stepper motor controller*/

                }/*end switch on card type*/

            }/*end if report level is higher than 1*/

        }/*end if there is a card configured for this slot*/
    }/*end for each slot*/

   /*---------------------
    * If we did not find a configured card in any slot, output a message to that effect.
    */
    if (!NumFound)
        printf ("   -- No Configured Cards Found --\n");

   /*---------------------
    * Always return OK
    */
    printf ("\n");
    return OK;

}/*end iioChassisReport()*/

#ifdef CAPI
typedef struct IIO_FGPA_parameters {
    char bitfile[256];  //full pathname to the bitfile
    char signature[40]; // signature of the bitfile
    NiFpga_Session session; //session reference
    NiFpga_Status status;  //fpga status
    uint32_t dataFIFO;
    uint32_t commandFIFO;
    uint32_t msgFIFO;    
    uint32_t address_ConfigurationRequested;
    uint32_t address_Configurationinforequested;
    uint32_t address_DataTransfer;
    uint32_t address_FPGARestart;   
} IIO_FPGA_parameters;

IIO_FPGA_parameters IIOparameters; // = { "/c/ni-rt/startup/" "bitfilename.lvbitx", "363FA1DE326FD839AD44A8A2455A1A5F", 0, 0, 0, 1, 0x8116, 0x810E, 0x8112, 0x811A};

/* EPICS iocsh shell commands */
int ConfigFPGAwMsg(const char *bitfile,const char *signature,int dataFIFO,int cmdFIFO,int msgFIFO,int CRaddr,int CIRaddr,int DTaddr, int Restartaddr)
{
    strncpy(IIOparameters.bitfile,bitfile,255);
    IIOparameters.bitfile[255]=0;
    strncpy(IIOparameters.signature,signature,32);
    IIOparameters.signature[32]=0;
    IIOparameters.dataFIFO=dataFIFO;
    IIOparameters.commandFIFO=cmdFIFO;
    IIOparameters.msgFIFO=msgFIFO;
    IIOparameters.address_ConfigurationRequested=CRaddr;
    IIOparameters.address_Configurationinforequested=CIRaddr;
    IIOparameters.address_DataTransfer=DTaddr;
    IIOparameters.address_FPGARestart=Restartaddr;
    return (0);
}
int ConfigFPGA(const char *bitfile,const char *signature,int dataFIFO,int cmdFIFO,int CRaddr,int CIRaddr,int DTaddr, int Restartaddr) {
    return (ConfigFPGAwMsg(bitfile,signature,dataFIFO,cmdFIFO,-1,CRaddr,CIRaddr,DTaddr,Restartaddr)); // for vxWorks shell backwards compatibility
}

static const iocshArg initArg0 = { "bitfile",iocshArgString};
static const iocshArg initArg1 = { "signature",iocshArgString};
static const iocshArg initArg2 = { "dataFIFO",iocshArgInt};
static const iocshArg initArg3 = { "cmdFIFO",iocshArgInt};
static const iocshArg initArgMsg = { "msgFIFO",iocshArgInt};
static const iocshArg initArg4 = { "CRaddr",iocshArgInt};
static const iocshArg initArg5 = { "CIRaddr",iocshArgInt};
static const iocshArg initArg6 = { "DTaddr",iocshArgInt};
static const iocshArg initArg7 = { "Restartaddr",iocshArgInt};
static const iocshArg * const initArgs[] = {&initArg0,&initArg1,&initArg2,&initArg3,&initArg4,&initArg5,&initArg6,&initArg7};
static const iocshArg * const initArgsMsg[] = {&initArg0,&initArg1,&initArg2,&initArg3,&initArgMsg,&initArg4,&initArg5,&initArg6,&initArg7};
static const iocshFuncDef initFuncDef = {"ConfigFPGA",8,initArgs};
static const iocshFuncDef initMsgFuncDef = {"ConfigFPGAwMsg",9,initArgsMsg};

static const iocshArg printSlotArg0 = {"slot",iocshArgInt};
static const iocshArg * const printSlotArgs[] = {&printSlotArg0};
static const iocshFuncDef printSlotFuncDef = {"iioPrintSlot",1,printSlotArgs};

static void initCallFunc(const iocshArgBuf *args)
{
    ConfigFPGAwMsg(args[0].sval, args[1].sval, args[2].ival, args[3].ival, -1, args[4].ival, args[5].ival, args[6].ival, args[7].ival);
}
static void initMsgCallFunc(const iocshArgBuf *args)
{
    ConfigFPGAwMsg(args[0].sval, args[1].sval, args[2].ival, args[3].ival, args[4].ival, args[5].ival, args[6].ival, args[7].ival, args[8].ival);
}


static void printSlotCallFunc(const iocshArgBuf *args)
{
    iioPrintSlot(args[0].ival);
}

static const iocshFuncDef printBuffersFuncDef = {"iioPrintBuffers",0,NULL};

static void printBuffersCallFunc(const iocshArgBuf *args)
{
    iioPrintBuffers();
}

void fpgaRegister(void)
{
    iocshRegister(&initFuncDef,initCallFunc);
    iocshRegister(&initMsgFuncDef,initMsgCallFunc);    
    iocshRegister(&printSlotFuncDef,printSlotCallFunc);
    iocshRegister(&printBuffersFuncDef,printBuffersCallFunc);
}


epicsExportRegistrar(fpgaRegister);


static void IIO_emptyReadFIFO (const IIO_FPGA_parameters* parameter, NiFpga_Status* status) {

    size_t Elements_Remaining=0;
    uint32_t Fifo_Data[IIO_BUFFER_SIZE];
    do { //epics data FIFO (read and discard)
        NiFpga_MergeStatus(status,NiFpga_ReadFifoU32(parameter->session,
                                                     parameter->dataFIFO,
                                                     Fifo_Data,
                                                     Elements_Remaining,
                                                     0, //fifo timeout
                                                     &Elements_Remaining));
        if (Elements_Remaining>IIO_BUFFER_SIZE) Elements_Remaining=IIO_BUFFER_SIZE;
    } while (Elements_Remaining>0);
};

static int IIO_readConfigData (const IIO_FPGA_parameters* parameter) {
    size_t Elements_Remaining;
    NiFpga_Status status;
    int Fifo_Data_size;
    uint32_t Fifo_Data[IIO_BUFFER_SIZE];
    
    status=NiFpga_ReadFifoU32(parameter->session,parameter->dataFIFO, Fifo_Data, 0,0, &Elements_Remaining);
    Fifo_Data_size=Elements_Remaining;
    if (status) printf ("Error %d, determining number of configuration data elements.\n",status);
    NiFpga_MergeStatus(&status,NiFpga_ReadFifoU32(parameter->session,parameter->dataFIFO, Fifo_Data,Elements_Remaining,5000,&Elements_Remaining));
    printf ("Read %d elements of configuration data status=%d.\n",Fifo_Data_size,status);
    if (Fifo_Data_size!=0) iioGetConfiguration(status,(epicsUInt32*)Fifo_Data,Fifo_Data_size);
    status=NiFpga_WriteBool(parameter->session, parameter->address_Configurationinforequested, FALSE);
    epicsThreadSleep(0.1);
    status=NiFpga_AcknowledgeIrqs(parameter->session,NiFpga_Irq_1);
    return(Fifo_Data_size==0);
}

#define activeFilepath "/c/Configuration/active_configuration.txt"
#define defaultFilepath "/c/Configuration/default_configuration.txt"

static void IIO_ConfigFPGA (const IIO_FPGA_parameters* parameter,NiFpga_IrqContext irqContext) {
    size_t ElementsRemaining;
    NiFpga_Status status=0;
    uint32_t Fifo_Data[IIO_BUFFER_SIZE];
    int i=0;
    FILE* fd;
    uint32_t irqsAsserted;
    NiFpga_Bool TimedOut;
    printf("Expecting FPGA to request configuration.\n");
    NiFpga_MergeStatus(&status, NiFpga_WaitOnIrqs(parameter->session,
                                                  irqContext,
                                                  NiFpga_Irq_0,
                                                  -1, //irqTimeout
                                                  &irqsAsserted,
                                                  &TimedOut));
    printf("Configuration requested.\n");                                                  
    fd=fopen(activeFilepath,"r");
    if (!fd) fd=fopen(defaultFilepath,"r");
    if (!fd) {
        printf("Configuration file not found -- not Configured!\n");
        return;
    }
    
    while (i<IIO_BUFFER_SIZE && fscanf(fd," %u",&Fifo_Data[i])==1) i++;
    printf("Configuring FPGA with %d words\n",i);
    status=NiFpga_WriteFifoU32(parameter->session,parameter->commandFIFO,Fifo_Data,i,0,&ElementsRemaining);
    printf("Command FIFO written status=%d.\n",status);
    IIO_emptyReadFIFO(parameter,&status);
    status=NiFpga_AcknowledgeIrqs(parameter->session,NiFpga_Irq_0);
    NiFpga_MergeStatus(&status, NiFpga_WaitOnIrqs(parameter->session,
                                                  irqContext,
                                                  NiFpga_Irq_1,
                                                  -1, //irqTimeout
                                                  &irqsAsserted,
                                                  &TimedOut));
    IIO_readConfigData(parameter);
    iioSetConfigure(FALSE);
    printf("Configured FPGA, status %d.\n", status);
    return;
}

static void IIO_sendCommands (const IIO_FPGA_parameters* parameter,NiFpga_IrqContext irqContext) {
    size_t ElementsRemaining;
    epicsInt32 NumWords;
    NiFpga_Status status=NiFpga_Status_Success;
    uint32_t Fifo_Data[IIO_BUFFER_SIZE];
    size_t Fifo_Data_size;
    epicsInt32 statusArray[9];

    uint32_t irqsAsserted;
    NiFpga_Bool TimedOut = FALSE;


    IIO_emptyReadFIFO(parameter,&status);
    iioSendCommandData((epicsUInt32*)Fifo_Data,&NumWords);

    status=NiFpga_WriteFifoU32(parameter->session,parameter->commandFIFO,Fifo_Data,NumWords,0,&ElementsRemaining);
    NiFpga_MergeStatus(&status,NiFpga_WriteBool(parameter->session, parameter->address_DataTransfer, TRUE));
    NiFpga_MergeStatus(&status, NiFpga_WaitOnIrqs(parameter->session,
                                                  irqContext,
                                                  NiFpga_Irq_2,
                                                  5000, //irqTimeout
                                                  &irqsAsserted,
                                                  &TimedOut));
    if (!TimedOut) status=NiFpga_AcknowledgeIrqs(parameter->session,NiFpga_Irq_2);

    status=NiFpga_ReadFifoU32(parameter->session,parameter->dataFIFO, Fifo_Data, 0,0, &Fifo_Data_size);

    NiFpga_MergeStatus(&status,NiFpga_ReadFifoU32(parameter->session,parameter->dataFIFO, Fifo_Data,Fifo_Data_size,0,&ElementsRemaining));
    if (TimedOut) status=-2;
    iioGetReadbackData(status,Fifo_Data,Fifo_Data_size,statusArray);
    NiFpga_MergeStatus(&status,NiFpga_WriteBool(parameter->session, parameter->address_DataTransfer, FALSE));

    return;
}

static epicsStatus IIO_sendFIFOMsg (const IIO_FPGA_parameters* parameter, uint32_t Fifo_Msg[]) {
    size_t ElementsRemaining;
    int32_t NumWords;
    NiFpga_Status status;
    NiFpga_Bool TimedOut = FALSE;
    static NiFpga_Bool contextReserved = FALSE;
    NiFpga_IrqContext irqContext;
    uint32_t irqsAsserted;
    const uint32_t MSG_IRQS=NiFpga_Irq_3 | NiFpga_Irq_4;
    
    if (parameter->msgFIFO==-1) {
        printf("No msg FIFO defined.\n");
        return (IIO_ERROR_WRONG_CARD);
    }
    if (contextReserved == FALSE) {  // reserve context only the first time called.
      status=NiFpga_ReserveIrqContext(parameter->session, &irqContext);
      if (NiFpga_IsError(status)) {
          printf("Error reserving interrupt context! LabVIEW error code: %d\n", status);
          return IIO_ERROR_BUSY;
      } else contextReserved = TRUE;
    }
  

    if (Fifo_Msg==NULL) return (IIO_ERROR_NULL);
    NumWords = (Fifo_Msg[0]&IIO_HEADER_COUNT_MASK)+1; //size to be transfered from packet header
    NiFpga_MergeStatus(&status, NiFpga_WaitOnIrqs(parameter->session,
                                                  irqContext,
                                                  MSG_IRQS,
                                                  0, //irqTimeout
                                                  &irqsAsserted,
                                                  &TimedOut));
     if (irqsAsserted & MSG_IRQS) status=NiFpga_AcknowledgeIrqs(parameter->session,irqsAsserted&MSG_IRQS); //clear previous status if timedout
    status=NiFpga_WriteFifoU32(parameter->session,parameter->msgFIFO,Fifo_Msg,NumWords,0,&ElementsRemaining);
     NiFpga_MergeStatus(&status, NiFpga_WaitOnIrqs(parameter->session,
                                                  irqContext,
                                                  MSG_IRQS,
                                                  5000, //irqTimeout
                                                  &irqsAsserted,
                                                  &TimedOut));
     if (!TimedOut) status=NiFpga_AcknowledgeIrqs(parameter->session,irqsAsserted&MSG_IRQS);
     else return (IIO_ERROR_FIFO_TIMEOUT); //timeout error
     if (irqsAsserted&NiFpga_Irq_3) return (IIO_ERROR_BUSY);
     if (irqsAsserted&NiFpga_Irq_4) return (OK);
     return (IIO_ERROR_NULL); // this should not happen    
}

static void fpgaComTask(const IIO_FPGA_parameters* parameter)
{
    NiFpga_Status status=parameter->status;
    NiFpga_IrqContext irqContext;
    uint32_t irqsAsserted;
    NiFpga_Bool restart;
    NiFpga_Bool configrequest;
    NiFpga_Bool TimedOut = FALSE;

    static int dontsendcommands = FALSE;
    /* reserve a context for this thread to wait on IRQs */
    NiFpga_MergeStatus(&status, NiFpga_ReserveIrqContext(parameter->session, &irqContext));
    if (NiFpga_IsError(status)) {
        printf("Error reserving interrupt context! LabVIEW error code: %d\n", status);
        return;
    };


    while (1){
        NiFpga_MergeStatus(&status,NiFpga_ReadBool(parameter->session, parameter->address_FPGARestart, &restart));
	   if (!NiFpga_IsError(status) && restart)
            NiFpga_MergeStatus(&status,NiFpga_WriteBool(parameter->session, parameter->address_FPGARestart, FALSE));
        if (NiFpga_IsError(status) || restart || iioGetConfigure()) {
            NiFpga_MergeStatus(&status,NiFpga_WriteBool(parameter->session, parameter->address_ConfigurationRequested, TRUE));
            printf("Told FGPA to request configuration, status=%d\n",status);
            configrequest=TRUE;
	   } else {
            NiFpga_MergeStatus(&status,NiFpga_ReadBool(parameter->session, parameter->address_ConfigurationRequested, &configrequest));
            if (configrequest) printf("FGPA requested a configuration, status=%d\n",status);
       }
        if (configrequest) {
            IIO_ConfigFPGA(parameter,irqContext);
            IIO_sendCommands(parameter,irqContext); //exchange command/readback data
        } else {
            NiFpga_MergeStatus(&status, NiFpga_WaitOnIrqs(parameter->session,
												 irqContext,
												 NiFpga_Irq_1,
												 50, //irqTimeout
												 &irqsAsserted,
												 &TimedOut));
           if (!TimedOut) dontsendcommands=IIO_readConfigData(parameter);
           else status=0;
           if (dontsendcommands) status=NiFpga_WriteBool(parameter->session, parameter->address_Configurationinforequested, TRUE);
           else IIO_sendCommands(parameter,irqContext); //exchange command/readback data
        }
           
    epicsThreadSleep (0.1);
    }
    
    /* unreserve IRQ status to prevent memory leaks */
    NiFpga_MergeStatus(&status, NiFpga_UnreserveIrqContext(parameter->session, irqContext));

    /* Close the session */
    NiFpga_MergeStatus(&status, NiFpga_Close(parameter->session, 0));

    /* Finalize must be called before exiting program and after closing FPGA session */
    NiFpga_MergeStatus(&status, NiFpga_Finalize());

    /* Return an error code if there is an error */
    if(NiFpga_IsError(status))
    {
      printf("Error! Exiting program. LabVIEW error code: %d\n", status);
    }
    return; 
}
#endif

EPICS_RTN
epicsStatus      iioCAPIDriverInit (void)
{
#ifdef CAPI
    epicsThreadId fpgaComTask_id;
    int i;
    printf("Opening an FPGA Session...\n");
    IIOparameters.status = NiFpga_Initialize();
    if (NiFpga_IsError(IIOparameters.status)) {
        printf("Error initializing FPGA session! LabVIEW error code: %d\n", IIOparameters.status);
        return (ERROR);
    };

    NiFpga_MergeStatus(&IIOparameters.status, NiFpga_Open(IIOparameters.bitfile,
											IIOparameters.signature,
											"RIO0",
											0,
											&IIOparameters.session));
    //Check FPGA code, or load and run   
    if (NiFpga_IsError(IIOparameters.status)) {
        printf("Error Opening FPGA session! LabVIEW error code: %d\n", IIOparameters.status);
        printf("bitfile %s, signature %s.\n",IIOparameters.bitfile,IIOparameters.signature);
        return (ERROR);
    };
    iioSetConfigure(FALSE);
    IIO_emptyReadFIFO(&IIOparameters,&IIOparameters.status);
    if (NiFpga_IsError(IIOparameters.status)) {
        printf("Error emptying Read FIFO! LabVIEW error code: %d\n", IIOparameters.status);
        return (ERROR);
    };
    
    //Set Configuration info requested TRUE
    //Set Data Transfer FALSE
    NiFpga_MergeStatus(&IIOparameters.status,NiFpga_WriteBool(IIOparameters.session, IIOparameters.address_Configurationinforequested, TRUE));
    NiFpga_MergeStatus(&IIOparameters.status,NiFpga_WriteBool(IIOparameters.session, IIOparameters.address_DataTransfer, FALSE));

    if (NiFpga_IsError(IIOparameters.status)) {
        printf("Error configuring FPGA session! LabVIEW error code: %d\n", IIOparameters.status);
        return (ERROR);
    };
    //start FPGA communication task
    fpgaComTask_id = epicsThreadCreate ("FPGAComTask",
                     epicsThreadPriorityHigh,
                     epicsThreadGetStackSize(epicsThreadStackBig),
                     (EPICSTHREADFUNC)fpgaComTask,
                     &IIOparameters);  //should add fpga reference as parameter
    if (fpgaComTask_id==NULL) {
        printf ("Error creating fpgaComTask");
        return (ERROR);
    } else {
        for (i=0;i<20;i++) { //wait up to 20 seconds for fpga configuration
            epicsThreadSleep(1.0);
            if (DriverInitialized==TRUE) break;
        }
    }
#endif
    return OK;
}

/**************************************************************************************************/
/*                                   Local Utility Routines                                       */
/*                                                                                                */



/**************************************************************************************************
|* buildBufferHeader () -- Construct A Shared Memory Buffer Header.
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*    This routine constructs a standard shared memory buffer header from information supplied by
|*    the input parameters.  A buffer header contains three 32-bit words in the following layout:
|*
|*                       +--------+--------+--------+--------+
|*                       | Buffer |  Slot  | Module |  Word  |
|*                       |  Type  | Number |  Type  |  Count |
|*                       |--------+--------+--------+--------|
|*                       |              Module ID            |
|*                       |                                   |
|*                       |-----------------------------------|
|*                       |               Status              |
|*                       |                                   |
|*                       +-----------------------------------+
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      buildBufferHeader (pHeader, BufferType, SlotNumber, ModuleType, WordCount, ModuleID);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pHeader     = (iio_BufferHeader *) Pointer to the header structure to be filled in.
|*      BufferType  = (epicsUInt8)         Type of buffer to build (config, command, data)
|*      SlotNumber  = (epicsUInt8)         Slot number of the module that owns this buffer
|*      ModuleType  = (epicsUInt8)         I/O Type of the module that owns this buffer
|*      WordCount   = (epicsUInt8)         Number of non-header 32-bit words in this buffer
|*      ModuleID    = (epicsUInt32)        Module ID of the module that owns this buffer
|*
\**************************************************************************************************/

LOCAL_RTN
void buildBufferHeader (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_BufferHeader  *pHeader,         /* Address of header structure to be built                */
    epicsUInt8         BufferType,      /* Type of buffer this is (configuration, command, data)  */
    epicsUInt8         SlotNumber,      /* Slot number of the module that owns this buffer        */
    epicsUInt8         ModuleType,      /* I/O type of the module that owns this buffer           */
    epicsUInt8         WordCount,       /* Number of non-header words in this buffer              */
    epicsUInt32        ModuleID)        /* Module ID number of the module that owns this buffer   */
{
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Fill in the "header word" of the buffer header
    */
    iioPutSubField (pHeader->Header, BufferType, IIO_HEADER_BUFFER_TYPE);
    iioPutSubField (pHeader->Header, SlotNumber, IIO_HEADER_SLOT);
    iioPutSubField (pHeader->Header, ModuleType, IIO_HEADER_IO_TYPE);
    iioPutSubField (pHeader->Header, WordCount,  IIO_HEADER_COUNT);

   /*---------------------
    * Fill in the Card ID and the status fields.
    */
    pHeader->CardID = ModuleID;
    pHeader->Status = 0;

}/*end buildBufferHeader()*/


LOCAL_RTN
void buildMsgHeader (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    epicsUInt32*       pHeader,         /* Address of header structure to be built                */
    epicsUInt8         MsgType,         /* Type of buffer this is (configuration, command, data)  */
    epicsUInt8         SlotNumber,      /* Slot number of the module that owns this buffer        */
    epicsUInt8         Msg,             /* command or data type or configuration type             */
    epicsUInt8         WordCount)       /* Number of non-header words in this buffer              */
{
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Fill in the "header word" of the buffer header
    */
    iioPutSubField (pHeader[0], MsgType, IIO_HEADER_BUFFER_TYPE);
    iioPutSubField (pHeader[0], SlotNumber, IIO_HEADER_SLOT);
    iioPutSubField (pHeader[0], Msg, IIO_HEADER_IO_TYPE);
    iioPutSubField (pHeader[0], WordCount,  IIO_HEADER_COUNT);

}/*end buildMsgHeader()*/


/**************************************************************************************************
|* iioLi_ReadLong () -- Read a New Value From a Long Input Data Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Generic routine to read a new value from a long input data channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = iioLi_ReadLong (pSlot, Channel, &Value);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot       = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel     = (epicsInt32)        Which channel on the card to read from
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Value       = (epicsInt32 *)      Pointer to the location to receive the new value.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status      = (epicsStatus)       OK     If there were no errors.
|*                                        ERROR  If there was a hardware error 
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus iioLi_ReadLong (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct    *pSlot,           /* Address of the slot structure for this card            */
    epicsInt32         Channel,         /* Which channel to read                                  */
    epicsInt32        *Value)           /* Pointer to where the value should be stored            */
{
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

    epicsStatus        Status;          /* Hardware status value from the data buffer             */

   /*---------------------
    * Get the address of the data buffer and data value array for this card.
    */
    iioLi_DataBuffer  *pData = (iioLi_DataBuffer *)pSlot->DataBuffer;
    epicsInt32        *DataArray = &(pData->Values);

   /*=====================================================================
    * Critical Section:
    *   Lock access to the shared memory buffers while we read the new value
    *   and hardware status.
    */
    LOCK_BUFFERS (iioBufferLock);

    *Value = DataArray[Channel];
    Status = pData->Header.Status;

    UNLOCK_BUFFERS (iioBufferLock);
   /*
    * End of Critical Section:
    *====================================================================*/

   /*---------------------
    * Return the status from the data buffer
    */
    return Status;

}/*end iioLi_ReadLong()*/

/**************************************************************************************************
|* iioLo_WriteLong () -- Write a New Value to a Long Output Command Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Generic routine to write a new value to a long output command channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioLo_WriteLong (pSlot, Channel, Value);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot       = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel     = (epicsInt32)        Which channel on the card to write to
|*      Value       = (epicsInt32)        New value to be written.
|*
\**************************************************************************************************/

LOCAL_RTN
void iioLo_WriteLong (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct  *pSlot,             /* Address of the slot structure for this card            */
    epicsInt32       Channel,           /* Which channel to write                                 */
    epicsInt32       Value)             /* New value to write                                     */
{
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Get the address of the command buffer and command value array for this card.
    */
    iioLo_CommandBuffer  *pCommand = (iioLo_CommandBuffer *)pSlot->CommandBuffer;
    epicsInt32           *CommandArray = &(pCommand->CommandVals);

   /*=====================================================================
    * Critical Section:
    * Lock access to the shared memory buffers while we write the new value.
    */
    LOCK_BUFFERS (iioBufferLock);

    CommandArray[Channel] = Value;

    UNLOCK_BUFFERS (iioBufferLock);
   /*
    * End of Critical Section:
    *====================================================================*/

}/*end iioLo_WriteLong()*/

/**************************************************************************************************
|* iioSm_Report () -- Detailed Device Report for Generic Stepper Motor Controller Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for a binary output card configurued to implement
|*   a stepper motor controller.
|*   A "detailed report" for a generic stepper motor channel consists of:
|*      o  The maximum pulse frequency (Hz)
|*      o  The acceleration table (if any)
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioSm_Report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/

LOCAL_RTN
void iioSm_Report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32           Chan;          /* Channel index                                          */
    epicsUInt32         *ConfigArray;   /* Array of configuration words                           */
    epicsInt32           NumChan;       /* Number of stepper motor channels on this card          */
    iioSm_ConfigBuffer  *pConfig;       /* Address of configuration buffer                        */
    epicsFloat64         Rate;          /* Maximum pulse rate                                     */
    epicsInt32           TableIndex;    /* Acceleration table index                               */
    epicsUInt32          Value;         /* Configuration word value                               */
    epicsUInt32          Width;         /* Pulse width                                            */

   /*---------------------
    * Get the configuration buffer.
    * Return if card has not been configured.
    */
    if (NULL == (pConfig = (iioSm_ConfigBuffer *)pSlot->ConfigBuffer))
      return;

   /*---------------------
    * Get the size and address of the configuration array
    */
    NumChan = pSlot->NumChan;
    ConfigArray = &(pConfig->Config);
    
   /*---------------------
    * Display the pulse rate and acceleration table information for each channel
    */
    printf ("\n         Chan   Max Pulse Rate   Pulse Width  Table");
    printf ("\n         ----   --------------   -----------  ---------------------------\n");

    for (Chan = 0;  Chan < NumChan;  Chan++) {

       /*---------------------
        * Extract the pulse width, pulse rate and acceleration table index from the
        * configuration word. If the width is zero, use the default width. Convert the rate
        * from microseconds between pulses to Hz.
        */
        Value = ConfigArray[Chan];
        TableIndex = iioGetSubField (Value, IIO_SM_TABLE);

        Width = iioGetSubField (Value, IIO_SM_WIDTH);
        if (0 == Width) Width = IIO_SM_WIDTH_DEFAULT;

        Rate  = iioGetSubField(Value, IIO_SM_VELOCITY);
        Rate  = 1.0 / (Rate * 1.e-6);

       /*---------------------
        * Display the channel number, pulse rate, and table index
        */
        printf ("         %4d   %11.2f Hz      %3d uSec   %3d = ", Chan, Rate, Width, TableIndex);

       /*---------------------
        * Display the descriptive text for the accleration table
        */
        if (TableIndex <= IIO_NUM_SM_TABLES)
            printf ("%s\n", iioSmTableString[TableIndex]);
        else
            printf ("Undefined table number\n");

    }/*end for each stepper motor channel*/

    printf ("\n");

}/*end iioSm_Report()*/






/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*            NI 9474 8-Channel Sourcing Binary Output Card (Stepper Motor Control)               */
/*                                                                                                */

/**************************************************************************************************
|* ni9474SM_ClearCommands () -- Clear Stepper Motor Commands
|*-------------------------------------------------------------------------------------------------
|*
|* This routine is called after the command buffers have been sent to the FPGA for processing.
|* It zero's out the pulse count on each of the 9474SM stepper motor channels so that the command
|* does not get repeated the next time the command buffers are sent (unless, of course, EPICS has
|* issued another command.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   o Make sure the 9474 module is being used as a stepper motor controller and not as
|*     a binary output module.
|*   o Clear all 4 channels in the 9474SM Command Buffer.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9474SM_ClearCommands (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*
|*-------------------------------------------------------------------------------------------------
|* NOTES:
|* o This routine assumes that it has been called with the shared memory buffers locked.
|*
\**************************************************************************************************/

LOCAL_RTN
void ni9474SM_ClearCommands (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32               i;                 /* Local index variable                           */
    ni9474SM_CommandBuffer  *pCommandBuffer;    /* Address of 9474SM Command Buffer               */

   /*---------------------
    * Only clear the command values if the 9474 is being used as a stepper motor controller
    */
    if (IIO_IO_TYPE_STEPPER_MOTOR != pSlot->ioType)
        return;

   /*---------------------
    * Get the address of the 9474 Command Buffer
    */
    pCommandBuffer = (ni9474SM_CommandBuffer *)pSlot->CommandBuffer;

   /*---------------------
    * Zero out all the command values for this card to indicate that the
    * commands have been sent to the FPGA.
    */
    for (i = 0;  i < NI9474SM_NUM_CHANNEL;  i++)
        pCommandBuffer->Command[i] = 0;

}/*end ni9474SM_ClearCommands()*/


epicsStatus iioWriteWave (iio_SlotStruct* pSlot, epicsUInt32* values, epicsUInt32 channel, epicsUInt32 length) {
    epicsStatus status=IIO_ERROR_NULL;
    int i;
    int num_packets, packet_size; /* multi-packet message variables */
    if (length>2048) return (IIO_ERROR_OVERFLOW);
   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();
    
    num_packets=(length>>7) + (((length&0x7F)!=0)?1:0);
    for (i=0; i < num_packets; i++) {
        packet_size=(i<(num_packets-1))?0x080:length&0x7F;
        buildMsgHeader (MsgFIFOBuffer,  IIO_BUFFER_TYPE_DATA, pSlot->MiscBuffer[0],channel+(i<<4), packet_size);
        memcpy(&MsgFIFOBuffer[1],&values[i<<7],sizeof(epicsUInt32)*(packet_size));
        status=IIO_sendFIFOMsg(&IIOparameters,(uint32_t*)MsgFIFOBuffer);
        if (status) break;
    }
    if (!status) {
        buildMsgHeader (MsgFIFOBuffer,  IIO_BUFFER_TYPE_COMMAND, pSlot->MiscBuffer[0],channel, 0);
        status=IIO_sendFIFOMsg(&IIOparameters,(uint32_t*)MsgFIFOBuffer);   /* send swap waveform command */
    }
    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/
    return status;
}
