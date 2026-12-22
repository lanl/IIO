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
#include <math.h>               /* Standard C Math routines and definitions                       */

#include <epicsTypes.h>         /* EPICS Architecture-independent type definitions                */

#include <lvsmIIOLib.h>         /* LabVIEW/EPICS Industrial I/O shared memory interface library   */
#include <lvsmIIOTherm.h>         /* LabVIEW/EPICS Industrial I/O shared memory interface library   */
#include <thermocouple.h>       /* Thermocouple conversion routines                               */
#include <RTD.h>               /* RTD conversion routines                               */

/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                                  NI 9217 Analog Input Card                                     */
/*                                                                                                */

/**************************************************************************************************
|* ni9217_report () -- Detailed Device Report for NI 9217 Analog Input Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9217 analog input card.
|*   For the NI 9217 analog input card, a "detailed report" consists of:
|*      o  The rate setting.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9217_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/
void ni9217_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32   channel;         /* Channel index                                                   */
    ni9217_ConfigBuffer  *pBuffer;      /* Pointer to 9217 configuration buffer                   */
    char    type[11];            /* RTD type description */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pBuffer = (ni9217_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * print out the rate in milliseconds
    */
    if ((epicsInt32)pBuffer->Rate == 0) 
         printf ("         High Resolution\n");
    else printf ("         High Speed\n");

   /*---------------------
    * Display the calibration values for each channel
    */
    printf ("\n   Chan   Type  Calibration Values:\n         ------------------\n");
    for (channel = 0;  channel < NI9217_NUM_CHANNEL;  channel++) {
        strcpy(type,"N/A       ");
        if (pSlot->MiscBuffer!=NULL) {
            switch (pSlot->MiscBuffer[channel]) {
            case UNASSIGNED_RTD:
                strcpy(type,"N/A    ");
            break;
            case TYPE_100E:
                strcpy(type," 100E  ");
            break;
            case TYPE_1000E:
                strcpy(type," 1000E ");
            break;
            case TYPE_100A:
                strcpy(type,"  100A ");
            break;
            case TYPE_1000A:
                strcpy(type," 1000A ");
            break;
            case TYPE_OHMS:
                strcpy(type,"OHMS   ");
            break;
            default:
                strcpy(type,"ERROR  ");
            }
        }
        printf ("     %i     %s: Slope = %10.6g  Intercept = %10.6g\n",
                channel,
                type,
                pBuffer->CalDouble[channel].LSB,
                pBuffer->CalDouble[channel].Offset);
    }/*end for each channel*/

    printf ("\n");

}/*end ni9217_report()*/

epicsStatus ni9217_ReadCalibrated (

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

    ni9217_ConfigBuffer  *pConfigBuffer;        /* Pointer to 9217 configuration buffer           */
    ni9217_DataBuffer    *pDataBuffer;          /* Pointer to 9217 data buffer                    */

    epicsUInt32           Value;                /* Value read from the selected channel           */
    epicsFloat64          Resistance;           /* Value read from the selected channel in Ohms   */
    epicsFloat64          Temperature;          /* Temperature read from the selected channel     */
    epicsStatus           Status=OK;            /* Module status                                  */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the data and calibration buffers for this card
    */
    pConfigBuffer = (ni9217_ConfigBuffer *)pSlot->ConfigBuffer;
    pDataBuffer   = (ni9217_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();
    
   /*---------------------
    * Extract the data for our channel from the data buffer.
    */
     
    Value=pDataBuffer->Value[Channel];

    Status=pDataBuffer->Header.Status;
        
    iioUnlockBuffers();
    
   /*
    * End of Critical Section:
    *====================================================================*/
    *Raw = Value & NI_TH_DATA_MASK;
    *Raw|=(*Raw & NI_TH_SIGN_MASK) ? 0xFF000000:0;  /* sign extend the 24-bit value */

    if (Status==0 && Value & NI_TH_OVERFLOW_MASK) Status = IIO_ERROR_OVERFLOW;
    
    Resistance= *Raw  *  pConfigBuffer->CalDouble[Channel].LSB + pConfigBuffer->CalDouble[Channel].Offset;

    if (pSlot->MiscBuffer!=NULL) {
        if (Status==OK) {
            if (TYPE_OHMS==pSlot->MiscBuffer[Channel]) Temperature=Resistance;
            else Status=RTDOhms2Temperature(&Temperature,Resistance,pSlot->MiscBuffer[Channel]); /* convert Resistance to Celsius */
            *Raw=Temperature*1000;  /* convert to milli-degrees Celsius or (milliOhms for TYPE_OHMS)*/
        }
    }
    if (Status==0 && Value & NI_TH_HIHI_MASK) Status = IIO_ERROR_HIRANGE;
    if (Status==0 && Value & NI_TH_LOLO_MASK) Status = IIO_ERROR_LORANGE;

   /*---------------------
    * Return the hardware status from the card.
    */
    return Status;

}/*end ni9217_ReadCalibrated()*/

/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                                  NI 9213 Analog Input Card                                     */
/*                                                                                                */

/**************************************************************************************************
|* ni9213_report () -- Detailed Device Report for NI 9213 Analog Input Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9213 analog input card.
|*   For the NI 9213 analog input card, a "detailed report" consists of:
|*      o  The rate setting.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9213_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/

void ni9213_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32   Chan;         /* Channel index                                                   */
    epicsUInt32   Value;        /* Thermocouple value                                              */
    char    type[4];            /* Thermocouple type description */
    ni9213_ConfigBuffer  *pBuffer;      /* Pointer to 9213 configuration buffer                   */

    epicsInt32            CJCValue;             /* Value read from the cold junction channel      */
    epicsFloat64          CJCResistance;             /* Value read from the cold junction channel */
    epicsFloat64          CJCTemperature;       /* Value read from the cold junction channel      */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pBuffer = (ni9213_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

   /*---------------------
    * print out the rate in milliseconds
    */
    if ((epicsInt32)pBuffer->Rate == 0) 
         printf ("         High Speed\n");
    else printf ("         High Resolution\n");
    

   /*---------------------
    * Get the data buffer
    * Return if card has not been configured.
    */
    ni9213_DataBuffer    *pData   = (ni9213_DataBuffer *)pSlot->DataBuffer;         

    if (NULL == pData) return;

    CJCValue=pData->Value[pSlot->NumChan];
    CJCValue|=(CJCValue & NI_TH_SIGN_MASK) ? 0xFF000000:0;  /* sign extend the 24-bit value */
    CJCResistance=log (10000.0/(2.5/(CJCValue*0.078125/8388607.0*32.0) - 1.0));  /* convert raw counts to ln(resistance) */
    CJCTemperature=1.0/(1.2873851E-3+2.3575235E-4*CJCResistance+9.4978060E-8*pow(CJCResistance,3))-273.15-1.0; /* convert to temperature, final 1 is typical offset from CJC thermistor to channel junctions for 9213*/

    printf ("CJC temperature = %g degrees C\n",CJCTemperature);

   /*---------------------
    * Display the count time and overflow state for each channel
    */
    printf ("\n         Chan   Type OverFlow   Open Circuit");
    printf ("\n         ----   ---- --------   ------------\n");

    for (Chan = 0;  Chan < NI9213_NUM_CHANNEL;  Chan++) {
        strcpy(type,"N/A");
        if (pSlot->MiscBuffer!=NULL) {
            if (pSlot->MiscBuffer[Chan]==TYPE_K_THERMOCOUPLE) strcpy(type,"K  ");
            else if (pSlot->MiscBuffer[Chan]==TYPE_J_THERMOCOUPLE) strcpy(type,"J  ");
            else if (pSlot->MiscBuffer[Chan]==TYPE_T_THERMOCOUPLE) strcpy(type,"T  ");
            else if (pSlot->MiscBuffer[Chan]>=NUM_IIO_THERMOCOUPLE_TYPES) strcpy(type,"ERR");
        }
        Value = pData->Value[Chan];
        printf ("         %4d    %s        %s         %s\n",
                Chan,                       /* Channel number */
                type,
                (Value & NI_TH_OVERFLOW_MASK) ? "T" : "F",    /* Overflow state */
                (Value & NI_TH_OPEN_MASK) ? "T" : "F");    /* Open circuit state */
    }/*end for each 9213 channel*/

    printf ("\n");

}/*end ni9213_report()*/

/**************************************************************************************************
|* ni9213_ReadCalibrated () -- Get Calibrated Raw Data Value from 9213 ADC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the raw value for the specified NI 9213 channel and use the card-specific calibration
|*   parameters to return a calibrated raw value.
|*
|*  Currently returns in units of Voltage with no Cold Junction Compensation
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9213_ReadCalibrated (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9213 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the calibrated raw value
|*
|*-------------------------------------------------------------------------------------------------
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK    If the card has no hardware errors.
|*                                            IIO_ERROR_OVERFLOW If the channel had and overflow error.
|*                                            IIO_ERROR_DISCONNECTED If the channel is open circuit.
|*                                            ERROR If there was a hardware error in the 9213 card.
|*
\**************************************************************************************************/

epicsStatus ni9213_ReadCalibrated (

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

    ni9213_ConfigBuffer  *pConfigBuffer;        /* Pointer to 9213 configuration buffer           */
    ni9213_DataBuffer    *pDataBuffer;          /* Pointer to 9213 data buffer                    */

    epicsUInt32           Value;                /* Value read from the selected channel           */
    epicsFloat64          Voltage;              /* Value read from the selected channel in voltage*/
    epicsInt32            CJCValue;             /* Value read from the cold junction channel      */
    epicsFloat64          CJCResistance;        /* Value read from the cold junction channel */
    epicsFloat64          CJCTemperature;       /* Value read from the cold junction channel      */
    epicsFloat64          CJCVoltage;           /* Cold Junction Compensation voltage             */
    epicsFloat64          Temperature;          /* Temperature read from the selected channel     */
    epicsStatus           Status=OK;               /* Module status                                  */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the data and calibration buffers for this card
    */
    pConfigBuffer = (ni9213_ConfigBuffer *)pSlot->ConfigBuffer;
    pDataBuffer   = (ni9213_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();
   /*---------------------
    * Extract the data for our channel from the data buffer.
    */
     
    Value=pDataBuffer->Value[Channel];
    CJCValue=pDataBuffer->Value[pSlot->NumChan];
    Status=pDataBuffer->Header.Status;
        
    iioUnlockBuffers();
    
   /*
    * End of Critical Section:
    *====================================================================*/
    *Raw = Value & NI_TH_DATA_MASK;
    *Raw|=(*Raw & NI_TH_SIGN_MASK) ? 0xFF000000:0;  /* sign extend the 24-bit value */
    
    if (Status==0 && Value & NI_TH_OVERFLOW_MASK) Status = IIO_ERROR_OVERFLOW;
    if (Status==0 && Value & NI_TH_OPEN_MASK) {
        Status = IIO_ERROR_DISCONNECTED;
        return Status;
    }
    
    CJCValue|=(CJCValue & NI_TH_SIGN_MASK) ? 0xFF000000:0;  /* sign extend the 24-bit value */
    CJCResistance=log (10000.0/(2.5/(CJCValue*0.078125/8388607.0*32.0) - 1.0));  /* convert raw counts to ln(resistance) */
    CJCTemperature=1.0/(1.2873851E-3+2.3575235E-4*CJCResistance+9.4978060E-8*pow(CJCResistance,3))-273.15-1.0; /* convert to temperature, final 1 is typical offset from CJC thermistor to channel junctions for 9213 */
    
    Voltage=*Raw*78.125/8388607.0; /* 78.125 mV ADC */
    if (pSlot->MiscBuffer!=NULL) {
        Status=temperature2ThermocoupleVoltage(CJCTemperature,&CJCVoltage,pSlot->MiscBuffer[Channel]);
        Voltage+=CJCVoltage;
        if (Status==OK) {
            Status=thermocoupleVoltage2Temperature(&Temperature,Voltage,pSlot->MiscBuffer[Channel]); /* convert Voltage to Celsius */
            *Raw=Temperature*1000;  /* convert to milli-degrees Celsius */
        }
    }
    if (Status==0 && Value & NI_TH_HIHI_MASK) Status = IIO_ERROR_HIRANGE;
    if (Status==0 && Value & NI_TH_LOLO_MASK) Status = IIO_ERROR_LORANGE;
   /*---------------------
    * Return the hardware status from the card.
    */
    return Status;

}/*end ni9213_ReadCalibrated()*/


/**************************************************************************************************/
/*                                   Card-Specific Routines                                       */
/*                                  NI 9211 Analog Input Card                                     */
/*                                                                                                */

/**************************************************************************************************
|* ni9211_report () -- Detailed Device Report for NI 9211 Analog Input Card
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Provide the detailed device report for an NI 9211 analog input card.
|*   For the NI 9211 analog input card, a "detailed report" consists of:
|*      o  The rate setting.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      ni9211_report (pSlot);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot   = (iio_SlotStruct *)  Address of the slot structure for this card.
|*
\**************************************************************************************************/

void ni9211_report (iio_SlotStruct *pSlot)
{
   /*---------------------
    * Local variables
    */
    epicsInt32   Chan;         /* Channel index                                                   */
    epicsUInt32   Value;        /* Thermocouple value                                              */
    char    type[4];            /* Thermocouple type description */
    ni9211_ConfigBuffer  *pBuffer;      /* Pointer to 9211 configuration buffer                   */

    epicsInt32            CJCValue;             /* Value read from the cold junction channel      */
    epicsFloat64          CJCResistance;             /* Value read from the cold junction channel */
    epicsFloat64          CJCTemperature;       /* Value read from the cold junction channel      */

   /*---------------------
    * Get the address of the card's configuration buffer
    * Quit if the configuration buffer hasn't been initialized.
    */
    if (NULL == (pBuffer = (ni9211_ConfigBuffer *)pSlot->ConfigBuffer)) {
        return;
    }/*end of the configuration buffer doesn't exist*/

 
   /*---------------------
    * Get the data buffer
    * Return if card has not been configured.
    */
    ni9211_DataBuffer    *pData   = (ni9211_DataBuffer *)pSlot->DataBuffer;         

    if (NULL == pData) return;

    CJCValue=pData->Value[pSlot->NumChan];
    CJCValue|=(CJCValue & NI_TH_SIGN_MASK) ? 0xFF000000:0;  /* sign extend the 24-bit value */
    CJCResistance=log (10000.0/(2.5/(CJCValue*0.080/8388607.0*32.0) - 1.0));  /* convert raw counts to ln(resistance) Is this correct?*/
    CJCTemperature=1.0/(1.2873851E-3+2.3575235E-4*CJCResistance+9.4978060E-8*pow(CJCResistance,3))-273.15-0.7; /* convert to temperature, final 0.7 is typical offset from CJC thermistor to channel junctions for 9211 */

    printf ("CJC temperature = %g degrees C\n",CJCTemperature);

   /*---------------------
    * Display the count time and overflow state for each channel
    */
    printf ("\n         Chan   Type");
    printf ("\n         ----   ----\n");

    for (Chan = 0;  Chan < pSlot->NumChan;  Chan++) {
        strcpy(type,"N/A");
        if (pSlot->MiscBuffer!=NULL) {
            if (pSlot->MiscBuffer[Chan]==TYPE_K_THERMOCOUPLE) strcpy(type,"K  ");
            else if (pSlot->MiscBuffer[Chan]==TYPE_J_THERMOCOUPLE) strcpy(type,"J  ");
            else if (pSlot->MiscBuffer[Chan]==TYPE_T_THERMOCOUPLE) strcpy(type,"T  ");
            else if (pSlot->MiscBuffer[Chan]>=NUM_IIO_THERMOCOUPLE_TYPES) strcpy(type,"ERR");
        }
        Value = pData->Value[Chan];
        printf ("         %4d    %s\n",
                Chan,                       /* Channel number */
                type);
    }/*end for each 9211 channel*/

    printf ("\n");

}/*end ni9211_report()*/

/**************************************************************************************************
|* ni9211_ReadCalibrated () -- Get Calibrated Raw Data Value from 9211 ADC Channel
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   Obtain the raw value for the specified NI 9211 channel and use the card-specific calibration
|*   parameters to return a calibrated raw value.
|*
|*  Currently returns in units of Voltage with no Cold Junction Compensation
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      status = ni9211_ReadCalibrated (pSlot, Channel, &Raw);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot           = (iio_SlotStruct *)  Pointer to the slot structure for this card.
|*      Channel         = (epicsInt32)        The NI 9211 channel we wish to read.
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      Raw             = (epicsInt32 *)      Address of word to receive the calibrated raw value
|*
|*-------------------------------------------------------------------------------------------------
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status          = (epicsStatus)       OK    If the card has no hardware errors.
|*                                            IIO_ERROR_OVERFLOW If the channel had and overflow error.
|*                                            IIO_ERROR_DISCONNECTED If the channel is open circuit.
|*                                            ERROR If there was a hardware error in the 9211 card.
|*
\**************************************************************************************************/

epicsStatus ni9211_ReadCalibrated (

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

    ni9211_ConfigBuffer  *pConfigBuffer;        /* Pointer to 9211 configuration buffer           */
    ni9211_DataBuffer    *pDataBuffer;          /* Pointer to 9211 data buffer                    */

    epicsUInt32           Value;                /* Value read from the selected channel           */
    epicsFloat64          Voltage;              /* Value read from the selected channel in voltage*/
    epicsInt32            CJCValue;             /* Value read from the cold junction channel      */
    epicsFloat64          CJCResistance;        /* Value read from the cold junction channel */
    epicsFloat64          CJCTemperature;       /* Value read from the cold junction channel      */
    epicsFloat64          CJCVoltage;           /* Cold Junction Compensation voltage             */
    epicsFloat64          Temperature;          /* Temperature read from the selected channel     */
    epicsStatus           Status=OK;               /* Module status                                  */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * First locate the data and calibration buffers for this card
    */
    pConfigBuffer = (ni9211_ConfigBuffer *)pSlot->ConfigBuffer;
    pDataBuffer   = (ni9211_DataBuffer *)pSlot->DataBuffer;

   /*=====================================================================
    * Critical Section:
    * Lock Access to the Shared Memory Buffers.
    */
    iioLockBuffers();
    
   /*---------------------
    * Extract the data for our channel from the data buffer.
    */
     
    Value=pDataBuffer->Value[Channel];
    CJCValue=pDataBuffer->Value[pSlot->NumChan];
    Status=pDataBuffer->Header.Status;
        
    iioUnlockBuffers();
    
   /*
    * End of Critical Section:
    *====================================================================*/
    *Raw = Value & NI_TH_DATA_MASK;
    *Raw|=(*Raw & NI_TH_SIGN_MASK) ? 0xFF000000:0;  /* sign extend the 24-bit value */
      
    CJCValue|=(CJCValue & NI_TH_SIGN_MASK) ? 0xFF000000:0;  /* sign extend the 24-bit value */
    CJCResistance=log (10000.0/(2.5/(CJCValue*0.080/8388607.0*32.0) - 1.0));  /* convert raw counts to ln(resistance)   Is this correct?*/
    CJCTemperature=1.0/(1.2873851E-3+2.3575235E-4*CJCResistance+9.4978060E-8*pow(CJCResistance,3))-273.15-0.7; /* convert to temperature, final 0.7 is typical offset from CJC thermistor to channel junctions for 9211 */
    
    Voltage=*Raw*80.0/8388607.0; /* 80 mV ADC */
    if (pSlot->MiscBuffer!=NULL) {
        Status=temperature2ThermocoupleVoltage(CJCTemperature,&CJCVoltage,pSlot->MiscBuffer[Channel]);
        Voltage+=CJCVoltage;
        if (Status==OK) {
            Status=thermocoupleVoltage2Temperature(&Temperature,Voltage,pSlot->MiscBuffer[Channel]); /* convert Voltage to Celsius */
            *Raw=Temperature*1000;  /* convert to milli-degrees Celsius */
        }
    }
    if (Status==0 && Value & NI_TH_HIHI_MASK) Status = IIO_ERROR_HIRANGE;
    if (Status==0 && Value & NI_TH_LOLO_MASK) Status = IIO_ERROR_LORANGE;
   /*---------------------
    * Return the hardware status from the card.
    */
    return Status;

}/*end ni9211_ReadCalibrated()*/

