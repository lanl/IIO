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
#include <lvsmIIOAnalog.h>      /* LabVIEW/EPICS Industrial I/O shared memory interface library   */

/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                              NI 9401M Binary Input/Output Card                                  */
/*                                                                                                */

/**************************************************************************************************
|* ni9401M_report () -- Detailed Device Report for NI 9401M Binary Input/Output Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9401M binary input/output card.
|*   For the NI 9401 card used as a manchester input, a "detailed report" consists of:
|*      o  The timeout status of each input
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9401M_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/


void ni9401M_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32   Chan;         /* Channel index                                                   */
    epicsInt32   Value;        /* Channel index                                                   */
    epicsInt32   Error;        /* Counter value                                                   */

   /*---------------------
    * Report for 9401M cards used as manchester modules
    */
    if (IIO_IO_TYPE_ANALOG_IN == pSlot->ioType) {

       /*---------------------
        * Get the configuration buffer and the data buffer
        * Return if card has not been configured.
        */
        ni9401M_ConfigBuffer  *pConfig = (ni9401M_ConfigBuffer *)pSlot->ConfigBuffer;
        ni9401M_DataBuffer    *pData   = (ni9401M_DataBuffer *)pSlot->DataBuffer;
            
        if (NULL == pConfig) return;
        if (NULL == pData) return;

       /*---------------------
        * Display the count time and overflow state for each channel
        */
        printf ("\n         Chan   Value  Timeout");
        printf ("\n         ----   ------ -------\n");
        iioLockBuffers();
        for (Chan = 0;  Chan < NI9401M_NUM_CHANNEL;  Chan++) {
            if (Chan & 1) {
                Value = iioGetSubField (pData->Value[Chan >> 1], NI9401M_SECOND_WORD);
                Error = iioGetSubField (pData->Error[Chan >> 1], NI9401M_SECOND_WORD);
            } else  {
                Value = iioGetSubField (pData->Value[Chan >> 1], NI9401M_FIRST_WORD);
                Error = iioGetSubField (pData->Error[Chan >> 1], NI9401M_FIRST_WORD);
            };
            printf ("         %4d   %#06x    %s\n",
                    Chan,                       /* Channel number */
                    (epicsInt16)Value,
                    (Error != 0) ? "T" : "F");  /* timeout state */
        }/*end for each 9401 channel*/
        iioUnlockBuffers();
    }/*end if module is being used to read manchester data*/

    printf ("\n");

}/*end ni9401M_report()*/

/**************************************************************************************************
|* ni9401M_Read () -- Get Data Value From A 9401M Binary Input/Output Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the value for the specified NI 9401M channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9401M_Read (pSlot, Channel, &Raw);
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


epicsStatus ni9401M_Read (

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

    epicsInt32            index;                /* Local index variable                           */
    epicsStatus           Status;               /* Module status                                  */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Read the channel value from a 9401 configured as a counter module.
    */
    if (IIO_IO_TYPE_ANALOG_IN == pSlot->ioType) {

       /*---------------------
        * Get the address of the data buffer
        */
        ni9401M_DataBuffer  *pData = (ni9401M_DataBuffer *)pSlot->DataBuffer;

      /*=====================================================================
        * Critical Section:
        * Lock Access to the Shared Memory Buffers.
        */
        iioLockBuffers();

       /*---------------------
        * Extract the data for our channel from the data buffer.
        * If the channel number is even, the data is in the first (high order) 16 bits.
        * If the channel number is odd, the data is in the second (low order) 16 bits.
        */
        index = Channel >> 1;
        Status=pData->Header.Status;
        if (Channel & 1) {
            *Raw = iioGetSubField (pData->Value[index], NI9401M_SECOND_WORD);
            if (Status==0) Status=iioGetSubField (pData->Error[index], NI9401M_SECOND_WORD);
        } else {
            *Raw = iioGetSubField (pData->Value[index], NI9401M_FIRST_WORD);
            if (Status==0) Status=iioGetSubField (pData->Error[index], NI9401M_FIRST_WORD);
        }
        iioUnlockBuffers();

        return Status;

    }/*end if 9401M counter module*/

   /*---------------------
    * Other uses of the 9401 Binary Input/Output card are not yet supported
    */
    return ERROR;

}/*end ni9401M_Read()*/

/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                                  NI 9208 Analog Input Card                                     */
/*                                                                                                */

/**************************************************************************************************
|* ni9208_report () -- Detailed Device Report for NI 9208 Analog Input Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9208 analog input card.
|*   For the NI 9208 analog input card, a "detailed report" consists of:
|*      o  The rate setting.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9208_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/


void ni9208_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */

    ni9208_ConfigBuffer  *pBuffer;      /* Pointer to 9208 configuration buffer                   */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pBuffer = (ni9208_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * print out the rate in milliseconds
    */
    if ((epicsInt32)pBuffer->Rate == 0) 
         printf ("         High Speed\n");
    else printf ("         High Resolution\n");

    printf ("\n");

}/*end ni9208_report()*/

/**************************************************************************************************
|* ni9208_ReadCalibrated () -- Get Calibrated Raw Data Value from 9208 ADC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the raw value for the specified NI 9208 channel and return a calibrated raw value.
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9208_ReadCalibrated (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9208 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the calibrated raw value
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK    If the card has no hardware errors.
|*                                            ERROR If there was a hardware error in the 9208 card.
|*
\**************************************************************************************************/


epicsStatus ni9208_ReadCalibrated (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should read                   */
    epicsInt32           *Raw)                  /* Calibrated value (raw)                         */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    ni9208_ConfigBuffer  *pConfigBuffer;        /* Pointer to 9208 configuration buffer           */
    ni9208_DataBuffer    *pDataBuffer;          /* Pointer to 9208 data buffer                    */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the data and calibration buffers for this card
    */
    pConfigBuffer = (ni9208_ConfigBuffer *)pSlot->ConfigBuffer;
    pDataBuffer   = (ni9208_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Extract the data for our channel from the data buffer.
    */

    *Raw = pDataBuffer->Value[Channel];
    
    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/
    *Raw|=(*Raw & 0x0800000) ? 0xFF000000:0;  /* sign extend the 24-bit value */

   /*---------------------
    * Return the hardware status from the card.
    */
    return pDataBuffer->Header.Status;

}/*end ni9208_ReadCalibrated()*/

/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                                  NI 9205 Analog Input Card                                     */
/*                                                                                                */

/**************************************************************************************************
|* ni9205_report () -- Detailed Device Report for NI 9205 Analog Input Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9205 analog input card.
|*   For the NI 9205 analog input card, a "detailed report" consists of:
|*      o  The input gain settings for each of the 16 differential input channels.
|*      o  The calibration values for each of the four supported input gaines.
|*      o  The linearization coefficients.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9205_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/

/*=====================
 * NI 9205 Analog Input Range Values
 */
LOCAL char *ni9205_RangeString [NI9205_NUM_RANGE] = {
    " 10 Volt",
    "  5 Volt",
    "  1 Volt",
    "200 mV  "
};

/*=====================
 * NI 9205 Analog Input Calibrated Raw Value Scale Factors
 */
LOCAL epicsFloat64 ni9205_RawScale [NI9205_NUM_RANGE] = {
       3276.8,          /* Scale factor for 10 volt range                                         */
       6553.6,          /* Scale factor for 5 volt range                                          */
      32768.0,          /* Scale factor for 1 volt range                                          */
     163840.0           /* Scale factor for 200 millivolt range                                   */
};

void ni9205_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32            Chan;         /* Channel index                                          */
    epicsInt32            i;            /* Local loop counter                                     */
    ni9205_ConfigBuffer  *pBuffer;      /* Pointer to 9205 configuration buffer                   */
    epicsUInt32           Range;        /* Range index                                            */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pBuffer = (ni9205_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * If this is a triggered ADC, print out the trigger delay in microseconds
    */
    if ((epicsInt32)pBuffer->TriggerDelay < 0)
         printf ("         Auto Trigger\n");
    else {
        printf ("         Trigger Delay = %d microSeconds\n", pBuffer->TriggerDelay & 0x3FFFFFFF);
        if (pBuffer->TriggerDelay & 0x40000000) printf ("         1 second timeout\n");
        else printf ("        16 ms timeout\n");
    }
   /*---------------------
    * Display the range setting for each channel
    */
    printf ("\n         Chan   Range\n         ----  --------\n");
    for (Chan = 0;  Chan < NI9205_NUM_CHANNEL;  Chan++) {
        Range = pBuffer->Range[Chan];
        if (Range <NI9205_NUM_RANGE) 
            printf ("         %4d  %s\n", Chan, ni9205_RangeString[Range]);
        else 
            printf ("         %4d  Invalid '%#x'\n", Chan, Range);
    }/*end for each 9205 channel*/

   /*---------------------
    * Display the calibration values for each voltage range
    */
    printf ("\n         Calibration Values:\n         ------------------\n");
    for (Range = 0;  Range < NI9205_NUM_RANGE;  Range++) {
        printf ("         %s: Slope = %10.6g  Intercept = %10.6g\n",
                ni9205_RangeString[Range],
                pBuffer->CalDouble[Range].LSB,
                pBuffer->CalDouble[Range].Offset);
    }/*end for each range*/

   /*---------------------
    * Display the linearization coefficients
    */
    printf ("\n         Linearization Coefficients:\n         --------------------------\n");
    printf ("         ");
    for (i=0;  i < NI9205_NUM_COEF;  i++) {
        printf ("%10.6g  ", pBuffer->Coefficient[i]);
    }/*end for each coefficient*/

    printf ("\n\n");

}/*end ni9205_report()*/

/**************************************************************************************************
|* ni9205_ReadCalibrated () -- Get Calibrated Raw Data Value from 9205 ADC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the raw value for the specified NI 9205 channel and use the card-specific calibration
|*   parameters to return a calibrated raw value.
|*
|*   The calibrated raw value is obtained as follows:
|*      o The raw value (rv) is obtained, and "linearized" using the card-specific linearization
|*        parameters (p0-p3) found in the 9205 Configuration Buffer:
|*
|*          XL = p0 + p1*rv + p2*rv**2 + p3*rv**3
|*
|*      o The card-specific slope (LSB value) and offset are then applied based on the channel's
|*        input range:
|*
|*          Volts = Slope[range] * XL + Offset[range]
|*
|*      o The calibrated raw value is computed by scaling the computed voltage back to a
|*        full 16-bit value (+/- 32768), again, based on the channel's input range.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9205_ReadCalibrated (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9205 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the calibrated raw value
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT INPUTS:
|*      ni9205_RawScale = (epicsFloat64[])    Array of voltage-to-raw scale factors for each of the
|*                                            NI 9205's four input range values.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK    If the card has no hardware errors.
|*                                            ERROR If there was a hardware error in the 9205 card.
|*
\**************************************************************************************************/


epicsStatus ni9205_ReadCalibrated (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should read                   */
    epicsInt32           *Raw)                  /* Calibrated value (raw)                         */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    epicsInt32            index;                /* Local index variable                           */
    epicsFloat64          LinVal;               /* Linearized raw value                           */
    ni9205_ConfigBuffer  *pConfigBuffer;        /* Pointer to 9205 configuration buffer           */
    ni9205_DataBuffer    *pDataBuffer;          /* Pointer to 9205 data buffer                    */
    iio_DblCalStruct     *pRangeCal;            /* Pointer to range calibration data              */
    epicsUInt32           Range;                /* Range setting for this channel                 */
    epicsFloat64          Voltage;              /* Linearized voltage value for this channel      */
    epicsFloat64          x;                    /* Floating point raw value before linearization  */
    epicsFloat64          xi;                   /* x**i value used in linearization polynomial    */
    epicsFloat64          Round;                /* Roundup value for conversion to integer        */
    epicsStatus           status;
    epicsUInt32           RangeBit;

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the data and calibration buffers for this card
    */
    pConfigBuffer = (ni9205_ConfigBuffer *)pSlot->ConfigBuffer;
    pDataBuffer   = (ni9205_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Extract the data for our channel from the data buffer.
    * If the channel number is even, the data is in the first (high order) 16 bits.
    * If the channel number is odd, the data is in the second (low order) 16 bits.
    */
    index = Channel >> 1;
    if (Channel & 1)
        x = iioGetSubField (pDataBuffer->Value[index], NI9205_SECOND_WORD);
    else
        x = iioGetSubField (pDataBuffer->Value[index], NI9205_FIRST_WORD);

    status=pDataBuffer->Header.Status;
    if (!status && pConfigBuffer->Options & NI9205_RANGE_LIMITS) {  /* FPGA design has range checking */
        RangeBit=1<<Channel;
        status=(pDataBuffer->InRange & RangeBit)?status:IIO_ERROR_LORANGE;
        RangeBit<<=16;
        status=(pDataBuffer->InRange & RangeBit)?status:IIO_ERROR_HIRANGE;
    }
    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

   /*---------------------
    * Apply the linearization polynomial to the raw data
    */
    xi = x;
    LinVal = pConfigBuffer->Coefficient[0];
    for (index = 1;  index < NI9205_NUM_COEF;  index++) {
        LinVal += xi * pConfigBuffer->Coefficient[index];
        xi *= x;
    }/*end linearization loop*/

   /*---------------------
    * Convert the linearized raw value to volts based on the channel's range setting.
    */
    Range = pConfigBuffer->Range[Channel];
    if (Range >=NI9205_NUM_RANGE) return ERROR;
    pRangeCal = &(pConfigBuffer->CalDouble[Range]);
    Voltage = LinVal * pRangeCal->LSB + pRangeCal->Offset;

   /*---------------------
    * Convert the voltage back to calibrated raw data based on the channel's range setting
    */
    Round = (Voltage < 0.0) ? -0.5 : 0.5;
    *Raw = (Voltage * ni9205_RawScale[Range]) + Round;

   /*---------------------
    * Return the hardware status from the card.
    */
    return status;

}/*end ni9205_ReadCalibrated()*/

/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                                 NI 9264 Analog Output Card                                     */
/*                                                                                                */

/**************************************************************************************************
|* ni9264_report () -- Detailed Device Report for NI 9264 Analog Input Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9264 analog output card.
|*   For the NI 9264 analog output card, a "detailed report" consists of:
|*      o  The current setting (raw value, calibrated for hardware) of each channel.
|*      o  The scaled calibration values (slope and offset) fore each channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9264_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/


void ni9264_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32            Chan;          /* Channel index                                         */
    epicsInt32            index;         /* Data buffer array index                               */
    ni9264_ConfigBuffer  *pConfigBuffer; /* Pointer to 9264 configuration buffer                  */
    ni9264_DataBuffer    *pDataBuffer;   /* Pointer to 9264 data buffer                           */
    epicsInt16            DACVal;        /* DAC channel raw value                                 */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pConfigBuffer = (ni9264_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * Get the address of the card's data buffer
    * Quit if the data buffer hasn't been initialized.
    */
    if (NULL == (pDataBuffer = (ni9264_DataBuffer *)pSlot->DataBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * Display the value and calibration parameters for each channel
    */
    printf ("\n         Chan   Value         Slope        Offset");
    printf ("\n         ----  ------  ------------  ------------\n");

    for (Chan = 0;  Chan < NI9264_NUM_CHANNEL;  Chan++) {

       /*=====================================================================
        * Critical Section:
        * Lock Access to the Shared Memory Buffers.
        */
        iioLockBuffers();

       /*---------------------
        * Extract the data for our channel from the data buffer.
        * If the channel number is even, the data is in the first (high order) 16 bits.
        * If the channel number is odd, the data is in the second (low order) 16 bits.
        */
        index = Chan >> 1;
        if (Chan & 1)
            DACVal = iioGetSubField (pDataBuffer->Value[index], NI9264_SECOND_WORD);
        else
            DACVal = iioGetSubField (pDataBuffer->Value[index], NI9264_FIRST_WORD);

        iioUnlockBuffers();
       /*
        * End of Critical Section:
        *====================================================================*/

       /*---------------------
        * Print the channel, value, and scaled calibration values
        */
        printf ("         %4d  %6d  %12.6g  %12.6g\n",
                Chan,
                DACVal,
                pConfigBuffer->CalScaled[Chan].LSB,
                pConfigBuffer->CalScaled[Chan].Offset);

    }/*end for each 9264 channel*/

    printf ("\n\n");

}/*end ni9264_report()*/

/**************************************************************************************************
|* ni9264_ReadCalibrated () -- Get Calibrated Raw Data Value from 9264 DAC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the raw value for the specified NI 9264 channel (calibrated for the desired output
|*   voltage) and use the channel-specific calibration parameters to return a raw value that is
|*   calibrated for use with the EPICS conversion routines.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9264_ReadCalibrated (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9264 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the calibrated raw value
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK    If the card has no hardware errors.
|*                                            ERROR If there was a hardware error in the 9264 card.
|*
\**************************************************************************************************/


epicsStatus ni9264_ReadCalibrated (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should read                   */
    epicsInt32           *Raw)                  /* Calibrated value (raw)                         */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    epicsInt32            index;                /* Local index variable                           */
    ni9264_ConfigBuffer  *pConfigBuffer;        /* Pointer to 9264 configuration buffer           */
    ni9264_DataBuffer    *pDataBuffer;          /* Pointer to 9264 data buffer                    */
    iio_DblCalStruct     *pCal;                 /* Pointer to calibration data for this channel   */
    epicsFloat64          DACVal;               /* DAC value, calibrated for hardware             */
    epicsFloat64          Round;                /* Roundup value for converting to integer        */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the data and calibration buffers for this card
    */
    pConfigBuffer = (ni9264_ConfigBuffer *)pSlot->ConfigBuffer;
    pDataBuffer   = (ni9264_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Extract the data for our channel from the data buffer.
    * If the channel number is even, the data is in the first (high order) 16 bits.
    * If the channel number is odd, the data is in the second (low order) 16 bits.
    */
    index = Channel >> 1;
    if (Channel & 1)
        DACVal = iioGetSubField (pDataBuffer->Value[index], NI9264_SECOND_WORD);
    else
        DACVal = iioGetSubField (pDataBuffer->Value[index], NI9264_FIRST_WORD);
    
    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

   /*---------------------
    * Convert the actual DAC value to its software calibrated equivalent
    */
    pCal = &(pConfigBuffer->CalScaled[Channel]);
    DACVal = DACVal * pCal->LSB + pCal->Offset;
    Round = (DACVal < 0.0) ? -0.5 : +0.5;
    *Raw = (epicsInt32)(DACVal + Round); 

   /*---------------------
    * Return the hardware status from the card.
    */
    return pDataBuffer->Header.Status;

}/*end ni9264_ReadCalibrated()*/

/**************************************************************************************************
|* ni9264_WriteCalibrated () -- Write Calibrated Raw Data Value to 9264 DAC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Apply the hardware calibration slope and offset values for the specified DAC channel to
|*   the input raw DAC value.  Write the result to the appropriate place in the 9264 command
|*   buffer.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9264_WriteCalibrated (pSlot, Channel, Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9264 channel we wish to write.
|*      Raw             = (epicsInt32)        Raw value (not calibrated for hardware output)
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       Always returns OK
|*
\**************************************************************************************************/


epicsStatus ni9264_WriteCalibrated (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should write                  */
    epicsInt32            Raw)                  /* Uncalibrated value (raw)                       */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    epicsInt32             index;               /* Local index variable                           */
    ni9264_ConfigBuffer   *pConfigBuffer;       /* Pointer to 9264 configuration buffer           */
    ni9264_CommandBuffer  *pCommandBuffer;      /* Pointer to 9264 data buffer                    */
    iio_DblCalStruct      *pCal;                /* Pointer to calibration data for this channel   */
    epicsFloat64           CalVal;              /* DAC value, calibrated for hardware             */
    epicsInt16             DACVal;              /* Final 16-bit integer DAC value to write        */
    epicsStatus            status;              /* status to return                               */
 
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the command and configuration buffers for this card
    */
    pConfigBuffer  = (ni9264_ConfigBuffer  *)pSlot->ConfigBuffer;
    pCommandBuffer = (ni9264_CommandBuffer *)pSlot->CommandBuffer;

   /*---------------------
    * Convert the raw value to its hardware calibrated equivalent
    */
    pCal = &(pConfigBuffer->CalScaled[Channel]);
    CalVal = (Raw - pCal->Offset) / pCal->LSB;
    status = (CalVal>0x7fff || CalVal < -0x8000)? IIO_ERROR_OVERFLOW : OK ; /* return an error if the hardware limit is exceeded */
    CalVal +=(CalVal < 0.0) ? -0.5 : +0.5 ;   /* Ensure Cast will Round */
    CalVal = (CalVal>0x7fff) ? 0x7fff : ( (CalVal<-0x8000)? -0x8000 : CalVal );  /* Coerce Value to 16 bit range */
    DACVal = (epicsInt16)(CalVal);

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Write the hardware calibrated raw value for our channel to the command buffer.
    * If the channel number is even, the data is in the first (high order) 16 bits.
    * If the channel number is odd, the data is in the second (low order) 16 bits.
    */
    index = Channel >> 1;
    if (Channel & 1)
       iioPutSubField (pCommandBuffer->Value[index], DACVal, NI9264_SECOND_WORD);
    else
       iioPutSubField (pCommandBuffer->Value[index], DACVal, NI9264_FIRST_WORD);
    
    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

    return status;

}/*end ni9264_WriteCalibrated()*/

/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                                 NI 9265 Analog Output Card                                     */
/*                                                                                                */

/**************************************************************************************************
|* ni9265_report () -- Detailed Device Report for NI 9265 Analog Output Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9265 analog output card.
|*   For the NI 9265 analog output card, a "detailed report" consists of:
|*      o  The current setting (raw value, calibrated for hardware) of each channel.
|*      o  The scaled calibration values (slope and offset) fore each channel.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9265_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/


void ni9265_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32            Chan;          /* Channel index                                         */
    ni9265_ConfigBuffer  *pConfigBuffer; /* Pointer to 9265 configuration buffer                  */
    ni9265_DataBuffer    *pDataBuffer;   /* Pointer to 9265 data buffer                           */
    epicsUInt16           DACVal;        /* DAC channel raw value                                 */
    epicsUInt16           status;        /* open circuit status                                   */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pConfigBuffer = (ni9265_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * Get the address of the card's data buffer
    * Quit if the data buffer hasn't been initialized.
    */
    if (NULL == (pDataBuffer = (ni9265_DataBuffer *)pSlot->DataBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * Display the value and calibration parameters for each channel
    */
    printf ("\n         Chan   Value         Slope        Offset  Open Circuit");
    printf ("\n         ----  ------  ------------  ------------  ------------\n");

    for (Chan = 0;  Chan < NI9265_NUM_CHANNEL;  Chan++) {

       /*=====================================================================
        * Critical Section:
        * Lock Access to the Shared Memory Buffers.
        */
        iioLockBuffers();

       /*---------------------
        * Extract the data for our channel from the data buffer.
        */
        DACVal = iioGetSubField (pDataBuffer->Value[Chan], NI9265_SECOND_WORD);
        status = iioGetSubField (pDataBuffer->Value[Chan], NI9265_FIRST_WORD);

        iioUnlockBuffers();
       /*
        * End of Critical Section:
        *====================================================================*/

       /*---------------------
        * Print the channel, value, and scaled calibration values
        */
        printf ("         %4d  %6u  %12.6g  %12.6g         %s\n",
                Chan,
                DACVal,
                pConfigBuffer->CalScaled[Chan].LSB,
                pConfigBuffer->CalScaled[Chan].Offset,
                (status) ? "T" : "F"); /* Open circuit state */

    }/*end for each 9265 channel*/

    printf ("\n\n");

}/*end ni9265_report()*/

/**************************************************************************************************
|* ni9265_ReadCalibrated () -- Get Calibrated Raw Data Value from 9265 DAC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the raw value for the specified NI 9265 channel (calibrated for the desired output
|*   voltage) and use the channel-specific calibration parameters to return a raw value that is
|*   calibrated for use with the EPICS conversion routines.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9265_ReadCalibrated (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9265 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the calibrated raw value
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK    If the card has no hardware errors.
|*                                            ERROR If there was a hardware error in the 9265 card.
|*
\**************************************************************************************************/


epicsStatus ni9265_ReadCalibrated (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should read                   */
    epicsInt32           *Raw)                  /* Calibrated value (raw)                         */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    ni9265_ConfigBuffer  *pConfigBuffer;        /* Pointer to 9265 configuration buffer           */
    ni9265_DataBuffer    *pDataBuffer;          /* Pointer to 9265 data buffer                    */
    iio_DblCalStruct     *pCal;                 /* Pointer to calibration data for this channel   */
    epicsFloat64          DACVal;               /* DAC value, calibrated for hardware             */
    epicsFloat64          Round;                /* Roundup value for converting to integer        */
    epicsStatus           status;               /* error status for channel                       */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the data and calibration buffers for this card
    */
    pConfigBuffer = (ni9265_ConfigBuffer *)pSlot->ConfigBuffer;
    pDataBuffer   = (ni9265_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Extract the data for our channel from the data buffer.
    * If the channel number is even, the data is in the first (high order) 16 bits.
    * If the channel number is odd, the data is in the second (low order) 16 bits.
    */
    DACVal = iioGetSubField (pDataBuffer->Value[Channel], NI9265_SECOND_WORD);
    status = iioGetSubField (pDataBuffer->Value[Channel], NI9265_FIRST_WORD); /* Channel is open circuit */
    
    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

   /*---------------------
    * Convert the actual DAC value to its software calibrated equivalent
    */
    pCal = &(pConfigBuffer->CalScaled[Channel]);
    DACVal = DACVal * pCal->LSB + pCal->Offset;
    Round = (DACVal < 0.0) ? -0.5 : +0.5;
    *Raw = (epicsInt32)(DACVal + Round); 

   /*---------------------
    * Return the hardware status from the card.
    */
    return (status?IIO_ERROR_DISCONNECTED:pDataBuffer->Header.Status);

}/*end ni9265_ReadCalibrated()*/

/**************************************************************************************************
|* ni9265_WriteCalibrated () -- Write Calibrated Raw Data Value to 9265 DAC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Apply the hardware calibration slope and offset values for the specified DAC channel to
|*   the input raw DAC value.  Write the result to the appropriate place in the 9265 command
|*   buffer.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9265_WriteCalibrated (pSlot, Channel, Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9265 channel we wish to write.
|*      Raw             = (epicsInt32)        Raw value (not calibrated for hardware output)
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       Always returns OK
|*
\**************************************************************************************************/


epicsStatus ni9265_WriteCalibrated (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should write                  */
    epicsInt32            Raw)                  /* Uncalibrated value (raw)                       */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    ni9265_ConfigBuffer   *pConfigBuffer;       /* Pointer to 9265 configuration buffer           */
    ni9265_CommandBuffer  *pCommandBuffer;      /* Pointer to 9265 data buffer                    */
    iio_DblCalStruct      *pCal;                /* Pointer to calibration data for this channel   */
    epicsFloat64           CalVal;              /* DAC value, calibrated for hardware             */
    epicsUInt16            DACVal;              /* Final 16-bit integer DAC value to write        */
    epicsStatus            status;              /* status to return                               */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the command and configuration buffers for this card
    */
    pConfigBuffer  = (ni9265_ConfigBuffer  *)pSlot->ConfigBuffer;
    pCommandBuffer = (ni9265_CommandBuffer *)pSlot->CommandBuffer;

   /*---------------------
    * Convert the raw value to its hardware calibrated equivalent
    */
    pCal = &(pConfigBuffer->CalScaled[Channel]);
    CalVal = (Raw - pCal->Offset) / pCal->LSB;
    status = (CalVal>0xffff || CalVal < 0)? IIO_ERROR_OVERFLOW : OK ; /* return an error if the hardware limit is exceeded */
    CalVal += 0.5;                          /* Ensure Cast will Round */
    CalVal = (CalVal>0xffff) ? 0xffff : ( (CalVal<0)? 0 : CalVal );  /* Coerce Value to 16 bit range */
    DACVal = (epicsUInt16)(CalVal);

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

   /*---------------------
    * Write the hardware calibrated raw value for our channel to the command buffer.
    */
    pCommandBuffer->Value[Channel]=DACVal;
    
    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/

    return status;

}/*end ni9265_WriteCalibrated()*/

/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                                  NI 9237 Analog Input Card                                     */
/*                                                                                                */

/**************************************************************************************************
|* ni9237_report () -- Detailed Device Report for NI 9237 Analog Input Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9237 analog input card.
|*   For the NI 9237 analog input card, a "detailed report" consists of:
|*      o  The excitation voltage
|*      o  The half bridge status for each of the 4 channels.
|*      o  The calibration values for each of the 4 channels.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9237_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/



void ni9237_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32            Chan;         /* Channel index                                          */
    epicsInt32            i;            /* Local loop counter                                     */
    ni9237_ConfigBuffer  *pBuffer;      /* Pointer to 9237 configuration buffer                   */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pBuffer = (ni9237_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * Print out excitation voltage
    */
    printf ("         Excitation Voltage = ");
    switch (pBuffer->ExcitationVoltage) {
        case 0:
            printf("2.5 V\n");
            break;
        case 1:
            printf("3.3 V\n");
            break;
        case 2:
            printf("5.0 V\n");
            break;
        case 3:
            printf("10 V\n");
            break;
        case 4:
            printf ("External\n");
            break;
        default:
            printf ("Invalid\n");
    }
    

   /*---------------------
    * Display the half bridge setting for each channel
    */
    printf ("\n         Half Bridge \n         ----  --------\n");
    i=1;
    for (Chan = 0;  Chan < NI9237_NUM_CHANNEL;  Chan++) {
        if (pBuffer->HalfBridgeEnable&i)
	        printf("         Chan %d - Enabled\n",Chan);
        else
            printf("         Chan %d - Disabled\n",Chan);
        i<<=1;
    }/*end for each 9237 channel*/

   /*---------------------
    * Display the integer cal values for each channel
    */
    printf ("\n         Integer Cal Values:\n         ------------------\n");
    for (Chan = 0;  Chan < NI9237_NUM_CHANNEL;  Chan++) {
        printf ("         Chan %d - LSB %d Offset %d\n",Chan,
		pBuffer->CalInteger[Chan].LSB,pBuffer->CalInteger[Chan].Offset);
    }/*end for each channel */


    printf ("\n\n");

}/*end ni9237_report()*/

/**************************************************************************************************
|* ni9237_ReadCalibrated () -- Get Calibrated Raw Data Value from 9237 ADC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the raw value for the specified NI 9237 channel and use the card-specific calibration
|*   parameters to return a calibrated raw value.
|*
|*   The calibrated raw value is obtained as follows:
|*      
|*
|*      o The card-specific slope (LSB value) and offset are then applied based on the channel's
|*        input range:
|*
|*          Volts = Slope[chan] * XL - Offset[chan]
|*
|*      o The calibrated raw value is computed by scaling the computed voltage back to a
|*        full 16-bit value (+/- 32768), again, based on the channel's input range.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9237_ReadCalibrated (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9237 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the calibrated raw value
|*

|*-------------------------------------------------------------------------------------------------
|* IMPLICIT INPUTS:
|*      ni9237_RawScale = (epicsFloat64[])    Array of voltage-to-raw scale factors for each of the
|*                                            NI 9237's four input range values.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK    If the card has no hardware errors.
|*                                            ERROR If there was a hardware error in the 9237 card.
|*
\**************************************************************************************************/


epicsStatus ni9237_ReadCalibrated (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should read                   */
    epicsInt32           *Raw)                  /* Calibrated value (raw)                         */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    ni9237_ConfigBuffer  *pConfigBuffer;        /* Pointer to 9237 configuration buffer           */
    ni9237_DataBuffer    *pDataBuffer;          /* Pointer to 9237 data buffer                    */
    iio_DblCalStruct     *pRangeCal;            /* Pointer to range calibration data              */
    epicsFloat64          Voltage;              /* Linearized voltage value for this channel      */
    epicsInt32            x;                    /* 24 bit raw value before linearization  */
    epicsFloat64          Round;                /* Roundup value for conversion to integer        */
    epicsStatus           status=OK;

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/
		
   /*---------------------
    * First locate the data and calibration buffers for this card
    */
    pConfigBuffer = (ni9237_ConfigBuffer *)pSlot->ConfigBuffer;
    pDataBuffer   = (ni9237_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();

    x = pDataBuffer->Value[Channel];
    
    iioUnlockBuffers();
   /*
    * End of Critical Section:
    *====================================================================*/
    x|=(x & 0x0800000) ? 0xFF000000:0;  /* sign extend the 24-bit value */

   /*---------------------
    * Convert the linearized raw value to volts based on the channel's range setting.
    */
    
    pRangeCal = &(pConfigBuffer->CalDouble[Channel]);
    Voltage = x * pRangeCal->LSB - pRangeCal->Offset;
    
    Round = (Voltage < 0.0) ? -0.5 : +0.5;
    *Raw = (epicsInt32)(Voltage*335544.28 + Round); /* 16777214/50 mV/V */



   /*---------------------
    * Return the hardware status from the card.
    */
    return status;

}/*end ni9237_ReadCalibrated()*/


