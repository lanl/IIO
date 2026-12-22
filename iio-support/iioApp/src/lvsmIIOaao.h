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
#define WAVE_DATAMASK    0x0000FFFF
#define WAVE_FLAGMASK    0x00FF0000
#define WAVE_TRIGCHMASK  0x07000000
#define WAVE_TIMEMASK    0xF8000000

#define WAVE_STOP        0x00010000
#define WAVE_TRIGRISE    0x00020000
#define WAVE_TRIGFALL    0x00040000

#define WAVE_TRIGCHSHIFT 24
#define WAVE_TIMESHIFT 28
#define NI9262_NUM_CHANNEL            6
/*---------------------
 * NI 9262 Calibration Scale Factors
 */
#define NI9262_SCALE_LSB         1.0e-09    /* Scale value for Least Significant Bit Weight       */
#define NI9262_SCALE_OFFSET      1.0e-09    /* Scale value for Offset                             */
#define NI9262_SCALE_RAW         3276.75    /* 10 Volt to raw scale factor                        */

/*---------------------
 * NI 9265 Data Buffer Structure
 */
typedef struct ni9262_DataBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsUInt32          Value [NI9262_NUM_CHANNEL];        /* number of waveform elements        */
} ni9262_DataBuffer;

/*---------------------
 * NI 9262 Configuration Buffer Structure
 */
typedef struct ni9262_ConfigBuffer {
    iio_BufferHeader     Header;                            /* Buffer header                      */
    epicsInt32           DataBufferIndex;                   /* Index to start of data buffer      */
    iio_IntCalStruct     CalInteger  [NI9262_NUM_CHANNEL];  /* Int cal values for each channel    */
    epicsUInt32          InitVal     [NI9262_NUM_CHANNEL];  /* Initial values at startup          */
    iio_DblCalStruct     CalScaled   [NI9262_NUM_CHANNEL];  /* Scaled cal values for each channel */
} ni9262_ConfigBuffer;

/*=====================
 * NI 9262 Array Analog Output (waveform DAC) Card
 */
void          ni9262_report           (iio_SlotStruct*);
epicsStatus   ni9262_ReadCalibrated   (iio_SlotStruct* pSlot, epicsInt32 Channel, epicsInt32* Raw);
epicsStatus   ni9262_WriteCalibrated  (iio_SlotStruct* pSlot, epicsInt32 Channel, epicsUInt32* Raw, epicsInt32 length);
