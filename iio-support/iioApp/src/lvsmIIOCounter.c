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

/**************************************************************************************************/
/*  Other Header Files Required by This File                                                      */
/**************************************************************************************************/

#include <stdlib.h>             /* Standard C library routines and definitions                    */
#include <stdio.h>              /* Standard C I/O routines and definitions                        */
#include <string.h>             /* Standard C string and memory manipulation routines             */

#include <epicsTypes.h>         /* EPICS Architecture-independent type definitions                */

#include <lvsmIIOLib.h>         /* LabVIEW/EPICS Industrial I/O shared memory interface library   */
#include <lvsmIIOCounter.h>         /* LabVIEW/EPICS Industrial I/O shared memory interface library   */


/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                              NI 9401 Binary Input/Output Card                                  */
/*                                                                                                */

/**************************************************************************************************
|* ni9401_report () -- Detailed Device Report for NI 9401 Binary Input/Output Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9401 binary input/output card.
|*   For the NI 9401 card used as a binary counter, a "detailed report" consists of:
|*      o  The integration (count) time for each channel (in milliseconds)
|*      o  The overflow status of the counter
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9401_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/


void ni9401_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32   Chan;         /* Channel index                                                   */
    epicsInt32   Value;        /* Counter value                                                   */

   /*---------------------
    * Report for 9401 cards used as counter modules
    */
    if (IIO_IO_TYPE_COUNTER == pSlot->ioType) {

       /*---------------------
        * Get the configuration buffer and the data buffer
        * Return if card has not been configured.
        */
        ni9401C_ConfigBuffer  *pConfig = (ni9401C_ConfigBuffer *)pSlot->ConfigBuffer;
        ni9401C_DataBuffer    *pData   = (ni9401C_DataBuffer *)pSlot->DataBuffer;
            
        if (NULL == pConfig) return;
        if (NULL == pData) return;

       /*---------------------
        * Display the count time and overflow state for each channel
        */
        printf ("\n         Chan   OverFlow   Count Time (mSec)");
        printf ("\n         ----   --------   ----------------\n");

        for (Chan = 0;  Chan < NI9401C_NUM_CHANNEL;  Chan++) {
            Value = pData->Value[Chan];
            printf ("         %4d       %s       %16d\n",
                    Chan,                       /* Channel number */
                    (Value < 0) ? "T" : "F",    /* Overflow state */
                    pConfig->CountTime[Chan]);  /* Count time     */
        }/*end for each 9401 channel*/

    }/*end if module is being used as a frequency counter*/

    printf ("\n");

}/*end ni9401_report()*/

/**************************************************************************************************
|* ni9401_Read () -- Get Data Value From A 9401 Binary Input/Output Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the value for the specified NI 9401 channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9401_Read (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9401 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the value
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK                 If there were no errors.
|*                                            IIO_ERROR_OVERFLOW If there was a counter overflow
|*                                            ERROR              If there was some other problem
|*
\**************************************************************************************************/


epicsStatus ni9401_Read (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should read                   */
    epicsInt32           *Raw)                  /* Pointer to the location to receive the value   */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    epicsInt32            Value;                /* Value read from the selected channel           */
    epicsStatus           Status;               /* Module status                                  */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Read the channel value from a 9401 configured as a counter module.
    */
    if (IIO_IO_TYPE_COUNTER == pSlot->ioType) {

       /*---------------------
        * Get the address of the data buffer
        */
        ni9401C_DataBuffer  *pData = (ni9401C_DataBuffer *)pSlot->DataBuffer;

       /*=====================================================================
        * Critical Section:
        * Lock Access to the Shared Memory Buffers.
        */
        iioLockBuffers();

       /*---------------------
        * Get the counter value and module status
        */
        Value = pData->Value[Channel];
        Status = pData->Header.Status;

        iioUnlockBuffers();
       /*
        * End of Critical Section:
        *====================================================================*/

       /*---------------------
        * Check for counter overflow
        * If found (and there isn't anything else seriously wrong),
        * return a "saturated" value and an "overflow" error status
        */
        if ((0 == Status) && (Value < 0)) {
            Value = 0x7fffffff;
            Status = IIO_ERROR_OVERFLOW;
        }/*end if counter overflow*/

       /*---------------------
        * Return the counter value and the status
        */
        *Raw = Value;
        return Status;

    }/*end if 9401C counter module*/

   /*---------------------
    * Other uses of the 9401 Binary Input/Output card are not yet supported
    */
    return ERROR;

}/*end ni9401_Read()*/


/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                              NI 9425 Binary Input/Output Card                                  */
/*                                                                                                */

/**************************************************************************************************
|* ni9425_report () -- Detailed Device Report for NI 9425 Binary Input/Output Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9425 binary input/output card.
|*   For the NI 9425 card used as a binary counter, a "detailed report" consists of:
|*      o  The integration (count) time for each channel (in milliseconds)
|*      o  The overflow status of the counter
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9425_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/


void ni9425_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32   Chan;         /* Channel index                                                   */
    epicsInt32   Value;        /* Counter value                                                   */

   /*---------------------
    * Report for 9425 cards used as counter modules
    */
    if (IIO_IO_TYPE_COUNTER == pSlot->ioType) {

       /*---------------------
        * Get the configuration buffer and the data buffer
        * Return if card has not been configured.
        */
        ni9425C_ConfigBuffer  *pConfig = (ni9425C_ConfigBuffer *)pSlot->ConfigBuffer;
        ni9425C_DataBuffer    *pData   = (ni9425C_DataBuffer *)pSlot->DataBuffer;
            
        if (NULL == pConfig) return;
        if (NULL == pData) return;

       /*---------------------
        * Display the count time and overflow state for each channel
        */
        printf ("\n         Chan   OverFlow  Continuous  Count Time (mSec)");
        printf ("\n         ----   --------  ----------  ----------------\n");

        for (Chan = 0;  Chan < NI9425C_NUM_CHANNEL;  Chan++) {
            Value = pData->Value[Chan];
            printf ("         %4d       %s           %s       %16d\n",
                    Chan,                                                   /* Channel number */
                    (Value < 0) ? "T" : "F",                                /* Overflow state */
                    ((pConfig->CountTime[Chan]&0x80000000)==0) ? "N" : "Y", /* Continuous readout */                    
                    pConfig->CountTime[Chan]&0x7FFFFFFF);                   /* Count time     */
        }/*end for each 9425 channel*/

    }/*end if module is being used as a frequency counter*/

    printf ("\n");

}/*end ni9425_report()*/

/**************************************************************************************************
|* ni9425_Read () -- Get Data Value From A 9425 Binary Input/Output Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the value for the specified NI 9425 channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9425_Read (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9425 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the value
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK                 If there were no errors.
|*                                            IIO_ERROR_OVERFLOW If there was a counter overflow
|*                                            ERROR              If there was some other problem
|*
\**************************************************************************************************/


epicsStatus ni9425_Read (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should read                   */
    epicsInt32           *Raw)                  /* Pointer to the location to receive the value   */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    epicsInt32            Value;                /* Value read from the selected channel           */
    epicsStatus           Status;               /* Module status                                  */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Read the channel value from a 9425 configured as a counter module.
    */
    if (IIO_IO_TYPE_COUNTER == pSlot->ioType) {

       /*---------------------
        * Get the address of the data buffer
        */
        ni9425C_DataBuffer  *pData = (ni9425C_DataBuffer *)pSlot->DataBuffer;

       /*=====================================================================
        * Critical Section:
        * Lock Access to the Shared Memory Buffers.
        */
        iioLockBuffers();

       /*---------------------
        * Get the counter value and module status
        */
        Value = pData->Value[Channel];
        Status = pData->Header.Status;

        iioUnlockBuffers();
       /*
        * End of Critical Section:
        *====================================================================*/

       /*---------------------
        * Check for counter overflow
        * If found (and there isn't anything else seriously wrong),
        * return a "saturated" value and an "overflow" error status
        */
        if ((0 == Status) && (Value < 0)) {
            Value = 0x7fffffff;
            Status = IIO_ERROR_OVERFLOW;
        }/*end if counter overflow*/

       /*---------------------
        * Return the counter value and the status
        */
        *Raw = Value;
        return Status;

    }/*end if 9425C counter module*/

   /*---------------------
    * Other uses of the 9425 Binary Input/Output card are not yet supported
    */
    return ERROR;

}/*end ni9425_Read()*/

