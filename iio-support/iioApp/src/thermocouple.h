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
#ifndef THERMOCOUPLE_H
#define THERMOCOUPLE_H

#include <epicsTypes.h>         /* EPICS Architecture-independent type definitions                */

epicsStatus thermocoupleVoltage2Temperature(epicsFloat64 *temperature,epicsFloat64 voltage,epicsInt32 thermocoupleType); /* convert milliVolts to degrees Celsius */
epicsStatus temperature2ThermocoupleVoltage(epicsFloat64 temperature,epicsFloat64 *voltage,epicsInt32 thermocoupleType); /* convert Temperature (Celsius) to milliVolts */



#endif 
