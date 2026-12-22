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
#include <lvsmIIOLib.h>
#include <RTD.h>
#include <math.h>
//Note: NI RTD modules do not support 1000 Ohm RTDs (as they have a 0-400 Ohm input range).
epicsStatus RTDOhms2Temperature(epicsFloat64 *temperature,epicsFloat64 ohms,epicsInt32 RTDType) /* convert Ohms to degrees Celsius */
{
    epicsFloat64 R0,A,B,C,Rneg,estimate,Remainder,Temperature;
    epicsInt32 iteration=0;
    *temperature=0;
    switch (RTDType) {
        case TYPE_1000E:     /* Omega's "European" standard alpha=0.00385*/
        case TYPE_100E:
            A=3.9083E-3;
            B=-5.775E-7;
            C=-4.183E-12;
            break;
        case TYPE_1000A:     /* Omega's "American" standard alpha=0.00392*/
        case TYPE_100A:
            A=3.9787E-3;
            B=-5.8686E-7;
            C=-4.167-12;
            break;
        default:
            return IIO_ERROR_NOT_CONFIGURED;
    } /* end switch on RTD Type */
    switch (RTDType) {
        case TYPE_1000A:
        case TYPE_1000E:
            R0=1000;
            break;
        case TYPE_100A:
        case TYPE_100E:
            R0=100;
            break;
        default:
            return IIO_ERROR_NOT_CONFIGURED;
    } /* end switch on RTD Type */
    if (ohms<=0) return (IIO_ERROR_OVERFLOW);
    if (ohms>=R0) Temperature=(R0-ohms)/(-0.5*(R0*A+sqrt(R0*R0*A*A-4.0*R0*B*(R0-ohms))));
    else {
        estimate=ohms;
        Remainder=R0*1E-6;
        do {
            Temperature=(R0-estimate)/(-0.5*(R0*A+sqrt(R0*R0*A*A-4.0*R0*B*(R0-estimate))));
            Rneg=R0*(1+(A+(B+C*(Temperature-100)*Temperature)*Temperature)*Temperature);
            estimate+=(ohms-Rneg)/2.0;
        } while ((fabs(ohms-Rneg)>Remainder) && iteration++<100);
    }
    *temperature=Temperature;
    if (iteration>100) return IIO_ERROR_TRIGGER_TIMEOUT;  
    if (Temperature>-273.15) return OK;
    return IIO_ERROR_OVERFLOW;
}


epicsStatus temperature2RTDOhms(epicsFloat64 temperature,epicsFloat64 *ohms,epicsInt32 RTDType) /* convert Temperature (Celsius) to Ohms */
{
    epicsFloat64 R0,A,B,C;
    switch (RTDType) {
        case TYPE_1000E:      /* Omega's "European" standard alpha=0.00385 */
        case TYPE_100E:
            A=3.9083E-3;
            B=-5.775E-7;
            C=-4.183E-12;
            break;
       case TYPE_1000A:     /* Omega's "American" standard alpha=0.00392 */
       case TYPE_100A:
            A=3.9787E-3;
            B=-5.8686E-7;
            C=-4.167-12;
            break;
        default:
            return IIO_ERROR_NOT_CONFIGURED;
    } /* end switch on RTD Type */
    switch (RTDType) {
        case TYPE_1000A:
        case TYPE_1000E:
            R0=1000;
            break;
        case TYPE_100A:
        case TYPE_100E:
            R0=100;
            break;
        default:
            return IIO_ERROR_NOT_CONFIGURED;
    } /* end switch on RTD Type */

    if (temperature>0) *ohms=R0*(1+(A+B*temperature)*temperature);
    else *ohms=R0*(1+(A+(B+C*(temperature-100)*temperature)*temperature)*temperature);
    return OK;
}
