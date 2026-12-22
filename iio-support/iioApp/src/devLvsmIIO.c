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
|* devLvsmIIO.c -- EPICS Device Support Module for the LANSCE Industrial I/O System
|*
|*==================================================================================================
|* Author:   Eric Bjorklund (LANSCE)
|* Date:     6 May 2009
|*
|*==================================================================================================
|* MODIFICATION HISTORY:
|* 06 May 2009  E.Bjorklund     Original
|* 18 May 2010  E.Bjorklund     Add support for long output records
|* 01 Feb 2011  E.Bjorklund     Handle trigger timeouts in ai records.
|* 17 Feb 2011  E.Bjorklund     Added support for mbbi and ao records
|* 25 Feb 2011  E.Bjorklund     Added support for counter modules as ai records.
|* 04 Mar 2011  E.Bjorklund     Added support for counter modules as longin records.
|* 08 Mar 2011  E.Bjorklund     Added support for configurable speed stepper motors
|* 30 Mar 2011  E.Bjorklund     Added meta-data support -- specifically for a reconfigure channel
|* 02 Jun 2011  E.Bjorklund     Added meta-data support for Card Status string input channels.
|* 26 Jun 2013  E.Bjorklund     Put all momentary bo command records on the callback list
|*
|*==================================================================================================
|* MODULE DESCRIPTION:
|*
|* This module provides EPICS device-support code for LANSCE Industrial I/O records
|* implemented on the National Instruments Compact RIO platform.  Supported record types are
|* currently:
|*   o Analog input (ai)
|*   o Analog output (ao)
|*   o Array Analog output (aao)
|*   o Binary input (bi)
|*   o Binary output (bo)
|*   o Long input (longin)
|*   o Long output (longout)
|*   o Multi-Bit binary input (mbbi)
|*   o Multi-Bit binary output (mbbo)
|*   o String input (stringin)
|*
|*==================================================================================================
|* RECORD FIELDS OF INTEREST:
|*
|* For regular hardware input/output records, the following fields should be set by database
|* configuration:
|*      DTYP    = cRIO IIO
|*      INP/OUT = C -> Card number.  Corresponds to the cRIO slot that contains the addressed
|*                     card. 
|*                S -> Desired channel on the addressed card.  This will represent either the
|*                     ADC channel, the binary bit, or the steppert motor channel.
|*                @ -> Card/Channel-Specific configuration data
|*
|* The information in the "parm" field (after the "at" sign) is used to construct the cRIO
|* configuration file and is not looked at by device support (except for the meta-data records --
|* see below).
|*
|* Note that that the INP/OUT links are defined as VME_IO in order to take advantage of the
|* Card/Signal/Parm structure.
|*
|*--------------------------------------------------------------------------------------------------
|* For Meta-Data records (such as the recconfiguration record), the above fields should be
|* set as follows:
|*      DTYP    = cRIO IIO Meta
|*      INP/OUT = C -> Card number.  Corresponds to the cRIO slot that contains the addressed
|*                     card. 
|*                S -> Not currently used
|*                @ -> <function> <configuration data>
|*
|* The following meta-data function values are supported:
|*      Configure  = Request a system reconfiguration.  Used whenever an ADC or DAC module
|*                   get hot-swapped, or whenever a configuration parameter is changed
|*                   (e.g. ADC range, stepper motor velocity, binary output type, readback, or
|*                    hold time). Both the S & C fields are ignored by the Configure function.
|*      Status     = Display the status of the card in slot "S". Text after the word "Status"
|*                   gives card-wide configuration information (card type, number, and other
|*                   universal values such as delay time for triggered ADCs, integration time
|*                   for counter modules, etc.)
|*
\**************************************************************************************************/

/**************************************************************************************************/
/*  Imported Header Files                                                                         */
/**************************************************************************************************/

#include <stdlib.h>             /* Standard C Library Routines                                    */
#include <stdio.h>              /* Standard C I/O Routines                                        */
#include <string.h>             /* Standard C String Routines                                     */

#include <alarm.h>              /* EPICS Alarm State Definitions                                  */
#include <callback.h>           /* EPICS Callback Facility                                        */
#include <dbDefs.h>             /* EPICS Data Base Definitions                                    */
#include <dbAccess.h>           /* EPICS Data Base Access Routines                                */
#include <devLib.h>             /* EPICS Device Support Message Definitions                       */
#include <devSup.h>             /* EPICS Device Support Definitions                               */
#include <drvSup.h>             /* EPICS Driver Support Definitions                               */
#include <ellLib.h>             /* EPICS Linked list support library                              */
#include <recGbl.h>             /* EPICS Global Record Routines                                   */
#include <recSup.h>             /* EPICS Record Support Definitions                               */

#include <epicsThread.h>        /* EPICS Thread support library                                   */
#include <epicsMutex.h>         /* EPICS Mutex support library                                    */

#include <dbCommon.h>           /* EPICS Common Record Fields                                     */
#include <menuScan.h>           /* EPICS SCAN field menu values                                   */

#include <aiRecord.h>           /* EPICS Analog Input (ai) Record Structure                       */
#include <aoRecord.h>           /* EPICS Analog Output (ao) Record Structure                      */
#include <aaoRecord.h>          /* EPICS Array Analog Output (ao) Record Structure                */
#include <biRecord.h>           /* EPICS Binary Input (bi) Record Structure                       */
#include <boRecord.h>           /* EPICS Binary Output (bo) Record Structure                      */
#include <longinRecord.h>       /* EPICS Long Input (longin) Record Structure                     */
#include <longoutRecord.h>      /* EPICS Long Output (longout) Record Structure                   */
#include <mbbiRecord.h>         /* EPICS Multi-Bit Binary Input (mbbi) Record Structure           */
#include <mbboRecord.h>         /* EPICS Multi-Bit Binary Output (mbbo) Record Structure          */
#include <stringinRecord.h>     /* EPICS String Input (stringin) Record Strucrure                 */
#include <epicsExport.h>        /* EPICS Export Facility                                          */

#include <lvsmIIOLib.h>         /* LANSCE Industrial I/O EPICS-LabVIEW Library Routines & Defs.   */
#include <lvsmIIOaao.h>         /* LANSCE Industrial I/O EPICS-LabVIEW Library Routines & Defs.   */

/**************************************************************************************************/
/*  Structure and Type Definitions                                                                */
/**************************************************************************************************/

/*=====================
 * Meta-Data Record Function Definitions
 */
typedef enum { /* MetaDataRecordFunc */
    MD_UNKNOWN,                        /* Unknown record function                                 */
    MD_CONFIGURE,                      /* Configuration request record                            */
    MD_STATUS                          /* Slot Status record                                      */
} MetaDataRecordFunc;

/*=====================
 * Meta-Data Record Callback Structure Definition
 */
typedef struct MetaDataCallback {
    ELLNODE              Link;         /* Link to list of all meta-data callback structures       */
    CALLBACK             Callback;     /* Callback structure for this record                      */
    dbCommon            *pRec;         /* Pointer to the record to call                           */
    MetaDataRecordFunc   RecordFunc;   /* Meta-data record function                               */
} MetaDataCallback;

/**************************************************************************************************/
/*  Prototype Declarations for Common Device Support Utility Routines                             */
/**************************************************************************************************/

LOCAL_RTN  epicsStatus      iioDevSupInit                (epicsInt32);
LOCAL_RTN  iio_SlotStruct  *iioCommonRecordInit          (dbCommon*, epicsInt32, epicsInt32,
                                                          epicsStatus*, char*);
LOCAL_RTN  void             iioDisableRecord             (dbCommon *);
LOCAL_RTN  void             iioReadbackTask              (void);
LOCAL_RTN  void             iioScheduleMetaDataCallbacks ();
LOCAL_RTN  void             iioScheduleAoCallbacks       (iio_SlotStruct*, ELLLIST*);
LOCAL_RTN  void             iioScheduleBoCallbacks       (iio_SlotStruct*, ELLLIST*);

/**************************************************************************************************/
/*  Variables and Data Structures Common to This Module                                           */
/**************************************************************************************************/

LOCAL  ELLLIST      MetaDataCallbackList;          /* Linked list of callbacks for meta-data recs.*/
LOCAL  ELLLIST      CallbackList [IIO_MAX_SLOTS+1];/* Linked list of callbacks for each card      */
LOCAL  epicsInt32   DevSupInit_1 = FALSE;          /* 1st phase of device support init is finished*/
LOCAL  epicsInt32   DevSupInit_2 = FALSE;          /* 2nd phase of device support init is finished*/

/**************************************************************************************************/
/*  Driver Support Entry Table (Provides Common Hardware Report Routine)                          */
/**************************************************************************************************/

LOCAL drvet drvLvsmIIO = {
    2,                                  /* Number of entries in the table                         */
    (DRVSUPFUN)iioChassisReport,        /* Device report routine                                  */
    (DRVSUPFUN)iioCAPIDriverInit        /* --- C API Driver Support init (no LabVIEW on RTC)      */
};

epicsExportAddress (drvet, drvLvsmIIO);


/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus aaoInitRecord (aaoRecord*);
LOCAL_RTN epicsStatus aaoWrite      (aaoRecord*);
/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Analog Output Records                                   */
/**************************************************************************************************/
struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       write_aao;          /* Device write routine                                   */    
}devAaoLvsmIIO={
    5,                                 /* 6 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)aaoInitRecord,           /* Record initialization routine                          */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)aaoWrite,                /* Hardware write routine                                 */
};

epicsExportAddress(dset,devAaoLvsmIIO); /* Export the DSET                                         */

/**************************************************************************************************/
/*  Device Private Structure for Array Analog Output Records                                      */
/**************************************************************************************************/

typedef struct iio_AaoDevPvt {
    ELLNODE          Link;             /* Link to list of all binary output records for this card */
    iio_SlotStruct  *pSlot;            /* Pointer to slot structure for this record's card        */
    epicsStatus      LastStatus;       /* Status of last readback                                 */
    CALLBACK         Callback;         /* Callback routine for asynchronous write completion      */
    ELLLIST         *CallbackList;     /* Address of the callback list for this slot              */
}iio_AaoDevPvt;


LOCAL_RTN
epicsStatus aaoInitRecord (aaoRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card               */
    epicsStatus      status;            /* Local status variable                                 */
    epicsInt32       signal;            /* Channel number */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->out.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (aaoInitRecord) OUT field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/
    signal=pRec->out.value.vmeio.signal;

   /*---------------------
    * Go through the set of common initialization checks
    */
    pSlot = iioCommonRecordInit (
            (dbCommon *)pRec,
            pRec->out.value.vmeio.card,
            signal,
            &status,
            "aaoInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is valid
    */
    if (IIO_IO_TYPE_WAVE_OUT == pSlot->ioType) {
        if (pSlot->MiscBuffer==NULL) {
            if (NULL== (pSlot->MiscBuffer=(epicsUInt32 *)calloc(1,sizeof(epicsUInt32)))) {
                status = S_dev_noMemory;
                recGblRecordError (
                status, (void *)pRec,
                    "\ndevLvsmIIO (aaoInitRecord) Can not allocate waveout type structure");
                iioDisableRecord ((dbCommon *)pRec);
                return status;
            } /* end could not allocate miscellaneous Buffer memory structure */
            
        } /* end if MiscBuffer needs to be allocated */
        pSlot->MiscBuffer[0]=pRec->out.value.vmeio.card;
        if (signal > 5) {
            status = S_db_badField;
            recGblRecordError (
                               status, (void *)pRec,
                               "\ndevLvsmIIO (aaoInitRecord) Bad Signal number");
            iioDisableRecord ((dbCommon *)pRec);
            return status;
        }
        if (pRec->ftvl != DBF_ULONG && pRec->ftvl != DBF_LONG) {
            status = S_db_badField;
            recGblRecordError (
                               status, (void *)pRec,
                               "\ndevLvsmIIO (aaoInitRecord) Bad data type");
            iioDisableRecord ((dbCommon *)pRec);
            return status;
        }
    } else {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (aaoInitRecord) Card is not a wave out Card");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card type is not valid*/

    pRec->dpvt = (void*)pSlot;

    return OK;

}/*end aaoInitRecord()*/
/**************************************************************************************************
|* aaoWrite () -- Array Analog Output Record Hardware Write
|*------------------------------------------------------------------------------------------------- 
|* 
|* Calibrate the output value and write it to the command buffer word for this DAC channel.
|* Wait for the write to complete (asynchronous completion) and if there was an errer,
|* set the status to WRITE_ALARM and the severity to INVALID_ALARM..
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS ao record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (aoRecord *)   Pointer to the analog output record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if the write succeeded (no hardware error)
|*                               ERROR if there was a hardware error.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus aaoWrite (aaoRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_AaoDevPvt      *pDevPvt;   /* Pointer to device private structure for this record          */
    iio_SlotStruct    *pSlot;     /* Pointer to the slot structure for this card                  */
    iio_BufferHeader  *pHeader;   /* Pointer to the data buffer header                            */
    epicsStatus        status;    /* Local status variable                                        */

   /*---------------------
    * Get the slot structure pointer from the device private structure
    */
    pSlot   = pRec->dpvt;

   /*---------------------
    * If PACT is TRUE, then this is an asynchronous completion. (not currently used)
    */
    if (pRec->pact) {
        pRec->pact = FALSE;
        pHeader = (iio_BufferHeader *)pSlot->DataBuffer;

       /*---------------------
        * Put the record into WRITE_ALARM if the write failed.
        */
        if (pHeader->Status) {
            recGblSetSevr (pRec, WRITE_ALARM, INVALID_ALARM);
            return ERROR;
        }/*end if write failed*/

       /*---------------------
        * Write succeeded
        */
        return OK;
    }/*end if this is an asynchronous completion*/

   /*---------------------
    * Write the desired raw value to the command buffer
    * (after being calibrated for the hardware channel)
    */
    status = ni9262_WriteCalibrated (
             pSlot,                             /* Pointer to slot structure                      */
             pRec->out.value.vmeio.signal,      /* Output channel number                          */
             pRec->bptr,                        /* Pointer to values                              */
             pRec->nord);                       /* number of elements                             */

   /*---------------------
    * If there was an out-of-range error, set the status to HW_LIMIT, but still return OK.
    */
    if ((IIO_ERROR_HIRANGE == status) || (IIO_ERROR_LORANGE == status)) {
        printf("aaoWrite: hardware limit error.\n");  //not currently used
        recGblSetSevr (pRec, HW_LIMIT_ALARM, INVALID_ALARM);
    }
   /*---------------------
    * Any other error, put the record into WRITE_ALARM and complete synchronously
    */
    else if (OK != status) {
        printf("aaoWrite: non-overflow error.\n");
        recGblSetSevr (pRec, WRITE_ALARM, INVALID_ALARM);
        return ERROR;
    }/*end if there was a write error*/

   /*---------------------
    * If there was no error (other than HW_LIMIT), schedule a callback after the write completes
    * so we can check the status.
    */
//    pRec->pact = TRUE;
    return OK;

}/*end aaoWrite()*/


/**************************************************************************************************/
/*                     Device Support for Analog Input (ai) Records                               */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus aiInitRecord (aiRecord*);
LOCAL_RTN epicsStatus aiRead       (aiRecord*);
LOCAL_RTN epicsStatus aiLinConv    (aiRecord*, epicsInt32);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Analog Input Records                                    */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       read_ai;           /* Device read routine                                     */
    DEVSUPFUN       special_linconv;   /* Special linear conversion routine                       */
}devAiLvsmIIO={
    6,                                 /* 6 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)aiInitRecord,           /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)aiRead,                 /* Hardware read routine                                   */
    (DEVSUPFUN)aiLinConv               /* Special linear conversion routine                       */
};

epicsExportAddress(dset,devAiLvsmIIO); /* Export the DSET                                         */

/**************************************************************************************************
|* aiInitRecord () -- Initialize an Analog Input Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the slot structure for this record's card and perform common record initialization
|*     checks.
|*   o Make sure the card type is either "Analog Input" or "Counter"
|*   o Allocate and initialize the device private structure for ai records. 
|*   o Compute raw range and midpoint values based on the card type.
|*   o Set the linear conversion fields (ESLO and EOFF).
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS ai record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (aiRecord *)   Pointer to the analog input record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus aiInitRecord (aiRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card               */
    epicsStatus      status;            /* Local status variable                                 */
    epicsInt32       signal;            /* Channel number */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->inp.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (aiInitRecord) INP field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/
    signal=pRec->inp.value.vmeio.signal;

   /*---------------------
    * Go through the set of common initialization checks
    */
    pSlot = iioCommonRecordInit (
            (dbCommon *)pRec,
            pRec->inp.value.vmeio.card,
            pRec->inp.value.vmeio.signal,
            &status,
            "aiInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is valid
    */
    if ((IIO_IO_TYPE_ANALOG_IN != pSlot->ioType) &&
        (IIO_IO_TYPE_COUNTER   != pSlot->ioType) &&
        (IIO_IO_TYPE_THERMOCOUPLE != pSlot->ioType)) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (aiInitRecord) Card is not an Analog Input or Counter Card or Thermocouple Card");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card type is not valid*/
    
    if (IIO_IO_TYPE_THERMOCOUPLE == pSlot->ioType) {
        if (pSlot->MiscBuffer==NULL) {
            if (NULL== (pSlot->MiscBuffer=(epicsUInt32 *)calloc(pSlot->NumChan,sizeof(epicsUInt32)))) {
                status = S_dev_noMemory;
                recGblRecordError (
                status, (void *)pRec,
                    "\ndevLvsmIIO (aiInitRecord) Can not allocate thermocouple type structure");
                iioDisableRecord ((dbCommon *)pRec);
                return status;
            } /* end could not allocate miscellaneous Buffer memory structure */
            
        } /* end if MiscBuffer needs to be allocated */
            
        if (pRec->inp.value.vmeio.parm != NULL) {
            switch (pRec->inp.value.vmeio.parm[0]) {
                case 'K':
                    pSlot->MiscBuffer[signal]=TYPE_K_THERMOCOUPLE;
                    break;
                case 'J':
                    pSlot->MiscBuffer[signal]=TYPE_J_THERMOCOUPLE;
                    break;
                case 'T':
                    pSlot->MiscBuffer[signal]=TYPE_T_THERMOCOUPLE;
                    break;
                case 'O':
                    if (!strcmp(pRec->inp.value.vmeio.parm,"Ohms")) pSlot->MiscBuffer[signal]=TYPE_OHMS;
                    else pSlot->MiscBuffer[signal]=NUM_IIO_THERMOCOUPLE_TYPES+NUM_IIO_RTD_TYPES;
                    break;
                case '1':
                    if (!strcmp(pRec->inp.value.vmeio.parm,"100E")) pSlot->MiscBuffer[signal]=TYPE_100E;
                    else if (!strcmp(pRec->inp.value.vmeio.parm,"1000E")) pSlot->MiscBuffer[signal]=TYPE_1000E;
                    else if (!strcmp(pRec->inp.value.vmeio.parm,"100A")) pSlot->MiscBuffer[signal]=TYPE_100A;
                    else if (!strcmp(pRec->inp.value.vmeio.parm,"1000A")) pSlot->MiscBuffer[signal]=TYPE_1000A;
                    else pSlot->MiscBuffer[signal]=NUM_IIO_THERMOCOUPLE_TYPES+NUM_IIO_RTD_TYPES;                    
                    break;
                default:
                        pSlot->MiscBuffer[signal]=NUM_IIO_THERMOCOUPLE_TYPES+NUM_IIO_RTD_TYPES;
            } /* end switch on thermocouple Type */
            if (pSlot->MiscBuffer[signal]==NUM_IIO_THERMOCOUPLE_TYPES+NUM_IIO_RTD_TYPES) {
                status = S_db_badField;
                recGblRecordError (
                                   status, (void *)pRec,
                                   "\ndevLvsmIIO (aiInitRecord) This thermometer type is not implemented");
                iioDisableRecord ((dbCommon *)pRec);
                return status;
           }
        } else  { /* parameter not specified */
            pSlot->MiscBuffer[signal]=TYPE_K_THERMOCOUPLE; /* default to type K */
        }
    }  /* end if thermocouple */
    
   /*---------------------
    * Set the linear conversion parameters and return
    */
    pRec->dpvt = (void*)pSlot;
    aiLinConv (pRec, TRUE);

    return OK;

}/*end aiInitRecord()*/

/**************************************************************************************************
|* aiRead () -- Analog Input Record Hardware Read
|*------------------------------------------------------------------------------------------------- 
|* 
|* Get the readback value for the addressed channel.  If there was a read error,
|* set the severity to INVALID_ALARM and the status to either TIMEOUT_ALARM, HW_LIMIT_ALARM.
|* or READ_ALARM, depending on the type of error.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS ai record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (aiRecord *)   Pointer to the analog input record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if the read succeeded (no hardware error)
|*                               ERROR  if there was an error.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus aiRead (aiRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_SlotStruct  *pSlot;     /* Pointer to slot structure                                      */
    epicsStatus      status;    /* Local status variable                                          */

   /*---------------------
    * Get the device private area, then get the latest value from the FPGA VI
    */
    pSlot = (iio_SlotStruct *)pRec->dpvt;
    status = iioReadCalibratedAnalog (
             pSlot,                             /* Pointer to slot structure                      */
             pRec->inp.value.vmeio.signal,      /* Channel number                                 */
             &pRec->rval);                      /* Calibrated raw value                           */

   /*---------------------
    * If there was a timeout error, set the status to TIMEOUT, but still convert the data
    */
    if (IIO_ERROR_TRIGGER_TIMEOUT == status)
        recGblSetSevr (pRec, TIMEOUT_ALARM, INVALID_ALARM);

   /*---------------------
    * If there was a counter overflow, set the status to HW_LIMIT, but still convert the data
    */
    else if (IIO_ERROR_OVERFLOW == status)
        recGblSetSevr (pRec, HW_LIMIT_ALARM, INVALID_ALARM);
        
   /*---------------------
    * If there analog limits were exceeeded, set the status to MAJOR, but still convert the data
    */
    else if (IIO_ERROR_HIRANGE == status)
        recGblSetSevr (pRec, HIHI_ALARM, MAJOR_ALARM);
    else if (IIO_ERROR_LORANGE == status)
        recGblSetSevr (pRec, LOLO_ALARM, MAJOR_ALARM);

   /*---------------------
    * Any other error, set the status to READ_ALARM and don't convert.
    */
    else if (OK != status) {
        recGblSetSevr (pRec, READ_ALARM, INVALID_ALARM);
        return ERROR;
    }/*end if there was a read error*/

   /*---------------------
    * Normal return
    */
    pRec->udf = FALSE;
    return OK;

}/*end aiRead()*/

/**************************************************************************************************
|* aiLinConv () -- Analog Input Record Set Linear Conversion
|*------------------------------------------------------------------------------------------------- 
|* 
|* Set the ESLO and EOFF linear conversion fields based on the values in the EGUF and EGUL fields.
|* These values are only relevant if the LINR field is set to "LINEAR".
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called twice by the EPICS ai record's special linear conversion handling
|*      routine.  The first time is before the EGUF or EGUL fields have been written.  The second
|*      time is after new values have been written to EGUF or EGUL.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (aiRecord *)   Pointer to the analog input record structure.
|*      after   = (epicsInt32)   0 (FALSE) if this call is before the linear conversion parameters
|*                                         have been changed.
|*                               1 (TRUE)  if this call is after the linear conversion parameters
|*                                         have been changed.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if the read succeeded (no hardware error)
|*                               ERROR if there was a hardware error.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus aiLinConv (aiRecord *pRec, epicsInt32 after)
{
    iio_SlotStruct  *pSlot;     /* Pointer to the slot structure for this record's card           */
    epicsFloat64     Range;     /* Dynamic range (raw counts) for this card                       */
    epicsFloat64     MidPoint;  /* Range midpoint (raw counts) for this card                      */

   /*---------------------
    * Ignore the call before EGUF and EGUL are changed
    */
    if (!after) return OK;

   /*---------------------
    * Get the card-specific range values
    */
    pSlot = (iio_SlotStruct *)pRec->dpvt;
    iioGetAnalogRange (pSlot, &Range, &MidPoint);

   /*---------------------
    * Compute ESLO and EOFF values using the card-specific range values (if we know them)
    */
    if (Range) {
        pRec->eslo = (pRec->eguf - pRec->egul) / Range;
        pRec->eoff = pRec->eguf - (pRec->eslo * MidPoint);
    }/*end if card-specific range values are known*/

   /*---------------------
    * If there are no raw conversion parameters, do a straight passthrough (no conversion).
    */
    else {
        pRec->eslo = 1.0;
        pRec->eoff = 0.0;
    }/*end if card-specific range values are not known*/

    return OK;

}/*end aiLinConv()*/

/**************************************************************************************************/
/*                     Device Support for Analog Output (ao) Records                              */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus aoInitRecord (aoRecord*);
LOCAL_RTN epicsStatus aoWrite      (aoRecord*);
LOCAL_RTN epicsStatus aoLinConv    (aoRecord*, epicsInt32);
LOCAL_RTN void        aoCallback   (CALLBACK *);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Analog Output Records                                   */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       write_ao;          /* Device write routine                                    */
    DEVSUPFUN       special_linconv;   /* Special linear conversion routine                       */
}devAoLvsmIIO={
    6,                                 /* 6 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)aoInitRecord,           /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)aoWrite,                /* Hardware write routine                                  */
    (DEVSUPFUN)aoLinConv               /* Special linear conversion routine                       */
};

epicsExportAddress(dset,devAoLvsmIIO); /* Export the DSET                                         */

/**************************************************************************************************/
/*  Device Private Structure for Analog Output Records                                            */
/**************************************************************************************************/

typedef struct iio_AoDevPvt {
    ELLNODE          Link;             /* Link to list of all binary output records for this card */
    iio_SlotStruct  *pSlot;            /* Pointer to slot structure for this record's card        */
    epicsStatus      LastStatus;       /* Status of last readback                                 */
    CALLBACK         Callback;         /* Callback routine for asynchronous write completion      */
    ELLLIST         *CallbackList;     /* Address of the callback list for this slot              */
}iio_AoDevPvt;

/**************************************************************************************************
|* aoInitRecord () -- Initialize an Analog Output Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the slot structure for this record's card and perform common record initialization
|*     checks.
|*   o Make sure the card type is "Analog Output"
|*   o Allocate and initialize the device private structure for ao records. 
|*   o Compute raw range and midpoint values based on the card type.
|*   o Set the linear conversion fields (ESLO and EOFF).
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS ao record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (aoRecord *)   Pointer to the analog output record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus aoInitRecord (aoRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    epicsInt32       Card;              /* Slot number for the DAC card                           */
    epicsInt32       Channel;           /* DAC Channel number                                     */
    iio_AoDevPvt    *pDevPvt;           /* Pointer to device private structure for this record    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card                */
    epicsStatus      status;            /* Local status variable                                  */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->out.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (aoInitRecord) INP field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/

   /*---------------------
    * Extract the card and channel numbers from the OUT link
    */
    Card    = pRec->out.value.vmeio.card;
    Channel = pRec->out.value.vmeio.signal;

   /*---------------------
    * Go through the set of common initialization checks
    */
    pSlot = iioCommonRecordInit ((dbCommon *)pRec, Card, Channel, &status, "aoInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is valid
    */
    if (IIO_IO_TYPE_ANALOG_OUT != pSlot->ioType) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (aoInitRecord) Card is not an Analog Output Card");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card is not an analog output card*/
        
   /*---------------------
    * Try to allocate the device private structure.
    * Abort if there is not enough memory.
    */
    if (NULL == (pDevPvt = (iio_AoDevPvt *)calloc(1,sizeof(iio_AoDevPvt)))) {
        status = S_dev_noMemory;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (aoInitRecord) Can not allocate device private structure");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if could not allocate device private structure*/
        
   /*---------------------
    * Initialize the Callback structure
    */
    callbackSetCallback (aoCallback,   &pDevPvt->Callback);
    callbackSetPriority (priorityHigh, &pDevPvt->Callback);
    callbackSetUser     (pRec,         &pDevPvt->Callback);

   /*---------------------
    * Finish initializing the device private structure.
    */
    pDevPvt->pSlot = pSlot;
    pDevPvt->CallbackList = &CallbackList[Card];
    pRec->dpvt = (void *)pDevPvt;

   /*---------------------
    * Get the current setting for this DAC channel
    */
    status = iioReadCalibratedAnalog (
             pSlot,                             /* Pointer to slot structure                      */
             pRec->out.value.vmeio.signal,      /* Channel number                                 */
             &pRec->rval);                      /* Calibrated raw value                           */

   /*---------------------
    * Save the readback status in the device private structure,
    * then add the callback structure to the list for this card.
    */
    pDevPvt->LastStatus = status;
    ellAdd (&CallbackList[Card], &pDevPvt->Link);

   /*---------------------
    * If there was an error in the readback value, put the record into WRITE_ALARM
    */
    if (OK != status)
        recGblSetSevr (pRec, WRITE_ALARM, INVALID_ALARM);

   /*---------------------
    * Set the linear conversion parameters
    * Return 0 so that record support will convert the initial value.
    */
    aoLinConv (pRec, TRUE);
    return 0;

}/*end aoInitRecord()*/

/**************************************************************************************************
|* aoWrite () -- Analog Output Record Hardware Write
|*------------------------------------------------------------------------------------------------- 
|* 
|* Calibrate the output value and write it to the command buffer word for this DAC channel.
|* Wait for the write to complete (asynchronous completion) and if there was an errer,
|* set the status to WRITE_ALARM and the severity to INVALID_ALARM..
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS ao record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (aoRecord *)   Pointer to the analog output record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if the write succeeded (no hardware error)
|*                               ERROR if there was a hardware error.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus aoWrite (aoRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_AoDevPvt      *pDevPvt;   /* Pointer to device private structure for this record          */
    iio_SlotStruct    *pSlot;     /* Pointer to the slot structure for this card                  */
    iio_BufferHeader  *pHeader;   /* Pointer to the data buffer header                            */
    epicsStatus        status;    /* Local status variable                                        */

   /*---------------------
    * Get the slot structure pointer from the device private structure
    */
    pDevPvt = (iio_AoDevPvt *)pRec->dpvt;
    pSlot   = pDevPvt->pSlot;

   /*---------------------
    * If PACT is TRUE, then this is an asynchronous completion.
    */
    if (pRec->pact) {
        pRec->pact = FALSE;
        pHeader = (iio_BufferHeader *)pSlot->DataBuffer;

       /*---------------------
        * Put the record into WRITE_ALARM if the write failed.
        */
        if (pHeader->Status) {
            recGblSetSevr (pRec, WRITE_ALARM, INVALID_ALARM);
            return ERROR;
        }/*end if write failed*/

       /*---------------------
        * Write succeeded
        */
        return OK;
    }/*end if this is an asynchronous completion*/

   /*---------------------
    * Write the desired raw value to the command buffer
    * (after being calibrated for the hardware channel)
    */
    status = iioWriteCalibratedAnalog (
             pSlot,                             /* Pointer to slot structure                      */
             pRec->out.value.vmeio.signal,      /* Output channel number                          */
             pRec->rval);                       /* Uncalibrated raw value                         */

   /*---------------------
    * If there was a counter overflow, set the status to HW_LIMIT, but still return OK.
    */
    if (IIO_ERROR_OVERFLOW == status)
        recGblSetSevr (pRec, HW_LIMIT_ALARM, INVALID_ALARM);
   /*---------------------
    * Any other error, put the record into WRITE_ALARM and complete synchronously
    */
    else if (OK != status) {
        recGblSetSevr (pRec, WRITE_ALARM, INVALID_ALARM);
        return ERROR;
    }/*end if there was a write error*/

   /*---------------------
    * If there was no error (other than HW_LIMIT), schedule a callback after the write completes
    * so we can check the status.
    */
    pRec->pact = TRUE;
    return OK;

}/*end aoWrite()*/

/**************************************************************************************************
|* aoLinConv () -- Analog Output Record Set Linear Conversion
|*------------------------------------------------------------------------------------------------- 
|* 
|* Set the ESLO and EOFF linear conversion fields based on the values in the EGUF and EGUL fields.
|* These values are only relevant if the LINR field is set to "LINEAR".
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called twice by the EPICS ao record's special linear conversion handling
|*      routine.  The first time is before the EGUF or EGUL fields have been written.  The second
|*      time is after new values have been written to EGUF or EGUL.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (aoRecord *)   Pointer to the analog output record structure.
|*      after   = (epicsInt32)   0 (FALSE) if this call is before the linear conversion parameters
|*                                         have been changed.
|*                               1 (TRUE)  if this call is after the linear conversion parameters
|*                                         have been changed.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if the write succeeded (no hardware error)
|*                               ERROR if there was a hardware error.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus aoLinConv (aoRecord *pRec, epicsInt32 after)
{
    iio_AoDevPvt    *pDevPvt;   /* Pointer to device private structure for this record            */
    iio_SlotStruct  *pSlot;     /* Pointer to the slot structure for this record's card           */
    epicsFloat64     Range;     /* Dynamic range (raw counts) for this card                       */
    epicsFloat64     MidPoint;  /* Range midpoint (raw counts) for this card                      */

   /*---------------------
    * Ignore the call before EGUF and EGUL are changed
    */
    if (!after) return OK;

   /*---------------------
    * Get the slot structure pointer from the device private structure
    */
    pDevPvt = (iio_AoDevPvt *)pRec->dpvt;
    pSlot   = pDevPvt->pSlot;

   /*---------------------
    * Compute ESLO and EOFF values using the card-specific range values (if we know them)
    */
    iioGetAnalogRange (pSlot, &Range, &MidPoint);
    if (Range) {
        pRec->eslo = (pRec->eguf - pRec->egul) / Range;
        pRec->eoff = pRec->eguf - (pRec->eslo * MidPoint);
    }/*end if card-specific range values are known*/

   /*---------------------
    * If there are no card-specific range paramters, do a straight passthrough (no conversion).
    */
    else {
        pRec->eslo = 1.0;
        pRec->eoff = 0.0;
    }/*end if card-specific range values are not known*/

    return OK;

}/*end aoLinConv()*/

/**************************************************************************************************
|* aoCallback () -- Callback Routine for Analog Output Records
|*------------------------------------------------------------------------------------------------- 
|*
|* All writes to an ao record use asynchronous completion to set the record status after the
|* data buffer is returned.  Asynchronous record completion is also used to automatically
|* change the record status whenever the status word in the data buffer changes (although these
|* "completions" may not neccessarily correspond to an actual write operation).  The third thing
|* that asynchronous record completion is used for is to force the re-write whenever the cRIO
|* system is reconfigured.  This allows DAC channels to be re-written with new calibration
|* values if the DAC card is replaced.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS callback task.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Callback  = (CALLBACK *)  Pointer to the callback structure for this record.
|*
\**************************************************************************************************/

LOCAL_RTN
void aoCallback (CALLBACK *Callback)
{
   /*---------------------
    * Local variables
    */
    iio_AoDevPvt      *pDevPvt;                 /* Pointer to device private structure            */
    iio_BufferHeader  *pHeader;                 /* Pointer to the data buffer header              */
    aoRecord          *pRec;                    /* Pointer to record structure                    */
    rset              *pRset;                   /* Pointer to Record Support Entry Table          */
    iio_SlotStruct    *pSlot;                   /* Pointer to slot structure                      */
    epicsStatus        status;                  /* Local status variable                          */

   /*---------------------
    * Get the addresses of all the structures we will be using in this routine
    */
    callbackGetUser (pRec, Callback);                   /* Record address                         */
    pRset   = (rset *)pRec->rset;                       /* Record Support Entry Table             */
    pDevPvt = (iio_AoDevPvt *)pRec->dpvt;               /* Device private structure               */
    pSlot   = pDevPvt->pSlot;                           /* Slot structure                         */
    pHeader = (iio_BufferHeader *)pSlot->DataBuffer;    /* Data buffer header structure           */

   /*---------------------
    * Get the module status from the readback buffer header.
    */
    iioLockBuffers();
    status = pHeader->Status;
    iioUnlockBuffers();

   /*=====================================================================
    * Critical Section:
    * Lock access to the record (and its lockset)
    */
    dbScanLock ((dbCommon *)pRec);

   /*---------------------
    * If this is an asynchronous completion (PACT = TRUE), or if the status returned
    * from the data buffer has changed, reprocess the record.
    *
    * Note that a status change is normally handled just like an asynchronous completion.
    * However, if the card has been reconfigured, we will force a new write in case the
    * the hardware calibration constants have changed.
    */
    if (pRec->pact || (status != pDevPvt->LastStatus)) {

       /*---------------------
        * Force a new write if we have just done a reconfiguration.
        * Otherwise, just do an asynchronous completion.
        */
        if (IIO_ERROR_RECONFIGURE == pDevPvt->LastStatus)
            pRec->pact = FALSE;
        else
            pRec->pact = TRUE;

       /*---------------------
        * Store the current data buffer status as the "previous status" in the
        * device-specific data structure and process the record
        */
        pDevPvt->LastStatus = status;
        (*pRset->process) (pRec);

    }/*end if we should re-process this record*/

    dbScanUnlock ((dbCommon *)pRec);
   /*
    * End of Critical Section:
    *====================================================================*/

}/*end aoCallback()*/

/**************************************************************************************************/
/*                     Device Support for Binary Input (bi) Records                               */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus biInitRecord (biRecord*);
LOCAL_RTN epicsInt32  biRead       (biRecord*);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Binary Input Records                                    */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       read_bi;           /* Device read routine                                     */
}devBiLvsmIIO={
    5,                                 /* 5 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)biInitRecord,           /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)biRead                  /* Hardware read routine                                   */
};

epicsExportAddress(dset,devBiLvsmIIO); /* Export the DSET                                         */

/**************************************************************************************************
|* biInitRecord () -- Initialize a Binary Input Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the slot structure for this record's card and perform common record initialization
|*     checks.
|*   o Make sure the card type is "Binary Input"
|*   o Set the mask for which bits this card controls.
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS bi record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (biRecord *)   Pointer to the binary input record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus biInitRecord (biRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card               */
    epicsStatus      status;            /* Local status variable                                 */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->inp.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (biInitRecord) INP field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/

   /*---------------------
    * Go through the set of common initialization checks
    */
    pSlot = iioCommonRecordInit (
            (dbCommon *)pRec,
            pRec->inp.value.vmeio.card,
            pRec->inp.value.vmeio.signal,
            &status,
            "biInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is valid
    */
    else if ((IIO_IO_TYPE_BINARY_IN != pSlot->ioType) && (IIO_IO_TYPE_BINARYIO != pSlot->ioType)) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (biInitRecord) Card is not a Binary Input Card");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card is not a binary input card*/

   /*---------------------
    * If record initialization succeeded, set the DPVT and MASK fields and return success.
    *   o If the card has 32 channels (bits) or less, the MASK field is a bit mask.
    *   o If the card has more than 32 channels (bits), the MASK field is the bit number.
    *   o The DPVT field contains the address of the slot structure.
    */
    if (pSlot->NumChan <= 32)
         pRec->mask = 1 << pRec->inp.value.vmeio.signal;
    else pRec->mask = pRec->inp.value.vmeio.signal;

    pRec->dpvt = (void *)pSlot;
    return OK;

}/*end biInitRecord()*/

/**************************************************************************************************
|* biRead () -- Binary Input Record Hardware Read
|*------------------------------------------------------------------------------------------------- 
|* 
|* Get the readback values for the bits identified by the record's MASK field.
|* If there was a hardware read error, set the status to READ_ALARM and the severity
|* to INVALID_ALARM.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS bi record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (biRecord *)   Pointer to the binary input record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if the read succeeded (no hardware error)
|*                               ERROR if there was a hardware error.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus biRead (biRecord *pRec)
{
    epicsStatus  status;        /* Local status variable                                          */

   /*---------------------
    * Read the specified bit(s) from the cRIO shared memory.
    */
    status = iioReadBinary ((iio_SlotStruct *)pRec->dpvt, pRec->mask, (epicsUInt32 *)&pRec->rval);

   /*---------------------
    * Check for hardware error
    */
    if (OK != status) {
        recGblSetSevr (pRec, READ_ALARM, INVALID_ALARM);
        return ERROR;
    }/*end if there was a read error*/

   /*---------------------
    * Normal return
    */
    pRec->udf = FALSE;
    return 0;

}/*end biRead()*/

/**************************************************************************************************/
/*                     Device Support for Binary Output (bo) Records                              */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus boInitRecord (boRecord*);
LOCAL_RTN epicsInt32  boWrite      (boRecord*);
LOCAL_RTN void        boCallback   (CALLBACK *);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Binary Output Records                                   */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       write_bo;          /* Device write routine                                    */
}devBoLvsmIIO={
    5,                                 /* 5 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)boInitRecord,           /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)boWrite                 /* Hardware write routine                                  */
};

epicsExportAddress(dset,devBoLvsmIIO); /* Export the DSET                                         */

/**************************************************************************************************/
/*  Device Private Structure for Binary Output Records                                            */
/**************************************************************************************************/

typedef struct iio_BoDevPvt {
    ELLNODE          Link;             /* Link to list of all binary output records for this card */
    iio_SlotStruct  *pSlot;            /* Pointer to slot structure for this record's card        */
    CALLBACK         Callback;         /* Callback routine to echo the related readback channel   */
    epicsUInt32      Mask;             /* Mask of which bits this record is interested in         */
    epicsUInt32      StatusMask;       /* Status mask for readback errors                         */
}iio_BoDevPvt;

/**************************************************************************************************
|* boInitRecord () -- Initialize a Binary Output Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the slot structure for this record's card and perform common record initialization
|*     checks.
|*   o Make sure the card type is "Binary Output"
|*   o Allocate and initialize the device private structure for bo records. 
|*   o Initialize the callback structure for this record and add it to the list of callbacks
|*     for this slot.
|*   o Set the mask for which bits this card controls.
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS bo record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (boRecord *)   Pointer to the binary output record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus boInitRecord (boRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    epicsInt32       Card;              /* Card (slot number) from the OUT field                  */
    epicsUInt16      CommandType;       /* Which type of command this channel implements          */
    epicsUInt32      Mask;              /* Mask to determine which bit we are interested in       */
    iio_BoDevPvt    *pDevPvt;           /* Pointer to device private structure for this record    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card                */
    epicsUInt16      ReadbackSlot;      /* Slot number of the command readback channel            */
    epicsInt32       Signal;            /* Signal (bit number) from the OUT field                 */
    epicsStatus      status;            /* Local status variable                                  */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->out.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (boInitRecord) OUT field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/

   /*---------------------
    * Go through the set of common initialization checks
    */
    Card   = pRec->out.value.vmeio.card;
    Signal = pRec->out.value.vmeio.signal;

    pSlot = iioCommonRecordInit ((dbCommon *)pRec, Card, Signal, &status, "boInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is valid
    */
    else if ((IIO_IO_TYPE_BINARY_OUT != pSlot->ioType) && (IIO_IO_TYPE_BINARYIO != pSlot->ioType)){
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (boInitRecord) Card is not a Binary Output Card");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card is not a binary output card*/

   /*---------------------
    * Try to allocate the device private structure.
    * Abort if there is not enough memory.
    */
    if (NULL == (pDevPvt = (iio_BoDevPvt *)calloc(1,sizeof(iio_BoDevPvt)))) {
        status = S_dev_noMemory;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (boInitRecord) Can not allocate device private structure");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if could not allocate device private structure*/
        
   /*---------------------
    * Initialize the Callback structure
    */
    callbackSetCallback (boCallback,  &pDevPvt->Callback);
    callbackSetPriority (priorityLow, &pDevPvt->Callback);
    callbackSetUser     (pRec,        &pDevPvt->Callback);

   /*---------------------
    * Compute the bit mask for the channel we are interested in.
    */
    Mask = 1 << Signal;
    pRec->mask = Mask;
    pDevPvt->Mask = Mask;

   /*---------------------
    * Finish initializing the device private structure.
    */
    pDevPvt->pSlot = pSlot;
    pRec->dpvt = (void *)pDevPvt;

   /*---------------------
    * If this is not a command only channel, add it to the callback list for this slot
    * and set the device private status mask to "Error".  This will cause the readback
    * processing task to initialize the record with the current readback value.
    */
    CommandType = iioGetBinCmdType (pSlot, Signal);
    ReadbackSlot = iioGetBinRbSlot (pSlot, Signal);
    if (IIO_BIN_CMD_CMD_ONLY != CommandType) {
        pDevPvt->StatusMask = Mask;
        ellAdd (&CallbackList[Card], &pDevPvt->Link);
    }/*end if this is a Momentary or Latchback command*/

   /*---------------------
    * Return success
    */
    return 0;

}/*end boInitRecord()*/

/**************************************************************************************************
|* boWrite () -- Binary Output Record Hardware Write
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|* The write routine for binary output records needs to handle two different cases:
|* 
|* The first case is a write triggered by a write to the record's VAL field.  In this case we
|* want to send the new value to the FPGA VI and mark it as being a new command so that the
|* FPGA VI will override the readback value.
|*
|* The second case is a write triggered by the callback mechanism whenever a readback value
|* or the readback status changes.  In this case we still want to send the new value back to
|* the FPGA VI to acknowledge that the record has entered the new state, but we do not want
|* to flag it as a new EPICS command.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS bo record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec  = (boRecord *)  Pointer to the binary output record structure.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus boWrite (boRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_BoDevPvt    *pDevPvt;           /* Pointer to device private structure                    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure                              */
    epicsStatus      status = OK;       /* Local status variable                                  */

   /*---------------------
    * Get the slot structure pointer from the device private structure
    */
    pDevPvt = (iio_BoDevPvt *)pRec->dpvt;
    pSlot   = pDevPvt->pSlot;

   /*---------------------
    * If the RBV field has changed, then we are processing a readback change.
    * Echo the new setpoint back to the FPGA, but do not set the "NewCommand" bit
    * in the data we send to the FPGA.
    */
    if (pRec->rbv != pRec->orbv) {

       /*---------------------
        * Make the new readback value the current command value
        */
        iioWriteBinary (pSlot, pRec->mask, pRec->rval, FALSE);

       /*---------------------
        * If there was an error in the readback value,
        * put the record in an alarm state.
        */
        if (pDevPvt->StatusMask & pRec->mask) {
            recGblSetSevr (pRec, READ_ALARM, INVALID_ALARM);
            status = ERROR;
        }/*end if readback had bad status*/

    }/*end if this is a readback call*/

   /*---------------------
    * If the RVAL field has changed, then we are processing an EPICS command.
    * Adjust the RBV field to reflect the EPICS command and set the "NewCommand"
    * bit in the data we send to the FPGA.
    */
    else {
        pRec->rbv = pRec->rval;
        iioWriteBinary (pSlot, pRec->mask, pRec->rval, TRUE);
    }/*end if this was an EPICS command*/

   /*---------------------
    * Return the status of the write
    */
    return status;

}/*end boWrite()*/

/**************************************************************************************************
|* boCallback () -- Callback Routine for Binary Output Records
|*------------------------------------------------------------------------------------------------- 
|*
|* When "Momentary" and "Latchback" binary command records are not actively holding a command,
|* they echo the state of their associated readback channel.  The FPGA VI determines the state
|* that the record should be in based on the value of the readback channel and whether a command
|* is currently active (hold timer not expired).  This information is DMA'd up to the RTC VI.
|* The RTC triggers the Readback Task which uses the callback mechanism to make the bo record.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS callback task.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Callback  = (CALLBACK *)  Pointer to the callback structure for this record.
|*
\**************************************************************************************************/

LOCAL_RTN
void boCallback (CALLBACK *Callback)
{
   /*---------------------
    * Local variables
    */
    iio_BoDevPvt    *pDevPvt;                   /* Pointer to device private structure            */
    boRecord        *pRec;                      /* Pointer to record structure                    */
    rset            *pRset;                     /* Pointer to Record Support Entry Table          */
    iio_SlotStruct  *pSlot;                     /* Pointer to slot structure                      */
    epicsStatus      status;                    /* Local status variable                          */

   /*---------------------
    * Get the addresses of all the structures we will be using in this routine
    */
    callbackGetUser (pRec, Callback);           /* Record address                                 */
    pRset   = (rset *)pRec->rset;               /* Record Support Entry Table                     */
    pDevPvt = (iio_BoDevPvt *)pRec->dpvt;       /* Device private structure                       */
    pSlot   = pDevPvt->pSlot;                   /* Slot structure                                 */

   /*=====================================================================
    * Critical Section:
    * Lock access to the record (and its lockset)
    */
    dbScanLock ((dbCommon *)pRec);

   /*---------------------
    * Get the readback value and put it in the RBV field.
    * Make ORBV different so that the write routine knows that this is a readback call.
    * Set VAL to reflect the readback value (note that record processing will set RVAL).
    */
    status = iioReadBinary (pSlot, pRec->mask, (epicsUInt32 *)&pRec->rbv);
    pRec->orbv = ~pRec->rbv;
    if (pRec->rbv)
         pRec->val = 1;
    else pRec->val = 0;

   /*---------------------
    * Set the readback error mask in the device private structure
    */
    if (OK == status)
         pDevPvt->StatusMask = 0;
    else pDevPvt->StatusMask = pDevPvt->Mask;

   /*---------------------
    * Process the record
    */
    (*pRset->process) (pRec);

    dbScanUnlock ((dbCommon *)pRec);
   /*
    * End of Critical Section:
    *====================================================================*/

}/*end boCallback()*/

/**************************************************************************************************/
/*                 Device Support for Binary Output (bo) Meta Data Records                        */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus boMetaInitRecord (boRecord*);
LOCAL_RTN epicsInt32  boMetaWrite      (boRecord*);
LOCAL_RTN void        boMetaCallback   (CALLBACK *);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Binary Output Meta-Data Records                         */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       write_bo;          /* Device write routine                                    */
}devBoMetaLvsmIIO={
    5,                                 /* 5 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)boMetaInitRecord,       /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)boMetaWrite             /* Hardware write routine                                  */
};

epicsExportAddress(dset,devBoMetaLvsmIIO); /* Export the DSET                                     */

/**************************************************************************************************/
/*  Device Private Structure for Binary Output Meta-Data Records                                  */
/**************************************************************************************************/

typedef struct iio_BoMetaDevPvt {
    MetaDataCallback   Callback;       /* Meta-data record callback structure                     */
}iio_BoMetaDevPvt;

/**************************************************************************************************
|* boMetaInitRecord () -- Initialize a Binary Output Meta-Data Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is INST_IO
|*   o Get the meta-data record function
|*   o Allocate and initialize the device private structure for meta-data bo records. 
|*   o Initialize the callback structure for this record and add it to the list of meta-data
|*     record callbacks
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS bo record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (boRecord *)   Pointer to the binary output record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus boMetaInitRecord (boRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    MetaDataCallback    *pCallback;       /* Pointer to meta data callback structure              */
    iio_BoMetaDevPvt    *pDevPvt;         /* Pointer to device private structure for this record  */
    MetaDataRecordFunc   RecordFunc;      /* Function that this record performs                   */
    epicsStatus          status;          /* Local status variable                                */

   /*---------------------
    * Make sure the link type is valid
    * (Meta-data channels use INST_IO)
    */
    if (VME_IO != pRec->out.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (boMetaInitRecord) OUT field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not INST_IO*/

   /*---------------------
    * Find out what this record is supposed to do
    */

    /* Check for configuration record */
    if (!strncmp("Configure", pRec->out.value.vmeio.parm, 9))
        RecordFunc = MD_CONFIGURE;

    /* Unrecognized record function */
    else {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (boMetaInitRecord) Unrecognized OUT field value");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if not a recognized bo record function*/

   /*---------------------
    * Try to allocate the device private structure.
    * Abort if there is not enough memory.
    */
    if (NULL == (pDevPvt = (iio_BoMetaDevPvt *)calloc(1,sizeof(iio_BoMetaDevPvt)))) {
        status = S_dev_noMemory;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (boMetaInitRecord) Can not allocate device private structure");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if could not allocate device private structure*/
        
   /*---------------------
    * Initialize the Callback structure
    */
    pCallback = (MetaDataCallback *)pDevPvt;
    pCallback->pRec = (dbCommon *)pRec;
    pCallback->RecordFunc = RecordFunc;

    callbackSetCallback (boMetaCallback,  &pCallback->Callback);
    callbackSetPriority (priorityLow,     &pCallback->Callback);
    callbackSetUser     (pRec,            &pCallback->Callback);

   /***********************************************************************************************/
   /*  Function-Specific Record Initialization                                                    */
   /***********************************************************************************************/

   /*---------------------
    * Switch on record function
    */
    switch (RecordFunc) {

       /*---------------------
        * Configuration Record:
        *   o Add this record to the meta-data callback list.
        *   o Set the old readback value (ORBV) to an impossible value so that
        *     the first callback will initialize the record's value.
        */
        case MD_CONFIGURE:
            pRec->orbv = 0xAAAAAAA;
            ellAdd (&MetaDataCallbackList, &pCallback->Link);
            break;

       /*---------------------
        * Unknown Record Function:
        *   o Ignore
        */
        default:
            break;

    }/*end function-specific initialization*/

   /***********************************************************************************************/
   /*  End of Function-Specific Record Initialization                                             */
   /***********************************************************************************************/

   /*---------------------
    * Finish record initialization and return success
    */
    pRec->dpvt = (void *)pDevPvt;
    return 0;

}/*end boMetaInitRecord()*/

/**************************************************************************************************
|* boMetaWrite () -- Binary Output Meta-Data Record Write
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|* First, determine what the function of this record is.  Then write the value to the appropriate
|* place.
|* 
|* Note that meta-data binary out records may request callbacks.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS bo record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec  = (boRecord *)  Pointer to the binary output record structure.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus boMetaWrite (boRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_BoMetaDevPvt    *pDevPvt;         /* Pointer to device private structure                  */
    MetaDataRecordFunc   RecordFunc;      /* Record's function                                    */
    epicsStatus          status = OK;     /* Local status variable                                */

   /*---------------------
    * Extract the record function from the callback structure
    */
    pDevPvt = (iio_BoMetaDevPvt *)pRec->dpvt;
    RecordFunc = pDevPvt->Callback.RecordFunc;

   /***********************************************************************************************/
   /*  Function-Specific Write Processing                                                         */
   /***********************************************************************************************/

   /*---------------------
    * Configuration Record:
    *   o Add this record to the meta-data callback list.
    *   o Set the readback value (RBV) to an impossible value so that
    *     the first callback will initialize the record's value.
    */
    if (MD_CONFIGURE == RecordFunc) {

       /*---------------------
        * If the RBV field has changed, then we are processing a readback change.
        * Otherwise, this is an EPICS command.
        */
        if (pRec->rbv == pRec->orbv) {
            pRec->rbv = pRec->rval;
            iioSetConfigure (pRec->rval);
        }/*end if this was an EPICS command*/

    }/*end if this is a configuration request record*/

   /***********************************************************************************************/
   /*  End Function-Specific Write Processing                                                     */
   /***********************************************************************************************/

   /*---------------------
    * Return the status of the write
    */
    return status;

}/*end boMetaWrite()*/

/**************************************************************************************************
|* boMetaCallback () -- Callback Routine for Binary Output Meta Data Records
|*------------------------------------------------------------------------------------------------- 
|*
|* Handle record callback processing for binary output meta-data records.
|* Callback handling is function-specific.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS callback task.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Callback  = (CALLBACK *)  Pointer to the callback structure for this record.
|*
\**************************************************************************************************/

LOCAL_RTN
void boMetaCallback (CALLBACK *Callback)
{
   /*---------------------
    * Local variables
    */
    iio_BoMetaDevPvt    *pDevPvt;                 /* Pointer to device private structure          */
    boRecord            *pRec;                    /* Pointer to record structure                  */
    rset                *pRset;                   /* Pointer to Record Support Entry Table        */
    MetaDataRecordFunc   RecordFunc;              /* Record's function                            */

   /*---------------------
    * Get the addresses of all the structures we will be using in this routine
    */
    callbackGetUser (pRec, Callback);             /* Record address                               */
    pRset      = (rset *)pRec->rset;              /* Record Support Entry Table                   */
    pDevPvt    = (iio_BoMetaDevPvt *)pRec->dpvt;  /* Device private structure                     */
    RecordFunc = pDevPvt->Callback.RecordFunc;    /* Record function                              */

   /*=====================================================================
    * Critical Section:
    * Lock access to the record (and its lockset)
    */
    dbScanLock ((dbCommon *)pRec);

   /***********************************************************************************************/
   /*  Function-Specific Callback Processing                                                      */
   /***********************************************************************************************/

    switch (RecordFunc) {

       /*---------------------
        * Configuration Record:
        *   o Get the current value of the configuration request flag  and put it in the RBV field.
        *   o Make ORBV different so that the write routine knows that this is a readback call.
        *   o Set VAL to reflect the readback value (note that record processing will set RVAL).
        */
        case MD_CONFIGURE:
            pRec->rbv = iioGetConfigure ();
            pRec->orbv = ~pRec->rbv;
            if (pRec->rbv)
                pRec->val = 1;
            else pRec->val = 0;
            break;

       /*---------------------
        * Unrecognized Function:
        *   o Ignore
        */
        default:
            break;

    }/*end function-specific processing*/

   /***********************************************************************************************/
   /*  End Function-Specific Callback Processing                                                  */
   /***********************************************************************************************/

   /*---------------------
    * Process the record
    */
    (*pRset->process) (pRec);

    dbScanUnlock ((dbCommon *)pRec);
   /*
    * End of Critical Section:
    *====================================================================*/

}/*end boMetaCallback()*/

/**************************************************************************************************/
/*                     Device Support for Long Input (longin) Records                             */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus liInitRecord (longinRecord*);
LOCAL_RTN epicsInt32  liRead       (longinRecord*);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Long Input Records                                      */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       read_li;           /* Device read routine                                     */
}devLiLvsmIIO={
    5,                                 /* 5 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)liInitRecord,           /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)liRead                  /* Hardware read routine                                   */
};

epicsExportAddress(dset,devLiLvsmIIO); /* Export the DSET                                         */

/**************************************************************************************************
|* liInitRecord () -- Initialize a Long Input Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the slot structure for this record's card and perform common record initialization
|*     checks.
|*   o Make sure the card type is compatible with long input records
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS longin record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (longinRecord *)   Pointer to the long input record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus liInitRecord (longinRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    epicsInt32       Card;              /* Card (slot number) from the OUT field                  */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card                */
    epicsInt32       Signal;            /* Signal (bit number) from the OUT field                 */
    epicsStatus      status;            /* Local status variable                                  */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->inp.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (liInitRecord) INP field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/

   /*---------------------
    * Go through the set of common initialization checks
    */
    Card   = pRec->inp.value.vmeio.card;
    Signal = pRec->inp.value.vmeio.signal;

    pSlot = iioCommonRecordInit ((dbCommon *)pRec, Card, Signal, &status, "liInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is compatible with a longin record
    * Currently, we only use longin records to implement pulse counters
    */
    if (IIO_IO_TYPE_COUNTER != pSlot->ioType) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (liInitRecord) Card is not compatible with longin records");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card is not a long input compatible card*/

   /*---------------------
    * Finish initializing the record and return sucess.
    */
    pRec->dpvt = (void *)pSlot;
    return 0;

}/*end liInitRecord()*/

/**************************************************************************************************
|* liRead () -- Long Input Record Hardware Read
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|* Read a 32 bit integer from a cRIO module's data buffer
|* 
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS longin record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec  = (longinRecord *)  Pointer to the long input record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if the read succeeded (no hardware error)
|*                               ERROR  if there was an error.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus liRead (longinRecord *pRec)
{
  epicsStatus  status;

   /*---------------------
    * Get the pointer to the slot structure
    */
    iio_SlotStruct  *pSlot = (iio_SlotStruct *)pRec->dpvt;

   /*---------------------
    * Read the new value and return OK.
    */
    status = iioReadLong (pSlot, pRec->inp.value.vmeio.signal, &pRec->val);

   /*---------------------
    * If there was a counter overflow, set the status to HW_LIMIT, but still return OK.
    */
    if (IIO_ERROR_OVERFLOW == status)
        recGblSetSevr (pRec, HW_LIMIT_ALARM, INVALID_ALARM);

   /*---------------------
    * Any other error, set the status to READ_ALARM and return ERROR
    */
    else if (OK != status) {
        recGblSetSevr (pRec, READ_ALARM, INVALID_ALARM);
        return ERROR;
    }/*end if there was a read error*/

   /*---------------------
    * Normal return
    */
    return OK;

}/*end liRead()*/

/**************************************************************************************************/
/*                    Device Support for Long Output (longout) Records                            */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus loInitRecord (longoutRecord*);
LOCAL_RTN epicsInt32  loWrite      (longoutRecord*);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Long Output Records                                     */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       write_lo;          /* Device write routine                                    */
}devLoLvsmIIO={
    5,                                 /* 5 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)loInitRecord,           /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)loWrite                 /* Hardware write routine                                  */
};

epicsExportAddress(dset,devLoLvsmIIO); /* Export the DSET                                         */

/**************************************************************************************************
|* loInitRecord () -- Initialize a Long Output Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the slot structure for this record's card and perform common record initialization
|*     checks.
|*   o Make sure the card type is compatible with long output records
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS longout record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (longoutRecord *)   Pointer to the long output record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus loInitRecord (longoutRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    epicsInt32       Card;              /* Card (slot number) from the OUT field                  */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card                */
    epicsInt32       Signal;            /* Signal (bit number) from the OUT field                 */
    epicsStatus      status;            /* Local status variable                                  */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->out.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (loInitRecord) OUT field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/

   /*---------------------
    * Go through the set of common initialization checks
    */
    Card   = pRec->out.value.vmeio.card;
    Signal = pRec->out.value.vmeio.signal;

    pSlot = iioCommonRecordInit ((dbCommon *)pRec, Card, Signal, &status, "loInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is compatible with a longout record
    * Currently, we only use longout records to implement stepper motors
    */
    if (IIO_IO_TYPE_STEPPER_MOTOR != pSlot->ioType) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (loInitRecord) Card is not compatible with longout records");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card is not a long output compatible card*/

   /*---------------------
    * Finish initializing the record and return sucess.
    */
    pRec->dpvt = (void *)pSlot;
    return 0;

}/*end loInitRecord()*/

/**************************************************************************************************
|* loWrite () -- Long Output Record Hardware Write
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|* Write a 32-bit integer to a cRIO module's command buffer
|* 
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS longout record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec  = (longoutRecord *)  Pointer to the long output record structure.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus loWrite (longoutRecord *pRec)
{
   /*---------------------
    * Get the pointer to the slot structure
    */
    iio_SlotStruct  *pSlot = (iio_SlotStruct *)pRec->dpvt;

   /*---------------------
    * Write the new value and return OK.
    */
    iioWriteLong (pSlot, pRec->out.value.vmeio.signal, pRec->val);
    return OK;

}/*end loWrite()*/

/**************************************************************************************************/
/*               Device Support for Multi-Bit Binary Input (mbbi) Records                         */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus mbbiInitRecord (mbbiRecord*);
LOCAL_RTN epicsInt32  mbbiRead       (mbbiRecord*);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Multi-Bit Binary Input Records                          */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       read_mbbi;         /* Device read routine                                     */
}devMbbiLvsmIIO={
    5,                                 /* 5 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)mbbiInitRecord,         /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)mbbiRead                /* Hardware read routine                                   */
};

epicsExportAddress(dset,devMbbiLvsmIIO); /* Export the DSET                                       */

/**************************************************************************************************
|* mbbiInitRecord () -- Initialize a Multi-Bit Binary Input Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the slot structure for this record's card and perform common record initialization
|*     checks.
|*   o Make sure the card type is "Binary Input"
|*   o Set the mask for which bits this card reads.
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS mbbi record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (mbbiRecord *)   Pointer to the multi-bit binary input record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus mbbiInitRecord (mbbiRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card               */
    epicsStatus      status;            /* Local status variable                                 */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->inp.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (mbbiInitRecord) INP field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/

   /*---------------------
    * Go through the set of common initialization checks
    */
    pSlot = iioCommonRecordInit (
            (dbCommon *)pRec,
            pRec->inp.value.vmeio.card,
            pRec->inp.value.vmeio.signal,
            &status,
            "mbbiInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is valid
    */
    else if ((IIO_IO_TYPE_BINARY_IN != pSlot->ioType) && (IIO_IO_TYPE_BINARYIO != pSlot->ioType)){
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (mbbiInitRecord) Card is not a Binary Input Card");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card is not a binary input card*/

   /*---------------------
    * If record initialization succeeded, set the SHFT, MASK, and DPVT fields and return success.
    */
    pRec->shft = pRec->inp.value.vmeio.signal;
    pRec->mask <<= pRec->shft;

    pRec->dpvt = (void *)pSlot;
    return OK;

}/*end mbbiInitRecord()*/

/**************************************************************************************************
|* mbbiRead () -- Multi-Bit Binary Input Record Hardware Read
|*------------------------------------------------------------------------------------------------- 
|* 
|* Get the readback values for the bits identified by the record's MASK field.
|* If there was a hardware read error, set the status to READ_ALARM and the severity
|* to INVALID_ALARM.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS mbbi record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (mbbiRecord *)   Pointer to the multi-bit binary input record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if the read succeeded (no hardware error)
|*                               ERROR if there was a hardware error.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus mbbiRead (mbbiRecord *pRec)
{
    epicsStatus  status;        /* Local status variable                                          */

   /*---------------------
    * Read the specified bit(s) from the cRIO shared memory.
    */
    status = iioReadBinary ((iio_SlotStruct *)pRec->dpvt, pRec->mask, (epicsUInt32 *)&pRec->rval);

   /*---------------------
    * Check for hardware error
    */
    if (OK != status) {
        recGblSetSevr (pRec, READ_ALARM, INVALID_ALARM);
        return ERROR;
    }/*end if there was a read error*/

   /*---------------------
    * Normal return
    */
    return 0;

}/*end mbbiRead()*/

#ifdef IGNORE
/**************************************************************************************************/
/*               Device Support for Multi-Bit Binary Output (mbbo) Records                        */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus mbboInitRecord (mbboRecord*);
LOCAL_RTN epicsInt32  mbboWrite      (mbboRecord*);
LOCAL_RTN void        mbboCallback   (CALLBACK *);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Multi-Bit Binary Output Records                         */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       write_mbbo;        /* Device write routine                                    */
}devMbboLvsmIIO={
    5,                                 /* 5 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)mbboInitRecord,         /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)mbboWrite               /* Hardware write routine                                  */
};

epicsExportAddress(dset,devMbboLvsmIIO); /* Export the DSET                                       */

/**************************************************************************************************/
/*  Device Private Structure for Multi-Bit Binary Output Records                                  */
/**************************************************************************************************/

typedef struct iio_MbboDevPvt {
    ELLNODE          Link;             /* Link to list of all binary output records for this card */
    iio_SlotStruct  *pSlot;            /* Pointer to slot structure for this record's card        */
    CALLBACK         Callback;         /* Callback routine to echo the related readback channel   */
    epicsUInt32      Mask;             /* Mask of which bits this record is interested in         */
    epicsUInt32      StatusMask;       /* Status mask for readback errors                         */
}iio_MbboDevPvt;

/**************************************************************************************************
|* mbboInitRecord () -- Initialize a Multi-Bit Binary Output Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the slot structure for this record's card and perform common record initialization
|*     checks.
|*   o Make sure the card type is "Binary Output"
|*   o Allocate and initialize the device private structure for mbbo records. 
|*   o Initialize the callback structure for this record and add it to the list of callbacks
|*     for this slot.
|*   o Set the mask for which bits this card controls.
|*   o Disable the record if initialization failed for any reason.
|* 
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS mbbo record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (mbboRecord *)   Pointer to the multi-bit binary output record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)  OK (0) if record initialization succeeded
|*                               Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus mbboInitRecord (mbboRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    epicsInt32       Card;              /* Card (slot number) from the OUT field                  */
    epicsUInt16      CommandType;       /* Which type of command this channel implements          */
    epicsUInt32      Mask;              /* Mask to determine which bit we are interested in       */
    iio_MbboDevPvt  *pDevPvt;           /* Pointer to device private structure for this record    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure for this card                */
    epicsUInt16      ReadbackSlot;      /* Slot number of the command readback channel            */
    epicsInt32       Signal;            /* Signal (bit number) from the OUT field                 */
    epicsStatus      status;            /* Local status variable                                  */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->out.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (mbboInitRecord) OUT field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/

   /*---------------------
    * Go through the set of common initialization checks
    */
    Card   = pRec->out.value.vmeio.card;
    Signal = pRec->out.value.vmeio.signal;

    pSlot = iioCommonRecordInit ((dbCommon *)pRec, Card, Signal, &status, "mbboInitRecord");
    if (OK != status) return status;

   /*---------------------
    * Make sure the card type is valid
    */
    else if ((IIO_IO_TYPE_BINARY_OUT != pSlot->ioType) && (IIO_IO_TYPE_BINARYIO != pSlot->ioType)){
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (mbboInitRecord) Card is not a Binary Output Card");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if card is not a binary output card*/

   /*---------------------
    * Try to allocate the device private structure.
    * Abort if there is not enough memory.
    */
    if (NULL == (pDevPvt = (iio_MbboDevPvt *)calloc(1,sizeof(iio_MbboDevPvt)))) {
        status = S_dev_noMemory;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (mbboInitRecord) Can not allocate device private structure");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if could not allocate device private structure*/
        
   /*---------------------
    * Initialize the Callback structure
    */
    callbackSetCallback (mbboCallback,  &pDevPvt->Callback);
    callbackSetPriority (priorityLow, &pDevPvt->Callback);
    callbackSetUser     (pRec,        &pDevPvt->Callback);

   /*---------------------
    * Compute the bit mask for the bits we are interested in.
    */
    pRec->shft = Signal;
    pRec->mask <<= Signal;
    pDevPvt->Mask = pRec->mask;

   /*---------------------
    * Finish initializing the device private structure.
    */
    pDevPvt->pSlot = pSlot;
    pRec->dpvt = (void *)pDevPvt;

   /*---------------------
    * If this is not a command only channel, and it has a readback channel assigned,
    * add it to the callback list for this slotand set the device private status mask
    * to "Error".  This will cause the readback processing task to initialize the record
    * with the current readback value.
    */
    CommandType = iioGetBinCmdType (pSlot, Signal);
    ReadbackSlot = iioGetBinRbSlot (pSlot, Signal);
    if ((IIO_BIN_CMD_CMD_ONLY != CommandType) && (ReadbackSlot > 0)) {
        pDevPvt->StatusMask = Mask;
        ellAdd (&CallbackList[Card], &pDevPvt->Link);
    }/*end if this is a Momentary or Latchback command*/

   /*---------------------
    * If record initialization succeeded, set the SHFT, MASK, and DPVT fields and return success.
    */
    pRec->mask <<= pRec->shft;

    pRec->dpvt = (void *)pSlot;
    return 0;

}/*end mbboInitRecord()*/

/**************************************************************************************************
|* mbboWrite () -- Multi-Bit Binary Output Record Hardware Write
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|* The write routine for multi-bit binary output records needs to handle two different cases:
|* 
|* The first case is a write triggered by a write to the record's VAL field.  In this case we
|* want to send the new value to the FPGA VI and mark it as being a new command so that the
|* FPGA VI will override the readback value.
|*
|* The second case is a write triggered by the callback mechanism whenever a readback value
|* or the readback status changes.  In this case we still want to send the new value back to
|* the FPGA VI to acknowledge that the record has entered the new state, but we do not want
|* to flag it as a new EPICS command.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS mbbo record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec  = (mbboRecord *)  Pointer to the multi-bit binary output record structure.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus mbboWrite (mbboRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_MbboDevPvt    *pDevPvt;         /* Pointer to device private structure                    */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure                              */
    epicsStatus      status = OK;       /* Local status variable                                  */

   /*---------------------
    * Get the slot structure pointer from the device private structure
    */
    pDevPvt = (iio_MbboDevPvt *)pRec->dpvt;
    pSlot   = pDevPvt->pSlot;

   /*---------------------
    * If the RBV field has changed, then we are processing a readback change.
    * Echo the new setpoint back to the FPGA, but do not set the "NewCommand" bit
    * in the data we send to the FPGA.
    */
    if (pRec->rbv != pRec->orbv) {

       /*---------------------
        * Make the new readback value the current command value
        */
        iioWriteBinary (pSlot, pRec->mask, pRec->rval, FALSE);

       /*---------------------
        * If there was an error in the readback value,
        * put the record in an alarm state.
        */
        if (pDevPvt->StatusMask & pRec->mask) {
            recGblSetSevr (pRec, READ_ALARM, INVALID_ALARM);
            status = ERROR;
        }/*end if readback had bad status*/

    }/*end if this is a readback call*/

   /*---------------------
    * If the RVAL field has changed, then we are processing an EPICS command.
    * Adjust the RBV field to reflect the EPICS command and set the "NewCommand"
    * bit in the data we send to the FPGA.
    */
    else {
        pRec->rbv = pRec->rval;
        iioWriteBinary (pSlot, pRec->mask, pRec->rval, TRUE);
    }/*end if this was an EPICS command*/

   /*---------------------
    * Return the status of the write
    */
    return status;

}/*end mbboWrite()*/

/**************************************************************************************************
|* mbboCallback () -- Callback Routine for Multi-Bit Binary Output Records
|*------------------------------------------------------------------------------------------------- 
|*
|* When "Momentary" and "Latchback" binary command records are not actively holding a command,
|* they echo the state of their associated readback channel.  The FPGA VI determines the state
|* that the record should be in based on the value of the readback channel and whether a command
|* is currently active (hold timer not expired).  This information is DMA'd up to the RTC VI.
|* The RTC triggers the Readback Task which uses the callback mechanism to make the mbbo record.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS callback task.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      Callback  = (CALLBACK *)  Pointer to the callback structure for this record.
|*
\**************************************************************************************************/

LOCAL_RTN
void mbboCallback (CALLBACK *Callback)
{
   /*---------------------
    * Local variables
    */
    iio_MbboDevPvt  *pDevPvt;                   /* Pointer to device private structure            */
    mbboRecord      *pRec;                      /* Pointer to record structure                    */
    rset            *pRset;                     /* Pointer to Record Support Entry Table          */
    iio_SlotStruct  *pSlot;                     /* Pointer to slot structure                      */
    epicsStatus      status;                    /* Local status variable                          */

   /*---------------------
    * Get the addresses of all the structures we will be using in this routine
    */
    callbackGetUser (pRec, Callback);           /* Record address                                 */
    pRset   = (rset *)pRec->rset;               /* Record Support Entry Table                     */
    pDevPvt = (iio_MbboDevPvt *)pRec->dpvt;     /* Device private structure                       */
    pSlot   = pDevPvt->pSlot;                   /* Slot structure                                 */

   /*=====================================================================
    * Critical Section:
    * Lock access to the record (and its lockset)
    */
    dbScanLock ((dbCommon *)pRec);

   /*---------------------
    * Get the readback value and put it in the RBV field.
    * Make ORBV different so that the write routine knows that this is a readback call.
    * Set VAL to reflect the readback value (note that record processing will set RVAL).
    */
    status = iioReadBinary (pSlot, pRec->mask, (epicsUInt32 *)&pRec->rbv);
    pRec->orbv = ~pRec->rbv;
    if (pRec->rbv)
         pRec->val = 1;
    else pRec->val = 0;

   /*---------------------
    * Set the readback error mask in the device private structure
    */
    if (OK == status)
         pDevPvt->StatusMask = 0;
    else pDevPvt->StatusMask = pDevPvt->Mask;

   /*---------------------
    * Process the record
    */
    (*pRset->process) (pRec);

    dbScanUnlock ((dbCommon *)pRec);
   /*
    * End of Critical Section:
    *====================================================================*/

}/*end mbboCallback()*/
#endif

/**************************************************************************************************/
/*               Device Support for String Input (stringin) Meta Data Records                     */
/*                                                                                                */

/**************************************************************************************************/
/*  Local Device Support Routine Declarations                                                     */
/**************************************************************************************************/

LOCAL_RTN epicsStatus stringinMetaInitRecord (stringinRecord*);
LOCAL_RTN epicsInt32  stringinMetaRead       (stringinRecord*);

/**************************************************************************************************/
/*  Device Support Entry Table (DSET) for Binary Output Meta-Data Records                         */
/**************************************************************************************************/

struct {
    long            number;            /* Number of entries                                       */
    DEVSUPFUN       report;            /* Device support report routine                           */
    DEVSUPFUN       init;              /* Device support init routine                             */
    DEVSUPFUN       init_record;       /* Record initialization routine                           */
    DEVSUPFUN       get_ioint_info;    /* Retrieve I/O event structure                            */
    DEVSUPFUN       read_stringin;     /* Device read routine                                     */
}devStringinMetaLvsmIIO={
    5,                                 /* 5 entries                                               */
    NULL,                              /* --- No report routine                                   */
    (DEVSUPFUN)iioDevSupInit,          /* Device support initialization routine                   */
    (DEVSUPFUN)stringinMetaInitRecord, /* Record initialization routine                           */
    NULL,                              /* --- No I/O event support                                */
    (DEVSUPFUN)stringinMetaRead        /* Hardware read routine                                   */
};

epicsExportAddress(dset,devStringinMetaLvsmIIO); /* Export the DSET */

/**************************************************************************************************/
/*  Device Private Structure for String Input Meta-Data Records                                   */
/**************************************************************************************************/

typedef struct iio_StringinMetaDevPvt {
    MetaDataRecordFunc   RecordFunc;      /* Function that this record performs                   */
    iio_SlotStruct      *pSlot;           /* Pointer to slot structure                            */
}iio_StringinMetaDevPvt;

/**************************************************************************************************
|* stringinMetaInitRecord () -- Initialize a String Input Meta-Data Record
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|*   o Make sure the link type is VME_IO
|*   o Get the meta-data record function
|*   o Disable the record if initialization failed for any reason.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS stringin record initialization routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec    = (stringinRecord *)   Pointer to the binary output record structure.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      status  = (epicsStatus)        OK (0) if record initialization succeeded
|*                                     Failure code if record initialization did not succeed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus stringinMetaInitRecord (stringinRecord *pRec)
{
   /*---------------------
    * Local Variables
    */
    epicsInt32               configIndex; /* Index to start of configuration information          */
    iio_StringinMetaDevPvt  *pDevPvt;     /* Pointer to device private structure for this record  */
    iio_SlotStruct          *pSlot;       /* Pointer to slot structure                            */
    MetaDataRecordFunc       RecordFunc;  /* Function that this record performs                   */
    epicsStatus              status;      /* Local status variable                                */

   /*---------------------
    * Make sure the link type is valid
    * (use VME_IO because of the Card/Signal structure)
    */
    if (VME_IO != pRec->inp.type) {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (stringinMetaInitRecord) INP field type must be VME_IO");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if record type is not VME_IO*/

   /*---------------------
    * Find out what this record is supposed to do
    */

    /* Check for card status record */
    if (!strncmp("Status", pRec->inp.value.vmeio.parm, 6))
        RecordFunc = MD_STATUS;

    /* Unrecognized record function */
    else {
        status = S_db_badField;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (stringinMetaInitRecord) Unrecognized INP field value");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if not a recognized stringin record function*/

   /*---------------------
    * Try to allocate the device private structure.
    * Abort if there is not enough memory.
    */
    if (NULL == (pDevPvt = (iio_StringinMetaDevPvt *)calloc(1,sizeof(iio_StringinMetaDevPvt)))) {
        status = S_dev_noMemory;
        recGblRecordError (
            status, (void *)pRec,
            "\ndevLvsmIIO (stringinMetaInitRecord) Can not allocate device private structure");
        iioDisableRecord ((dbCommon *)pRec);
        return status;
    }/*end if could not allocate device private structure*/
        
   /*---------------------
    * Store the function code in the device private structure
    */
    pDevPvt->RecordFunc = RecordFunc;

   /***********************************************************************************************/
   /*  Function-Specific Record Initialization                                                    */
   /***********************************************************************************************/

   /*---------------------
    * Switch on record function
    */
    switch (RecordFunc) {

       /*---------------------
        * Card Status Record:
        *   o Make sure the card number is valid
        *   o Store the address of the slot structure in the DPVT field
        */
        case MD_STATUS:

           /*---------------------
            * Make sure the card number is valid
            */
            if (NULL == (pSlot = iioGetSlotStruct (pRec->inp.value.vmeio.card))) {
                status = S_db_badField;
                recGblRecordError (
                    status, (void *)pRec,
                    "\ndevLvsmIIO (stringinMetaInitRecord) Card number is out of range (1-8)");
                iioDisableRecord ((dbCommon *)pRec);
                return status;
            }/*end if slot not in range*/

           /*---------------------
            * If there is no configuration information for this card, set its status
            * to "Not Used", change the SCAN field to "Passive", and put the record
            * in a MINOR alarm state.
            */
            configIndex = strspn(&(pRec->inp.value.vmeio.parm[6]), " \t");
            if (!pRec->inp.value.vmeio.parm[configIndex+6]) {
                strcpy ((char *)&(pRec->val), "Not Used");
                pRec->udf = 0;
                pRec->stat = STATE_ALARM;
                pRec->sevr = MINOR_ALARM;
                pRec->scan = menuScanPassive;
            }/*end if this slot is not used*/

           /*---------------------
            * Save the address of the slot structure in the device private structure
            */
            pDevPvt->pSlot = pSlot;
            break;

       /*---------------------
        * Unknown Record Function:
        *   o Ignore
        */
        default:
            break;

    }/*end function-specific initialization*/

   /***********************************************************************************************/
   /*  End of Function-Specific Record Initialization                                             */
   /***********************************************************************************************/

   /*---------------------
    * Finish record initialization
    */
    pRec->dpvt = (void *)pDevPvt;
    return 0;

}/*end stringinMetaInitRecord()*/

/**************************************************************************************************
|* stringinMetaRead () -- Binary Output Meta-Data Record Write
|*------------------------------------------------------------------------------------------------- 
|* FUNCTION:
|* First, determine what the function of this record is.  Then obtain the value from the appropriate
|* place.
|* 
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS stringin record processing routine.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec  = (stringinRecord *)  Pointer to the string input record structure.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus stringinMetaRead (stringinRecord *pRec)
{
   /*---------------------
    * Local variables
    */
    iio_BufferHeader         *pHeader;          /* Pointer to data buffer header                  */
    iio_StringinMetaDevPvt   *pDevPvt;          /* Pointer to device private structure            */
    iio_SlotStruct           *pSlot;            /* Pointer to slot structure                      */
    MetaDataRecordFunc        RecordFunc;       /* Record's function                              */
    epicsStatus               Status;           /* Slot status variable                           */

   /*---------------------
    * Extract the record function from the device private structure
    */
    pDevPvt = (iio_StringinMetaDevPvt *)pRec->dpvt;
    RecordFunc = pDevPvt->RecordFunc;

   /***********************************************************************************************/
   /*  Function-Specific Read Processing                                                          */
   /***********************************************************************************************/

   /*---------------------
    * Card Status Record:
    *   o Extract the card status from the slot structure.
    *   o Convert the status value to text and store it in the VAL field.
    *   o Set an alarm state if the card status is not OK or "Reconfigured"
    */
    if (MD_STATUS == RecordFunc) {

       /*---------------------
        * Extract the slot configuration status.
        * If the configuration status is OK, use the status
        * from the data buffer instead.
        */
        pSlot = pDevPvt->pSlot;
        Status = pSlot->SlotStatus;
        if ((OK == Status) && (NULL != (pHeader = (iio_BufferHeader *)pSlot->DataBuffer))) {
            Status = pHeader->Status;
        }/*end if we should use the data buffer status*/

       /*---------------------
        * Write the status text to the VAL field
        */
        iioGetErrorString (Status, (char *)&(pRec->val));

       /*---------------------
        * Put the record in alarm state if the card status is anything except
        * OK or "Reconfigured"
        */
        if ((0 != Status) && (IIO_ERROR_RECONFIGURE != Status))
            recGblSetSevr (pRec, STATE_ALARM, MAJOR_ALARM);

    }/*end if this is a card status record*/

   /***********************************************************************************************/
   /*  End Function-Specific Read Processing                                                      */
   /***********************************************************************************************/

    return 0;

}/*end stringinMetaRead()*/

/**************************************************************************************************/
/*                  Device Support Utility Routines Common to All Record Types                    */
/*                                                                                                */


/**************************************************************************************************
|* iioDevSupInit () -- Initialize LCS Industrial I/O Device Support
|*------------------------------------------------------------------------------------------------- 
|*
|* This routine is called twice per record type by the EPICS initialization code.
|* It is called the first time before record initialization and the second time after record
|* initialization.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   o Before record initialization:
|*     - Initialize the per-slot lists of record callback structures.
|*
|*   o After record initialization:
|*     - Start the task that will schedule record callbacks when the RTC VI has new data.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      This routine is called by the EPICS initialization code (iocInit) for all record types
|*      that include it in their DSET tables.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      after          = (epicsInt32)  0 if this is the call before record initiaization.
|*                                     1 if this is the call after record initialization.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*     Always returns success (OK)
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT OUTPUTS:
|*      DevSupInit_1   = (epicsInt32)   Set to TRUE to indicate whent the first phase of device
|*                                      support initiailiztion (before record init) is completed.
|*      DevSupInit_2   = (epicsInt32)   Set to TRUE to indicate whent the second phase of device
|*                                      support initiailiztion (before record init) is completed.
|*
\**************************************************************************************************/

LOCAL_RTN
epicsStatus iioDevSupInit (epicsInt32 after)
{
   /*---------------------
    * Local variables
    */
    epicsInt32      Slot;               /* Slot index                                             */
    epicsThreadId   Thread;             /* Thread ID for the readback task                        */

    /**********************************************************************************************/
    /*  Phase I -- Before Record Initialization                                                   */
    /**********************************************************************************************/

    if (!after) {

       /*---------------------
        * Quit if we've already done Phase I
        */
        if (DevSupInit_1) return OK;

       /*---------------------
        *Initialize the callback linked lists for each slot
        */
        for (Slot = 0;  Slot <= IIO_MAX_SLOTS;  Slot++)
            ellInit (&CallbackList[Slot]);

       /*---------------------
        * Signal Phase I complete
        */
        DevSupInit_1 = TRUE;

    }/*end phase 1 of device support initialization*/

    /**********************************************************************************************/
    /*  Phase II -- After Record Initialization                                                   */
    /**********************************************************************************************/

    else {

       /*---------------------
        * Quit if we've already done Phase II
        */
        if (DevSupInit_2) return OK;

       /*---------------------
        * Create the task that will schedule record callback routines based
        * on readback data.
        */
        Thread = epicsThreadCreate (
            "iioCallback",                                      /* Name of task                   */
            epicsThreadPriorityHigh,                            /* Run at high priority           */
            epicsThreadGetStackSize(epicsThreadStackSmall),     /* Don't need much stack          */
            (EPICSTHREADFUNC)iioReadbackTask,                   /* Start the readback task        */
            NULL);                                              /* No paramters                   */

        if (NULL == Thread)
            printf ("**** Could not start the readback task !!! ****\n");

       /*---------------------
        * Signal Phase II complete
        */
        DevSupInit_2 = TRUE;

    }/*end phase 2 of device support initialization*/

    return OK;

}/*end iioDevSupInit()*/

/**************************************************************************************************
|* iioCommonRecordInit () -- Common Record Initialization
|*------------------------------------------------------------------------------------------------- 
|*
|* Perform record initialization tasks common to all record types
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION:
|*   o Get the address of the slot structure for this record and verify that it is valid.
|*   o Get the module ID for the card in the addressed slot and make sure the slot structure
|*     has been configured.
|*   o Make sure the addressed signal is valid for the type of card in the addressed slot.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      pSlotStruct = iioCommonRecordInit (pRec, Slot, Signal, &InitStatus, CallerName);
|*      that include it in their DSET tables.
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec         = (dbCommon *)       Pointer to the common portion of the record we are
|*                                        initializing.
|*      Slot         = (epicsInt32)       Addressed slot number (from the INP/OUT link struct)
|*      Signal       = (epicsInt32)       Addressed signal number (from the INP/OUT link struct)
|*      CallerName   = (char *)           Pointer to string containing the name of the routine
|*                                        that called us (for error reporting purposes).
|*
|*-------------------------------------------------------------------------------------------------
|* OUTPUT PARAMETERS:
|*      InitStatus   = (epicsStatus *)    Variable to receive the status code indicating whether
|*                                        the initialization failed and why.
|*
|*-------------------------------------------------------------------------------------------------
|* FUNCTION RETURN:
|*      pSlotStruct  = (iio_SlotStruct *) Pointer to the slot structure for the addressed slot
|*                                        NULL if slot number was not valid.
|*
\**************************************************************************************************/

LOCAL_RTN
iio_SlotStruct *iioCommonRecordInit (

   /*---------------------
    * Argument Declarations
    */
    dbCommon        *pRec,              /* Pointer to record structure                            */
    epicsInt32       Slot,              /* cRIO Slot number of the card we will be addressing     */
    epicsInt32       Signal,            /* Signal number of the device we will be addressing      */
    epicsStatus     *InitStatus,        /* Returned status code from the initialization           */
    char            *CallerName)        /* Name of the routine that called us                     */
{
   /*---------------------
    * Local Variables
    */
    char             ErrorString [256]; /* Buffer for error message formatting                    */
    iio_SlotStruct  *pSlot;             /* Address of the slot structure                          */
    epicsStatus      status = OK;       /* Local status code                                      */

   /***********************************************************************************************/
   /*   Code                                                                                      */
   /***********************************************************************************************/

   /*---------------------
    * Make sure the card number is valid
    */
    if (NULL == (pSlot = iioGetSlotStruct (Slot))) {
        status = S_db_badField;
        sprintf (ErrorString, "\ndevLvsmIIO (%s) Card Number (%d) Out of Range", CallerName, Slot);
        recGblRecordError (status, (void *)pRec, ErrorString);
    }/*end if card number was out of range*/

   /*---------------------
    * Make sure a card has been configured for the specified slot
    */
    else if (0 == pSlot->CardID) {
        status = S_db_badField;
        sprintf (ErrorString, "\ndevLvsmIIO (%s) No Card Configured for Slot %d", CallerName, Slot);
        recGblRecordError (status, (void *)pRec, ErrorString);
    }/*end if no card configured for this slot*/

   /*---------------------
    * Make sure the signal number is valid
    */
    else if ((Signal < 0) || (Signal >= pSlot->NumChan)) {
        status = S_db_badField;
        sprintf (ErrorString,"\ndevLvsmIIO (%s) Signal Number (%d) Out of Range",CallerName,Signal);
        recGblRecordError (status, (void *)pRec, ErrorString);
    }/*end if signal number was out of range*/

   /*---------------------
    * Disable the record if initialization failed
    */
    if (OK != status) {
        iioDisableRecord (pRec);
        pSlot = NULL;
    }/*end if record initialization failed*/

    *InitStatus = status;
    return pSlot;

}/*end iioCommonRecordInit()*/

/**************************************************************************************************
|* iioDisableRecord () -- Disable Record Processing
|*-------------------------------------------------------------------------------------------------
|*
|* This record has been deemed unsuitable for processing in a civilized and stable IOC environment.
|* Disable its processing by every means at our disposal.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioDisableRecord (pRec);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pRec = (dbCommon *)  Pointer to the benighted record structure
|*
\**************************************************************************************************/

LOCAL_RTN
void iioDisableRecord (dbCommon *pRec)
{
   /*---------------------
    * Disable the record
    */
    pRec->disa = TRUE;                  /* Disable the record by setting DISA = DISV              */
    pRec->disv = TRUE;

    pRec->disp = TRUE;                  /* Also disable putFields to this record                  */
    pRec->pact = TRUE;                  /* Also set PACT true.                                    */

   /*---------------------
    * Set status and severity codes to indicate record is disabled.
    */
    pRec->stat = DISABLE_ALARM;         /* Set the record status to DISABLE                       */
    pRec->sevr = INVALID_ALARM;         /* Set severity to INVALID                                */
    pRec->diss = INVALID_ALARM;         /* Also set DISS for completeness                         */

}/*end iioDisableRecord ()*/

/**************************************************************************************************
|* iioReadbackTask () -- Task to Schedule Callback Requests
|*-------------------------------------------------------------------------------------------------
|*
|* This task is started by the device support initialization routine (iioDevSupInit) after all
|* the records have been initialized.  It waits until new readback data is available from the
|* RTC VI, and then checks for record callbacks that need to be scheduled in response to the
|* new data.
|*
\**************************************************************************************************/

LOCAL_RTN
void iioReadbackTask (void)
{
   /*---------------------
    * Local variables
    */
    ELLLIST         *pList;             /* Pointer to callback structure list                     */
    iio_SlotStruct  *pSlot;             /* Pointer to slot structure                              */
    epicsInt32       Slot;              /* Index to current slot                                  */

   /*---------------------
    * Loop forever, responding to readback data signals from the LabVIEW Library
    */
    for (;;) {

       /*---------------------
        * Wait for LabVIEW to signal that new data is ready
        * (approximately every 100 msec)
        */
        iioWaitDataReady();

       /*---------------------
        * First process any meta-data records
        * Note that meta-data records do not require
        * that the shared memory buffers be locked.
        */
        if (ellCount(&MetaDataCallbackList))
            iioScheduleMetaDataCallbacks ();
            
       /*=====================================================================
        * Critical Section:
        * Lock Access to the Shared Memory Buffers.
        */
        iioLockBuffers();

       /*---------------------
        * Loop to check each slot for registered callbacks.
        */
        for (Slot = 0;  Slot <= IIO_MAX_SLOTS;  Slot++) {
            pList = &CallbackList[Slot];

           /*---------------------
            * If this slot has callbacks registered,
            * process them according to the card's IO type
            */
            if (ellCount(pList)) {

               /*---------------------
                * Make sure a card is configured for this slot,
                * then switch on I/O type
                */
                if (NULL != (pSlot = iioGetSlotStruct (Slot))) {
                    switch (pSlot->ioType) {

                       /*---------------------
                        * Analog Output Card.
                        */
                        case IIO_IO_TYPE_ANALOG_OUT:
                            iioScheduleAoCallbacks (pSlot, pList);
                            break;

                       /*---------------------
                        * Binary Output Card.
                        */
                        case IIO_IO_TYPE_BINARY_OUT:
                        case IIO_IO_TYPE_BINARYIO:
                            iioScheduleBoCallbacks (pSlot, pList);
                            break;

                       /*---------------------
                        * Unrecognized Card Type -- do nothing
                        */
                        default:
                            break;

                    }/*end switch on card type*/
                }/*end if slot is configured*/

            }/*end if there are callbacks enabled for this slot*/
        }/*end for each slot*/

        iioUnlockBuffers();
       /*
        * End of Critical Section:
        *====================================================================*/

    }/*end forever loop*/

}/*end iioReadbackTask()*/

/**************************************************************************************************
|* iioScheduleMetaDataCallbacks () -- Schedule Callbacks for Meta-Data Records
|*------------------------------------------------------------------------------------------------- 
|*
|* This routine is called by the Readback Task (iioReadbackTask) when it determines that
|* one or more meta-data record have registered callback requests.
|*
|* Whether to invoke the callback or not is determined on a case-by-case basis based on the
|* record's function.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioScheduleMetaDataCallbacks ();
|*
|*-------------------------------------------------------------------------------------------------
|* IMPLICIT INPUTS:
|*      MetaDataCallbackList  = (ELLLIST)  List head of all meta-data records with callbacks
|*
\**************************************************************************************************/

LOCAL_RTN
void iioScheduleMetaDataCallbacks ()
{
   /*---------------------
    * Local variables
    */
    MetaDataCallback  *pCallback;       /* Pointer to meta-data callback structure                */

   /*---------------------
    * Loop to invoke the callback routines for each meta-data record that has one.
    */
    for (pCallback = (MetaDataCallback *)ellFirst(&MetaDataCallbackList);
         pCallback != NULL;
         pCallback = (MetaDataCallback *)ellNext(&pCallback->Link)) {

       /*---------------------
        * Decide whether or not to invoke the callback routine for this record
        * (decision is base on the record's function)
        */
        switch (pCallback->RecordFunc) {

           /*---------------------
            * Configuration Record:
            *  Process if the configuration request flag has changed.
            */
            case MD_CONFIGURE: {
                    boRecord  *pRec = (boRecord *)pCallback->pRec;
                    pRec->rbv = iioGetConfigure();
                    if (pRec->rbv != pRec->orbv)
                        callbackRequest (&pCallback->Callback);
                }/*end Configure record*/
                break;

           /*---------------------
            * Unknown Record Function:
            *  Ignore
            */
            default:
                break;

        }/*end switch on record function*/

    }/*end for each registered meta-data callback request*/
}/*end iioScheduleMetaDataCallbacks()*/
 
/**************************************************************************************************
|* iioScheduleAoCallbacks () -- Schedule Callbacks for Analog Output Records
|*------------------------------------------------------------------------------------------------- 
|*
|* This routine is called by the Readback Task (iioReadbackTask) when it determines that a
|* slot with a analog output card has records callback requests registered.
|*
|* Ao records use the callback mechanism to complete record processing after we find out whether
|* or not the write succeeded.  Ao records are placed on the callback list when they are initially
|* processed.  This routine removes the record from the callback list and invokes its callback
|* routine.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioScheduleAoCallbacks (pSlot, pList);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot  = (iio_SlotStruct *)  Pointer to the slot structure for this card
|*      pList  = (ELLLIST *)         Pointer to the list head of all records with callbacks
|*                                   registered for the card in this slot.
|*
|*-------------------------------------------------------------------------------------------------
|* NOTES:
|* o This routine assumes that it has been called with the shared memory buffers locked.
|* o This routine also assumes that it has been called with the callback lists locked.
|*
\**************************************************************************************************/

LOCAL_RTN
void iioScheduleAoCallbacks (iio_SlotStruct *pSlot, ELLLIST *pList)
{
   /*---------------------
    * Local variables
    */
    iio_AoDevPvt  *pDevPvt;             /* Pointer to device private structure                    */
    dbCommon      *pRec;                /* Pointer to the ao record                               */

   /*---------------------
    * Loop to invoke the callback routines for each affected analog output record.
    */
    for (pDevPvt = (iio_AoDevPvt *)ellFirst(pList);
         pDevPvt != NULL;
         pDevPvt = (iio_AoDevPvt *)ellNext(&pDevPvt->Link)) {

        /*---------------------
         * If we just did a reconfiguration, flag the status word in the device specific
         * structure to ask for a re-write with the (possibly) new calibration values.
         */
        if (IIO_ERROR_RECONFIGURE == pSlot->SlotStatus) {
            pDevPvt->LastStatus = IIO_ERROR_RECONFIGURE;
        }/*end if we should ask for a reconfiguration write*/

       /*---------------------
        * Perform an asynchronous process completion callback on this record
        */
        callbackGetUser (pRec, &pDevPvt->Callback);
        callbackRequest (&pDevPvt->Callback);

    }/*end for each registered callback*/

   /*---------------------
    * Clear the reconfiguration status in the slot structure.
    */
    if (IIO_ERROR_RECONFIGURE == pSlot->SlotStatus)
        pSlot->SlotStatus = 0;

}/*end iioScheduleAoCallbacks()*/

/**************************************************************************************************
|* iioScheduleBoCallbacks () -- Schedule Callbacks for Binary Output Records
|*------------------------------------------------------------------------------------------------- 
|*
|* This routine is called by the Readback Task (iioReadbackTask) when it determines that a
|* slot with a binary output card has records callback requests registered.
|*
|* It first obtains a bitmask of which readback bits have changed since the last time we
|* received readback data, and another bitmask of readback status values that have changed since
|* the last time we received readback data.  It then compares these masks with the output mask and
|* status mask values from each bo record with a registered callback and schedules a callback for
|* the record if either its status or readback value should be changed.
|*
|*-------------------------------------------------------------------------------------------------
|* CALLING SEQUENCE:
|*      iioScheduleBoCallbacks (pSlot, pList);
|*
|*-------------------------------------------------------------------------------------------------
|* INPUT PARAMETERS:
|*      pSlot  = (iio_SlotStruct *)  Pointer to the slot structure for this card
|*      pList  = (ELLLIST *)         Pointer to the list head of all records with callbacks
|*                                   registered for the card in this slot.
|*
|*-------------------------------------------------------------------------------------------------
|* NOTES:
|* o This routine assumes that it has been called with the shared memory buffers locked.
|*
\**************************************************************************************************/

LOCAL_RTN
void iioScheduleBoCallbacks (iio_SlotStruct *pSlot, ELLLIST *pList)
{
   /*---------------------
    * Local variables
    */
    epicsUInt32    ChangeMask;          /* Mask of command setpoints to change                    */
    iio_BoDevPvt  *pDevPvt;             /* Pointer to device private structure                    */
    epicsUInt32    StatusMask;          /* Mask of readback error status flags                    */

   /*---------------------
    * Get the masks of which readback channels have changed, either in value or status
    */
    iioBinCmdChanges (pSlot, &ChangeMask, &StatusMask);

   /*---------------------
    * Loop to invoke the callback routines for each affected binary output record.
    */
    for (pDevPvt = (iio_BoDevPvt *)ellFirst(pList);
         pDevPvt != NULL;
         pDevPvt = (iio_BoDevPvt *)ellNext(&pDevPvt->Link)) {

       /*---------------------
        * If the readback value or readback status has changed since last time
        * schedule the record for processing.
        */
        if ((pDevPvt->Mask & ChangeMask) ||
            (pDevPvt->StatusMask ^ (StatusMask & pDevPvt->Mask))) {

            callbackRequest (&pDevPvt->Callback);

        }/*end if readback or status has changed*/
    }/*end for each registered callback*/

}/*end iioScheduleBoCallbacks()*/
