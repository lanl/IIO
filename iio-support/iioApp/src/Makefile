###############################################################################
# Makefile -- Create the LabVIEW/EPICS Shared Memory Libraries for the
#             LANSCE Industrial I/O Application.
#------------------------------------------------------------------------------
# Three libraries are actually created:
#   o lvsmIIOLib:    Contains just the LabVIEW portion of the shared memory
#                    system.  Responsible for memory management,
#                    synchronization, and device-specific code.
#   o devLvsmIIO:    Contains just the EPICS portion (device support)
#                    of the shared memory system.
#   o devLvsmIIOAll: Contains both the EPICS and the LabVIEW portions of the
#                    system.  This version of the library can be used for new
#                    and development systems in which the LabVIEW resident
#                    portion has not yet been loaded onto the Real-Time
#                    Controller's non-volatile memory.
#
#------------------------------------------------------------------------------
# NOTES:
# o This Makefile relies on some undocumented features of the EPICS build
#   system, specifically the "MUNCHNAME" symbol, and may need to be
#   modified to accomodate future EPICS releases.
#
###############################################################################

#==============================================================================
#  DEFINITIONS FOR LABVIEW PORTION
#==============================================================================

#---------------------
# Set up the EPICS build environment
#
TOP=../..
include $(TOP)/configure/CONFIG

#---------------------
# Name of the LabVIEW half of the shared memory library
#
LVSM_NAME = lvsmIIOLib


#---------------------
# Location to install binaries that will be copied over
# to the Compact RIO system.
#
LVSM_INSTALL_LOC = $(TOP)/system

#---------------------
# Include files to be installed (in the regular location)
#
INC += $(LVSM_NAME).h
INC += thermocouple.h
INC += RTD.h
INC += lvsmIIOTherm.h
INC += lvsmIIOAnalog.h
INC += lvsmIIOBinary.h
INC += lvsmIIOCounter.h
INC += lvsmIIOaao.h
#---------------------
# For vxWorks:
#   o Install the object file in the regular location so that it can
#     be included with the devLvsmAll library (which is used by the
#     EPICS system when lvsmLibrary is not yet installed on the Rls ../TC).
#   o Create a "munch" file and install it as the ".out" file to be
#     copied over to the LabVIEW RTC non-volatile memory.
#
ifeq ($(OS_CLASS),vxWorks)
  LVSM_INSTALL_SRC = $(LVSM_NAME).munch
  LVSM_INSTALL_PROD = $(LVSM_INSTALL_LOC)/$(LVSM_NAME).out
#  OBJS += $(LVSM_NAME)
#  MUNCHNAME += $(LVSM_INSTALL_SRC)
  TARGETS += $(LVSM_INSTALL_PROD)
endif

#==============================================================================
#  DEFINITIONS FOR EPICS PORTION
#==============================================================================

#---------------------
# Libraries to be built and installed
#
LIBRARY_IOC += devLvsmIIO
LIBRARY_IOC += lvsmIIOLib
LIBRARY_IOC += devLvsmIIOAll
PROD_IOC_vxWorks += lvsmIIOLib

#adding these lines causes duplicate includes in vxWorks
#LOADABLE_LIBRARY +=lvsmIIOLib
#LOADABLE_LIBRARY +=devLvsmIIO

#---------------------
# Database Definition Files to Install
#
DBD += devLvsmIIO.dbd

#---------------------
# Create the registrar program from the devLvsmIIO.dbd file_WIN32
#
devLvsmIIO_SRCS_vxWorks := devLvsmIIO_registerRecordDeviceDriver.cpp

lvsmIIOLib_SRCS := lvsmIIOLib.c thermocouple.c RTD.c lvsmIIOTherm.c lvsmIIOAnalog.c lvsmIIOBinary.c lvsmIIOCounter.c lvsmIIOaao.c
lvsmIIOLib_LIBS += NiFpga

#---------------------
# Specify the other source modules to include in the devLvsm library.
#
devLvsmIIO_SRCS += devLvsmIIO.c

#---------------------
# Build the devLvsmIIOAll library from the same modules as devLvsmIIO
# and add the LabVIEW portion as well.
#
devLvsmIIOAll_OBJS += $(patsubst %.cpp,%.o,$(patsubst %.c,%.o,$(devLvsmIIO_SRCS)))
devLvsmIIOAll_OBJS += $(INSTALL_BIN)/lvsmIIOLib.o

#---------------------
# Add support from base/src/vxWorks to each library
#
devLvsmIIO_OBJS_vxWorks += $(EPICS_BASE_BIN)/vxComLibrary
devLvsmIIOAll_OBJS_vxWorks += $(EPICS_BASE_BIN)/vxComLibrary

lvsmIIOLib_LIBS += $(EPICS_BASE_IOC_LIBS)
devLvsmIIO_LIBS += $(EPICS_BASE_IOC_LIBS)

#==============================================================================
#   RULES
#==============================================================================

#---------------------
# Include the EPICS build rules
#
include $(TOP)/configure/RULES

#---------------------
# Rule to install the LabVIEW portion of the library
#
$(LVSM_INSTALL_PROD) : $(LVSM_INSTALL_SRC)
	@echo "Installing LabVIEW Shared Memory Library $@..."
	@$(MKDIR) -p $(LVSM_INSTALL_LOC)
	@$(CP) $^ $@

#---------------------
# Rules to uninstall the LabVIEW library.
#
ifeq ($(EPICS_REVISION),14)
clean ::
else
clean:
endif
	$(RM) $(LVSM_INSTALL_LOC)/*.out

.PHONY : clean
