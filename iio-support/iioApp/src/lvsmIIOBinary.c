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
#include <lvsmIIOBinary.h>         /* LabVIEW/EPICS Industrial I/O shared memory interface library   */

/*=====================
 * Binary Command Type
 */
LOCAL char *iioBinCmdTypeString [IIO_NUM_BIN_CMD_TYPES] = {
    "Command Only",
    "Momentary NO",
    "Momentary NC",
    "Latch Back"
};

/**************************************************************************************************
|* binCmdType () -- Return The Binary Command Type
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|* Extract the binary output channel command type from the binary output configuration array
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      type = binCmdType (&ConfigArray, Channel);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      ConfigArray   = (iio_BoConfigStruct *)   Address of the binary output configuration array
|*      Channel       = (epicsInt32)             Channel number of the desired output channel.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      type          = (epicsUInt16)            The type of binary output command this channel
|*                                               implements (Command Only, Momentary, Latchback)
|*
\**************************************************************************************************/

epicsUInt32 binCmdType (iio_BoConfigStruct *ConfigArray, epicsInt32 Channel)
{

        return iioGetSubField (ConfigArray[Channel].CommandInfo, IIO_BIN_CMD_TYPE);

}/*end binCmdType()*/

/**************************************************************************************************
|* binCmdRbSlot () -- Return The Slot Number of the Binary Command's Readback Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|* Extract the binary output channel readback slot number from the binary output configuration
|* array.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      type = binCmdRbSlot (&ConfigArray, Channel);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      ConfigArray   = (iio_BoConfigStruct *)   Address of the binary output configuration array
|*      Channel       = (epicsInt32)             Channel number of the desired output channel.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      type          = (epicsUInt16)            Slot number of the readback channel assigned
|*                                               to this output channel.
|*                                               Slot 0 indicates there is no readback channel.
|*
\**************************************************************************************************/

epicsUInt32 binCmdRbSlot (iio_BoConfigStruct *ConfigArray, epicsInt32 Channel)
{

        return iioGetSubField (ConfigArray[Channel].ReadBackChan, IIO_BIN_RBCK_CARD);

}/*end binCmdRbSlot()*/


/**************************************************************************************************/
/*                                 Semi-Card-Specific Routines                                    */
/*                          32-Channel (Or Less) Binary Output Cards                              */
/*                                                                                                */

/**************************************************************************************************
|* iioBo32_ReadBinary () -- Get Readback Values and Status from the Data Buffer
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the desired readback bit setting(s) from the binary output Data Buffer.  Only the bit(s)
|*   specified in the "Mask" parameter are returned.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = iioBo32_ReadBinary (pSlot, Mask, &Value);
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
|*                                              bit(s) had errors.
|*                                        ERROR If there was either an output card or a readback
|*                                              error.
|*
\**************************************************************************************************/


epicsStatus iioBo32_ReadBinary (iio_SlotStruct *pSlot, epicsUInt32 Mask, epicsUInt32 *Value)
{
   /*---------------------
    * Local variables
    */
    iioBo32_DataBuffer  *pBuffer;       /* Pointer to the data buffer for this card               */
    epicsStatus          status;        /* Status of the last read on this card                   */

   /*---------------------
    * Get the address of the data buffer
    */
    pBuffer = (iioBo32_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Extract the bit we want from the data buffer
    */
    *Value = pBuffer->ReadbackVals & Mask;

   /*---------------------
    * Extract the status of the readback channel from the data buffer
    */
    if (pBuffer->StatusMask & Mask)
         status = ERROR;
    else status = OK;

    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

    return status;

}/*end iioBo32_ReadBinary()*/

/**************************************************************************************************
|* iioBo32_WriteBinary () -- Set Command Bit(s) in a Binary Output Command Buffer
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Set a new binary setpoint for the selected bit(s) in the Command Buffer for this record's card.
|*   The function is moderated by the Command Buffer's "status" field (see function description
|*   for the iioWriteBinary() routine).
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioBo32_WriteBinary (pSlot, Mask, Value, NewCmd);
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


void iioBo32_WriteBinary (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct  *pSlot,             /* Address of the slot structure for this card            */
    epicsUInt32      Mask,              /* Mask of which bits are active for this command         */
    epicsUInt32      Value,             /* New command bits to be sent                            */
    epicsUInt8       NewCmd)            /* True if this call resulted from an EPICS command       */
{
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Get the address of the command buffer for this card.
    */
    iioBo32_CommandBuffer  *pCommand = (iioBo32_CommandBuffer *)pSlot->CommandBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Set the new bit(s) in the command setpoint field of the CommandBuffer
    * However, don't change the command setpoint if this is a value change from
    * a readback and there is an EPICS command waiting to be processed.
    */
    if (NewCmd || !(pCommand->Header.Status & Mask))
        pCommand->CommandVals = (pCommand->CommandVals & ~Mask) | (Value & Mask);

   /*---------------------
    * If this is a new EPICS command, set the same mask bits in the status field
    * of the command buffer header.
    */
    if (NewCmd)
        pCommand->Header.Status |= Mask;

    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

}/*end iioBo32_WriteBinary()*/

/**************************************************************************************************
|* iioBo32_CommandChanges () -- Return Mask of New Command Setpoints and Statuses
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   This routine returns a mask of binary command channel readbacks that are different from
|*   (and hence, potential replacements for) the current binary command setpoits.  It also returns
|*   a bitmap of the error state of each of the readback values.  The caller can use these two
|*   masks to determine which binary command setpoints need to be changed in order to reflect
|*   the current readback value and status.
|*
|*   The change mask is defined as those command setpoints that differ from the readback
|*   channels, but do not have an EPICS command still pending (i.e. only those command channels
|*   that are subject to being changed by the current readback value).
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioBo32_CommandChanges (pSlot, &ChangeMask, &StatusMask);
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


void iioBo32_CommandChanges (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct *pSlot,                      /* Pointer to slot structure                      */
    epicsUInt32    *ChangeMask,                 /* Address of returned change mask                */
    epicsUInt32    *StatusMask)                 /* Address of returned status mask                */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    epicsUInt32             CommandMask;        /* Mask of pending EPICS commands                 */
    epicsUInt32             CommandValues;      /* Mask of current command setpoints              */
    iioBo32_CommandBuffer  *pCommand;           /* Address of the command buffer for this slot    */
    iioBo32_DataBuffer     *pData;              /* Address of the data buffer for this slot       */
    epicsUInt32             ReadbackValues;     /* Mask of current readback values                */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Get pointers to the command and readback data buffers for this slot
    */
    pCommand = (iioBo32_CommandBuffer *)pSlot->CommandBuffer;
    pData = (iioBo32_DataBuffer *)pSlot->DataBuffer;

   /*---------------------
    * Get masks for:
    *  o The current command setpoints
    *  o The readback values (potential new command setpoints)
    *  o The pending EPICS commands (not yet sent to the FPGA)
    *  o The readback statuses (O = OK, 1 = ERROR)
    */
    CommandValues  = pCommand->CommandVals;
    CommandMask    = pCommand->Header.Status;
    ReadbackValues = pData->ReadbackVals;

   /*---------------------
    * Change mask is the list of readback values that are different from the command values
    * and that do not have EPICS commands pending.
    */
    *ChangeMask = (CommandValues ^ ReadbackValues) & (~CommandMask);
    *StatusMask = pData->StatusMask;

}/*end iioBo32_CommandChanges()*/

/**************************************************************************************************
|* iioBo32_Report () -- Detailed Device Report for Binary Command Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for each of the channels on a binary command card.
|*   For a binary command channel, the "detailed report" consists of:
|*      o  The channel type ("Command Only", "Momentary NO", "Momentary NC", "Latchback")
|*      o  The hold time ("Momentary" and "Latchback").
|*      o  The readback channel slot and channel number ("Momentary" and "Latchback").
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioBo32_Report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/


void iioBo32_Report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32             Chan;                /* Channel Index                                  */
    iio_BoConfigStruct    *ConfigArray;         /* Array of configuration words                   */
    epicsUInt16            CommandType;         /* Which type of binary command channel this is   */
    epicsUInt16            HoldTime;            /* Command hold time (in milliseconds)            */
    epicsInt32             NumChan;             /* Number of binary output channels on this card  */
    iioBo32_ConfigBuffer  *pConfig;             /* Address of configuration buffer                */
    epicsUInt8             RbCard;              /* Slot number for readback card                  */
    epicsUInt8             RbChan;              /* Channel number for readback card               */
    epicsUInt8             IlCard;              /* Slot number for readback card                  */
    epicsUInt8             IlChan;              /* Channel number for readback card               */
    epicsUInt16            Split;               /* Channel number for readback card               */

   /*---------------------
    * Get the configuration buffer.
    * Return if card has not been configured.
    */
    if (NULL == (pConfig = (iioBo32_ConfigBuffer *)pSlot->ConfigBuffer))
      return;

   /*---------------------
    * Get the size and address of the configuration array
    */
    NumChan = pSlot->NumChan;
    
    Split=(pSlot->ioType==IIO_IO_TYPE_BINARYIO);  /* Only the second half (higher numbered) of the channels are outputs */
    if (Split) NumChan>>=1;
    
    ConfigArray = &(pConfig->Config[0]);
    
   /*---------------------
    * Print channel information header
    */
    printf ("\n         Chan     Type       Hold Time  Readback  Interlock");
    printf ("\n         ----  ------------  ---------  --------  ---------\n");

   /*---------------------
    * Loop to print channel information
    */
    for (Chan = 0;  Chan < NumChan;  Chan++) {

       /*---------------------
        * Print the channel number and the command type.
        */
        CommandType = iioGetSubField (ConfigArray[Chan].CommandInfo,  IIO_BIN_CMD_TYPE);
        printf ("         %4d  %12s", (Split?Chan+NumChan:Chan), iioBinCmdTypeString[CommandType]);

       /*---------------------
        * If this is not a "Command Only" channel,
        * also print the hold time and the readback channel.
        */
        if ((IIO_BIN_CMD_CMD_ONLY != CommandType)) {

           /*---------------------
            * Display the hold time
            */
            HoldTime = iioGetSubField (ConfigArray[Chan].CommandInfo,  IIO_BIN_HOLD_TIME);
            printf ("  %9d", HoldTime);

           /*---------------------
            * Display the readback channel if one is assigned.
            */
            RbCard   = iioGetSubField (ConfigArray[Chan].ReadBackChan, IIO_BIN_RBCK_CARD);
            RbChan   = iioGetSubField (ConfigArray[Chan].ReadBackChan, IIO_BIN_RBCK_CHAN);

            if (RbCard|RbChan) printf ("    C%d S%-2d", RbCard, RbChan);
            else        printf ("    None  ");
        }/*end if this is not a Command Only channel*/    
        else printf ("                     ");
        
        IlCard   = iioGetSubField (ConfigArray[Chan].ReadBackChan, IIO_ILCK_CARD);
        IlChan   = iioGetSubField (ConfigArray[Chan].ReadBackChan, IIO_ILCK_CHAN);

        if (IlCard||IlChan) printf ("    C%d S%d", IlCard, IlChan);
        else        printf ("    None");      

       /*---------------------
        * End the line for this channel
        */
        printf ("\n");

    }/*end for each channel*/

}/*end iioBo32_Report()*/



/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                        NI 9425 32-Channel Sinking Binary Input Card                            */
/*                                                                                                */

/**************************************************************************************************
|* ni9425_ReadBinary () -- Get Readabck Values and Status from the 9425 Data Buffer
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the desired readback bit setting(s) from the 9425 Data Buffer.  Only the bit(s)
|*   specified in the "Mask" parameter are returned.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9425_ReadBinary (pSlot, Mask, &Value);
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
|*      status      = (epicsStatus)       OK    If there were no hardware errors in the 9425 card.
|*                                        ERROR If there was a hardware error in the 9425 card.
|*
\**************************************************************************************************/


epicsStatus ni9425_ReadBinary (iio_SlotStruct *pSlot, epicsUInt32 Mask, epicsUInt32 *Value)
{
   /*---------------------
    * Local variables
    */
    ni9425_DataBuffer  *pBuffer;        /* Pointer to the data buffer for this card               */
    epicsStatus         status;         /* Status of the last read on this card                   */

    pBuffer = (ni9425_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Extract the bits and the status from the data buffer
    */
    *Value = pBuffer->Value & Mask;
    status = pBuffer->Header.Status;

    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

    return status;

}/*end ni9425_ReadBinary()*/
/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                        LCS 0001 32-Channel Sinking Binary Input Card                            */
/*                                                                                                */

/**************************************************************************************************
|* lcs0001_ReadBinary () -- Get Readabck Values and Status from the 0001 Data Buffer
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the desired readback bit setting(s) from the 0001 Data Buffer.  Only the bit(s)
|*   specified in the "Mask" parameter are returned.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = lcs0001_ReadBinary (pSlot, Mask, &Value);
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
|*      status      = (epicsStatus)       OK    If there were no hardware errors in the 0001 card.
|*                                        ERROR If there was a hardware error in the 0001 card.
|*
\**************************************************************************************************/


epicsStatus lcs0001_ReadBinary (iio_SlotStruct *pSlot, epicsUInt32 Mask, epicsUInt32 *Value)
{
   /*---------------------
    * Local variables
    */
    lcs0001_DataBuffer  *pBuffer;        /* Pointer to the data buffer for this card               */
    epicsStatus         status;         /* Status of the last read on this card                   */

    pBuffer = (lcs0001_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Extract the bits and the status from the data buffer
    */
    *Value = pBuffer->Value & Mask;
    status = pBuffer->Header.Status;

    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

    return status;

}/*end lcs0001_ReadBinary()*/


