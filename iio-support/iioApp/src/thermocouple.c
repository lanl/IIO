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
#include <thermocouple.h>
#include <math.h>
/*************************************
* This section contains coefficients for type K thermocouples for
* the two subranges of temperature listed below.  The coefficients 
* are in units of °C and mV and are listed in the order of constant 
* term up to the highest order.  The equation below 0 °C is of the form 
* E = sum(i=0 to n) c_i t^i.
*
* The equation above 0 °C is of the form 
* E = sum(i=0 to n) c_i t^i + a0 exp(a1 (t - a2)^2).
*
*     Temperature Range (°C)
*        -270.000 to 0.000 
*         0.000 to 1372.000
************************************
name: reference function on ITS-90
type: K
temperature units: °C
emf units: mV
range: -270.000, 0.000, 10
*/
#define TYPEKCs 11 
const epicsFloat64 TYPEKcLO[TYPEKCs] = {
  0.000000000000E+00,
  0.394501280250E-01,
  0.236223735980E-04,
 -0.328589067840E-06,
 -0.499048287770E-08,
 -0.675090591730E-10,
 -0.574103274280E-12,
 -0.310888728940E-14,
 -0.104516093650E-16,
 -0.198892668780E-19,
 -0.163226974860E-22
};
/* range: 0.000, 1372.000, 9 */
const epicsFloat64 TYPEKcHI[TYPEKCs] = {
 -0.176004136860E-01,
  0.389212049750E-01,
  0.185587700320E-04,
 -0.994575928740E-07,
  0.318409457190E-09,
 -0.560728448890E-12,
  0.560750590590E-15,
 -0.320207200030E-18,
  0.971511471520E-22,
 -0.121047212750E-25,
  0.000000000000E+00,
 };
/* exponential: */
const epicsFloat64 TYPEKa[3] = {
 0.118597600000E+00,
 -0.118343200000E-03,
 0.126968600000E+03,
};

/* ************************************
* This section contains coefficients of approximate inverse 
* functions for type K thermocouples for the subranges of 
* temperature and voltage listed below. The range of errors of 
* the approximate inverse function for each subrange is also given. 
* The coefficients are in units of °C and mV and are listed in 
* the order of constant term up to the highest order.
* The equation is of the form t_90 = d_0 + d_1*E + d_2*E^2 + ... 
*     + d_n*E^n,
* where E is in mV and t_90 is in °C.
*
*    Temperature        Voltage            Error 
*      range              range            range
*      (°C)               (mV)             (° C)
*    -200. to 0.      -5.891 to 0.000    -0.02 to 0.04
*     0. to 500.      0.000 to 20.644    -0.05 to 0.04
*     500. to 1372.   20.644 to 54.886   -0.05 to 0.06
********************************************************
Inverse coefficients for type K:
 
Temperature  -200.             0.           500.
  Range:        0.           500.          1372.
 
  Voltage   -5.891          0.000         20.644
  Range:     0.000         20.644         54.886

  Error      -0.02          -0.05          -0.05
  Range:      0.04           0.04           0.06
 */
#define TYPEKDs 10 
const epicsFloat64 TYPEKdLO[TYPEKDs] = {
 0.0000000E+00,
 2.5173462E+01,
-1.1662878E+00,
-1.0833638E+00,
-8.9773540E-01,
-3.7342377E-01,
-8.6632643E-02,
-1.0450598E-02,
-5.1920577E-04,
 0.0000000E+00,
};
const epicsFloat64 TYPEKdMED[TYPEKDs] = {
 0.000000E+00,
 2.508355E+01,
 7.860106E-02,
-2.503131E-01,
 8.315270E-02,
-1.228034E-02,
 9.804036E-04,
-4.413030E-05,
 1.057734E-06,
-1.052755E-08,
};
const epicsFloat64 TYPEKdHI[TYPEKDs] = {
-1.318058E+02,
 4.830222E+01,
-1.646031E+00,
 5.464731E-02,
-9.650715E-04,
 8.802193E-06,
-3.110810E-08,
 0.000000E+00,
 0.000000E+00,
 0.000000E+00,
};

/************************************
* This section contains coefficients for type J thermocouples for
* the two subranges of temperature listed below.  The coefficients 
* are in units of °C and mV and are listed in the order of constant 
* term up to the highest order.  The equation is of the form 
* E = sum(i=0 to n) c_i t^i.
*
*     Temperature Range (°C)
*        -210.000 to 760.000 
*         760.000 to 1200.000
************************************
name: reference function on ITS-90
type: J
temperature units: °C
emf units: mV
range: -210.000, 760.000, 8
*/
#define TYPEJCs 9 
const epicsFloat64 TYPEJcLO[TYPEJCs] = {
  0.000000000000E+00,
  0.503811878150E-01,
  0.304758369300E-04,
 -0.856810657200E-07,
  0.132281952950E-09,
 -0.170529583370E-12,
  0.209480906970E-15,
 -0.125383953360E-18,
  0.156317256970E-22
};
/* range: 760.000, 1200.000, 5 */
const epicsFloat64 TYPEJcHI[TYPEJCs] = {
  0.296456256810E+03,
 -0.149761277860E+01,
  0.317871039240E-02,
 -0.318476867010E-05,
  0.157208190040E-08,
 -0.306913690560E-12,
  0.000000000000E+00,
  0.000000000000E+00,
  0.000000000000E+00
};
 
/************************************
* This section contains coefficients of approximate inverse 
* functions for type J thermocouples for the subranges of 
* temperature and voltage listed below. The range of errors of 
* the approximate inverse function for each subrange is also given. 
* The coefficients are in units of °C and mV and are listed in 
* the order of constant term up to the highest order.
* The equation is of the form t_90 = d_0 + d_1*E + d_2*E^2 + ... 
*     + d_n*E^n,
* where E is in mV and t_90 is in °C.
*
*    Temperature        Voltage            Error 
*      range              range            range
*      (°C)               (mV)             (° C)
*    -210. to 0.      -8.095 to 0.000    -0.05 to 0.03
*     0. to 760.       0.000 to 42.919   -0.04 to 0.04
*     760. to 1200     42.919 to 69.553  -0.04 to 0.03
********************************************************
Inverse coefficients for type J:
 
Temperature  -210.             0.           760.
  Range:        0.           760.          1200.
 
  Voltage   -8.095          0.000         42.919
  Range:     0.000         42.919         69.553
  
  Error      -0.05          -0.04          -0.04
  Range:      0.03           0.04           0.03
*/ 
#define TYPEJDs 9 
const epicsFloat64 TYPEJdLO[TYPEJDs] = {
 0.0000000E+00,
 1.9528268E+01,
-1.2286185E+00,
-1.0752178E+00,
-5.9086933E-01,
-1.7256713E-01,
-2.8131513E-02,
-2.3963370E-03,
-8.3823321E-05
};
const epicsFloat64 TYPEJdMED[TYPEJDs] = {
 0.000000E+00,
 1.978425E+01,
-2.001204E-01,
 1.036969E-02,
-2.549687E-04,
 3.585153E-06,
-5.344285E-08,
 5.099890E-10,
 0.000000E+00
};
const epicsFloat64 TYPEJdHI[TYPEJDs] = {
-3.11358187E+03,
 3.00543684E+02,
-9.94773230E+00,
 1.70276630E-01,
-1.43033468E-03,
 4.73886084E-06,
 0.00000000E+00,
 0.00000000E+00,
 0.00000000E+00
}; 

/*************************************
* This section contains coefficients for type T thermocouples for
* the two subranges of temperature listed below.  The coefficients 
* are in units of °C and mV and are listed in the order of constant 
* term up to the highest order.   The equation is of the form 
* E = sum(i=0 to n) c_i t^i.
*
*     Temperature Range (°C)
*       -270.000 to 0.000 
*        0.000 °C to 400.000
************************************
name: reference function on ITS-90
type: T
temperature units: °C
emf units: mV
range: -270.000, 0.000, 14
*/
#define TYPETCs 15
const epicsFloat64 TYPETcLO[TYPETCs] = {
  0.000000000000E+00,
  0.387481063640E-01,
  0.441944343470E-04,
  0.118443231050E-06,
  0.200329735540E-07,
  0.901380195590E-09,
  0.226511565930E-10,
  0.360711542050E-12,
  0.384939398830E-14,
  0.282135219250E-16,
  0.142515947790E-18,
  0.487686622860E-21,
  0.107955392700E-23,
  0.139450270620E-26,
  0.797951539270E-30
};
/* range: 0.000, 400.000, 8 */
const epicsFloat64 TYPETcHI[TYPETCs] = {
  0.000000000000E+00,
  0.387481063640E-01,
  0.332922278800E-04,
  0.206182434040E-06,
 -0.218822568460E-08,
  0.109968809280E-10,
 -0.308157587720E-13,
  0.454791352900E-16,
 -0.275129016730E-19,
  0.000000000000E+00,
  0.000000000000E+00,
  0.000000000000E+00,
  0.000000000000E+00,
  0.000000000000E+00,
  0.000000000000E+00
};
/*************************************
* This section contains coefficients of approximate inverse 
* functions for type T thermocouples for the subranges of 
* temperature and voltage listed below. The range of errors of 
* the approximate inverse function for each subrange is also given. 
* The coefficients are in units of °C and mV and are listed in 
* the order of constant term up to the highest order.
* The equation is of the form t_90 = d_0 + d_1*E + d_2*E^2 + ... 
*     + d_n*E^n,
* where E is in mV and t_90 is in °C.
*
*    Temperature        Voltage            Error 
*      range              range            range
*      (°C)               (mV)             (° C)
*    -200. to 0.     -5.603 to 0.000    -0.02 to 0.04
*     .0 to 400.     0.000 to 20.872    -0.03 to 0.03
********************************************************
Inverse coefficients for type T:
 
Temperature  -200.             0.
  Range:        0.           400.
 
  Voltage   -5.603          0.000
  Range:     0.000         20.872
 
  Error      -0.02          -0.03
  Range:      0.04           0.03 

*/ 
#define TYPETDs 8 
const epicsFloat64 TYPETdLO[TYPETDs] = {
 0.0000000E+00,
 2.5949192E+01,
-2.1316967E-01,
 7.9018692E-01,
 4.2527777E-01,
 1.3304473E-01,
 2.0241446E-02,
 1.2668171E-03
};
const epicsFloat64 TYPETdHI[TYPETDs] = {
 0.000000E+00,
 2.592800E+01,
-7.602961E-01,
 4.637791E-02,
-2.165394E-03,
 6.048144E-05,
-7.293422E-07,
 0.000000E+00
};

epicsStatus thermocoupleVoltage2Temperature(epicsFloat64 *temperature,epicsFloat64 voltage,epicsInt32 thermocoupleType) /* convert millivolts to (Celsius)*/
{
    const epicsFloat64* coefficients;
    epicsInt32 numCoefficients;
    
    *temperature=0;
    switch (thermocoupleType) {
        case TYPE_J_THERMOCOUPLE:
            numCoefficients=TYPEJDs;
            if (voltage>=-8.095 && voltage<=0) coefficients=TYPEJdLO;
            else if (voltage>=0 && voltage<=42.919) coefficients=TYPEJdMED;
            else if (voltage>42.919 && voltage<=69.553) coefficients=TYPEJdHI;
            else return (IIO_ERROR_OVERFLOW);
            break;
        case TYPE_K_THERMOCOUPLE:
            numCoefficients=TYPEKDs;
            if (voltage>=-5.891 && voltage<=0) coefficients=TYPEKdLO;
            else if (voltage>=0 && voltage<=20.644) coefficients=TYPEKdMED;
            else if (voltage>20.644 && voltage<=54.886) coefficients=TYPEKdHI;
            else return (IIO_ERROR_OVERFLOW);
            break;
        case TYPE_T_THERMOCOUPLE:
            numCoefficients=TYPETDs;
            if (voltage>=-5.603 && voltage<=0) coefficients=TYPETdLO;
            else if (voltage>=0 && voltage<=20.872) coefficients=TYPETdHI;
            else return (IIO_ERROR_OVERFLOW);
            break;
         default:
            return IIO_ERROR_NOT_CONFIGURED;
    } /* end switch on Thermocouple Type */

    epicsInt32 i;
    for (i=(numCoefficients-1);i>0;i--) {
        *temperature+=coefficients[i];
        *temperature*=voltage;
    }
    *temperature+=coefficients[0];
    return OK;
}

epicsStatus temperature2ThermocoupleVoltage(epicsFloat64 temperature,epicsFloat64 *voltage,epicsInt32 thermocoupleType) /* convert Temperature in Celsius to milliVolts */
{
    const epicsFloat64* coefficients;
    epicsInt32 numCoefficients;
    
    *voltage=0;
    switch (thermocoupleType) {
        case TYPE_K_THERMOCOUPLE:
            numCoefficients=TYPEKCs;
            if (temperature>=-270.000 && temperature<=0) coefficients=TYPEKcLO;
            else if (temperature>0 && temperature<=1372.000) coefficients=TYPEKcHI;
            else return (IIO_ERROR_OVERFLOW);
            break;
        case TYPE_J_THERMOCOUPLE:
            numCoefficients=TYPEJCs;
            if (temperature>=-210.000 && temperature<=760.000) coefficients=TYPEJcLO;
            else if (temperature>760.000 && temperature<=1200.000) coefficients=TYPEJcHI;
            else return (IIO_ERROR_OVERFLOW);
            break;
        case TYPE_T_THERMOCOUPLE:
            numCoefficients=TYPETCs;
            if (temperature>=-270.000 && temperature<=0.000) coefficients=TYPETcLO;
            else if (temperature>0.000 && temperature<=400.000) coefficients=TYPETcHI;
            else return (IIO_ERROR_OVERFLOW);
            break;
        default:
            return IIO_ERROR_NOT_CONFIGURED;
    } /* end switch on Thermocouple Type */

    epicsInt32 i;
    for (i=(numCoefficients-1);i>0;i--) {
        *voltage+=coefficients[i];
        *voltage*=temperature;
    }
    *voltage+=coefficients[0];
    if (thermocoupleType==TYPE_K_THERMOCOUPLE && temperature>0) {
        *voltage+=TYPEKa[0] * exp(TYPEKa[1]*pow((temperature-TYPEKa[2]),2)); /* a0 exp(a1 (t - a2)^2) */
    }
    return OK;
}
