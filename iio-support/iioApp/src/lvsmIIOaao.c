/* © 2026. Triad National Security, LLC. All rights reserved.
This program was produced under U.S. Government contract 89233218CNA000001 for
Los Alamos National Laboratory (LANL), which is operated by Triad National Security, LLC for the
U.S. Department of Energy/National Nuclear Security Administration. All rights in the program are 
reserved by Triad National Security, LLC, and the U.S. Department of Energy/National Nuclear
Security Administration. The Government is granted for itself and others acting on its behalf a 
nonexclusive, paid-up, irrevocable worldwide license in this material to reproduce, prepare. 
derivative works, distribute copies to the public, perform publicly and display publicly, and to 
permit others to do so.

(End of Notice) */
#include <lvsmIIOLib.h>         /* LabVIEW/EPICS Industrial I/O shared memory interface library   */
#include <lvsmIIOaao.h>      /* LabVIEW/EPICS Industrial I/O shared memory interface library   */
#include <stdio.h> 
#include <errlog.h> 
#include <math.h>

epicsStatus ni9262_WriteCalibrated (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should write                  */
    epicsUInt32           *Raw,                  /* Uncalibrated values (raw)                      */
    epicsInt32            length)               /* Number of elements                             */
{
   /***********************************************************************************************/
   /*   Local Variables                                                                           */
   /***********************************************************************************************/

    epicsInt32             index;               /* Local index variable                           */
    ni9262_ConfigBuffer   *pConfigBuffer;       /* Pointer to 9262 configuration buffer           */
    iio_DblCalStruct      *pCal;                /* Pointer to calibration data for this channel   */
    epicsFloat64           CalVal;              /* DAC value, calibrated for hardware             */
    epicsStatus            status;              /* status to return                               */
    epicsUInt32            values[2048];        /* waveform of calibrated values to send to output*/
 
   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the command and configuration buffers for this card
    */
    pConfigBuffer  = (ni9262_ConfigBuffer  *)pSlot->ConfigBuffer;

    if (pSlot->CardID!=9262) return (IIO_ERROR_WRONG_CARD);
    if (length>2048) return IIO_ERROR_OVERFLOW; //to many elements
    if (!(Raw[length-1]&WAVE_STOP)) return IIO_ERROR_OVERFLOW; //no stop command at end of the waveform
   /*---------------------
    * Convert the raw value to its hardware calibrated equivalent
    */
    pCal = &(pConfigBuffer->CalScaled[Channel]);
    for (index=0;index<length;index++) {
        CalVal=(Raw[index] & WAVE_DATAMASK)/ pCal->LSB - pCal->Offset;
        CalVal+=CalVal>0?0.5:-0.5; //prepare for rounding
        CalVal=CalVal>32767?32767:CalVal; //too low  TODO Add  IIO_ERROR_HIRANGE
        CalVal=CalVal<-32768?-32768:CalVal; //too high TODO Add  IIO_ERROR_LORANGE
        values[index] = (Raw[index] & ~WAVE_DATAMASK) | ((int)CalVal & WAVE_DATAMASK);
    }
    status=iioWriteWave (pSlot, values, Channel, length);
    //status=iioWriteWave (pSlot, Raw, Channel, length); //uncalibrated write
    if (status) errlogPrintf("iioWriteWave returned %u.\n",status);
    return status;

}/*end ni9264_WriteCalibrated()*/

epicsStatus   ni9262_ReadCalibrated   (

   /***********************************************************************************************/
   /*   Argument Declarations                                                                     */
   /***********************************************************************************************/

    iio_SlotStruct       *pSlot,                /* Pointer to the Slot Structure for this card    */
    epicsInt32            Channel,              /* Which channel we should read                   */
    epicsInt32           *Raw)                  /* Calibrated value (raw)                         */
{
    ni9262_DataBuffer    *pDataBuffer;          /* Pointer to 9208 data buffer                    */
   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    pDataBuffer   = (ni9262_DataBuffer *)pSlot->DataBuffer;
    iioLockBuffers();

   /*---------------------
    * Extract the data for our channel from the data buffer.
    */

    *Raw = pDataBuffer->Value[Channel];
    
    iioUnlockBuffers();

   /*---------------------
    * Return the hardware status from the card.
    */

    return pDataBuffer->Header.Status;
}

void ni9262_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32            Chan;         /* Channel index                                          */
    epicsInt32            memory;
    ni9262_ConfigBuffer  *pConfigBuffer;/* Pointer to 9205 configuration buffer                   */
    ni9262_DataBuffer    *pDataBuffer;  /* Pointer to 9205 configuration buffer                   */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pConfigBuffer = (ni9262_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

    pDataBuffer   = (ni9262_DataBuffer *)pSlot->DataBuffer;
   /*---------------------
    * If this is a triggered ADC, print out the trigger delay in microseconds
    */
    if (pDataBuffer) {
        printf ("\n         Chan Mem Elements       Slope        Offset");
        printf ("\n         ---- --- --------  ------------  ------------\n");
        for (Chan=0; Chan<NI9262_NUM_CHANNEL; Chan++) {
            memory=pDataBuffer->Value[Chan]>0x0FFFF;
            printf ("         %4d  %c    %6d   %12.6g  %12.6g\n",
                Chan,
                memory?'A':'B',
                (memory)?pDataBuffer->Value[Chan]>>16:pDataBuffer->Value[Chan],
                pConfigBuffer->CalScaled[Chan].LSB,
                pConfigBuffer->CalScaled[Chan].Offset);
         }/*end for each range*/
    }
    printf ("\n");

}/*end ni9262_report()*/
