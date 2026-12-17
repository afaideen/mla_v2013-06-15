#
# Generated Makefile - do not edit!
#
# Edit the Makefile in the project folder instead (../Makefile). Each target
# has a -pre and a -post target defined where you can add customized code.
#
# This makefile implements configuration specific macros and targets.


# Include project Makefile
ifeq "${IGNORE_LOCAL}" "TRUE"
# do not include local makefile. User is passing all local related variables already
else
include Makefile
# Include makefile containing local settings
ifeq "$(wildcard nbproject/Makefile-local-PIC32MX_WIRELESS_EVAL_BOARD.mk)" "nbproject/Makefile-local-PIC32MX_WIRELESS_EVAL_BOARD.mk"
include nbproject/Makefile-local-PIC32MX_WIRELESS_EVAL_BOARD.mk
endif
endif

# Environment
MKDIR=gnumkdir -p
RM=rm -f 
MV=mv 
CP=cp 

# Macros
CND_CONF=PIC32MX_WIRELESS_EVAL_BOARD
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
IMAGE_TYPE=debug
OUTPUT_SUFFIX=elf
DEBUGGABLE_SUFFIX=elf
FINAL_IMAGE=dist/${CND_CONF}/${IMAGE_TYPE}/MiWiDemoBoard.${IMAGE_TYPE}.${OUTPUT_SUFFIX}
else
IMAGE_TYPE=production
OUTPUT_SUFFIX=hex
DEBUGGABLE_SUFFIX=elf
FINAL_IMAGE=dist/${CND_CONF}/${IMAGE_TYPE}/MiWiDemoBoard.${IMAGE_TYPE}.${OUTPUT_SUFFIX}
endif

ifeq ($(COMPARE_BUILD), true)
COMPARISON_BUILD=
else
COMPARISON_BUILD=
endif

ifdef SUB_IMAGE_ADDRESS

else
SUB_IMAGE_ADDRESS_COMMAND=
endif

# Object Directory
OBJECTDIR=build/${CND_CONF}/${IMAGE_TYPE}

# Distribution Directory
DISTDIR=dist/${CND_CONF}/${IMAGE_TYPE}

# Source Files Quoted if spaced
SOURCEFILES_QUOTED_IF_SPACED=../bsp_wireless_eval_board/SelfTestMode.c ../bsp_wireless_eval_board/SPIEEPROM.c ../bsp_wireless_eval_board/BSP_PC32MX_WirelessEvalBoard.c ../TempDemo.c ../RangeDemo.c ../LCD_ST7032.c ../MAC_EEProm.c ../SST_SerialFlash.c ../DemoCustom.c ../rtcc.c ../WirelessProtocols/MSPI.c "../../../Microchip/TCPIP Stack/Delay.c" ../../../Microchip/WirelessProtocols/MiWi/MiWi.c ../../../Microchip/WirelessProtocols/P2P/P2P.c ../WirelessProtocols/NVM.c ../WirelessProtocols/SymbolTime.c ../WirelessProtocols/MiWiPRO/MiWiPRO.c ../WirelessProtocols/Console.c ../Transceivers/MRF24J40/MRF24J40.c ../../../Microchip/Transceivers/security.c ../../../Microchip/Transceivers/MRF89XA/MRF89XA.c

# Object Files Quoted if spaced
OBJECTFILES_QUOTED_IF_SPACED=${OBJECTDIR}/_ext/1198648459/SelfTestMode.o ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o ${OBJECTDIR}/_ext/1472/TempDemo.o ${OBJECTDIR}/_ext/1472/RangeDemo.o ${OBJECTDIR}/_ext/1472/LCD_ST7032.o ${OBJECTDIR}/_ext/1472/MAC_EEProm.o ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o ${OBJECTDIR}/_ext/1472/DemoCustom.o ${OBJECTDIR}/_ext/1472/rtcc.o ${OBJECTDIR}/_ext/1427073070/MSPI.o ${OBJECTDIR}/_ext/1954962658/Delay.o ${OBJECTDIR}/_ext/35256690/MiWi.o ${OBJECTDIR}/_ext/1109514802/P2P.o ${OBJECTDIR}/_ext/1427073070/NVM.o ${OBJECTDIR}/_ext/1427073070/SymbolTime.o ${OBJECTDIR}/_ext/80596674/MiWiPRO.o ${OBJECTDIR}/_ext/1427073070/Console.o ${OBJECTDIR}/_ext/1931865268/MRF24J40.o ${OBJECTDIR}/_ext/1127682237/security.o ${OBJECTDIR}/_ext/1697003801/MRF89XA.o
POSSIBLE_DEPFILES=${OBJECTDIR}/_ext/1198648459/SelfTestMode.o.d ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o.d ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o.d ${OBJECTDIR}/_ext/1472/TempDemo.o.d ${OBJECTDIR}/_ext/1472/RangeDemo.o.d ${OBJECTDIR}/_ext/1472/LCD_ST7032.o.d ${OBJECTDIR}/_ext/1472/MAC_EEProm.o.d ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o.d ${OBJECTDIR}/_ext/1472/DemoCustom.o.d ${OBJECTDIR}/_ext/1472/rtcc.o.d ${OBJECTDIR}/_ext/1427073070/MSPI.o.d ${OBJECTDIR}/_ext/1954962658/Delay.o.d ${OBJECTDIR}/_ext/35256690/MiWi.o.d ${OBJECTDIR}/_ext/1109514802/P2P.o.d ${OBJECTDIR}/_ext/1427073070/NVM.o.d ${OBJECTDIR}/_ext/1427073070/SymbolTime.o.d ${OBJECTDIR}/_ext/80596674/MiWiPRO.o.d ${OBJECTDIR}/_ext/1427073070/Console.o.d ${OBJECTDIR}/_ext/1931865268/MRF24J40.o.d ${OBJECTDIR}/_ext/1127682237/security.o.d ${OBJECTDIR}/_ext/1697003801/MRF89XA.o.d

# Object Files
OBJECTFILES=${OBJECTDIR}/_ext/1198648459/SelfTestMode.o ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o ${OBJECTDIR}/_ext/1472/TempDemo.o ${OBJECTDIR}/_ext/1472/RangeDemo.o ${OBJECTDIR}/_ext/1472/LCD_ST7032.o ${OBJECTDIR}/_ext/1472/MAC_EEProm.o ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o ${OBJECTDIR}/_ext/1472/DemoCustom.o ${OBJECTDIR}/_ext/1472/rtcc.o ${OBJECTDIR}/_ext/1427073070/MSPI.o ${OBJECTDIR}/_ext/1954962658/Delay.o ${OBJECTDIR}/_ext/35256690/MiWi.o ${OBJECTDIR}/_ext/1109514802/P2P.o ${OBJECTDIR}/_ext/1427073070/NVM.o ${OBJECTDIR}/_ext/1427073070/SymbolTime.o ${OBJECTDIR}/_ext/80596674/MiWiPRO.o ${OBJECTDIR}/_ext/1427073070/Console.o ${OBJECTDIR}/_ext/1931865268/MRF24J40.o ${OBJECTDIR}/_ext/1127682237/security.o ${OBJECTDIR}/_ext/1697003801/MRF89XA.o

# Source Files
SOURCEFILES=../bsp_wireless_eval_board/SelfTestMode.c ../bsp_wireless_eval_board/SPIEEPROM.c ../bsp_wireless_eval_board/BSP_PC32MX_WirelessEvalBoard.c ../TempDemo.c ../RangeDemo.c ../LCD_ST7032.c ../MAC_EEProm.c ../SST_SerialFlash.c ../DemoCustom.c ../rtcc.c ../WirelessProtocols/MSPI.c ../../../Microchip/TCPIP Stack/Delay.c ../../../Microchip/WirelessProtocols/MiWi/MiWi.c ../../../Microchip/WirelessProtocols/P2P/P2P.c ../WirelessProtocols/NVM.c ../WirelessProtocols/SymbolTime.c ../WirelessProtocols/MiWiPRO/MiWiPRO.c ../WirelessProtocols/Console.c ../Transceivers/MRF24J40/MRF24J40.c ../../../Microchip/Transceivers/security.c ../../../Microchip/Transceivers/MRF89XA/MRF89XA.c



CFLAGS=
ASFLAGS=
LDLIBSOPTIONS=

############# Tool locations ##########################################
# If you copy a project from one host to another, the path where the  #
# compiler is installed may be different.                             #
# If you open this project with MPLAB X in the new host, this         #
# makefile will be regenerated and the paths will be corrected.       #
#######################################################################
# fixDeps replaces a bunch of sed/cat/printf statements that slow down the build
FIXDEPS=fixDeps

.build-conf:  ${BUILD_SUBPROJECTS}
ifneq ($(INFORMATION_MESSAGE), )
	@echo $(INFORMATION_MESSAGE)
endif
	${MAKE}  -f nbproject/Makefile-PIC32MX_WIRELESS_EVAL_BOARD.mk dist/${CND_CONF}/${IMAGE_TYPE}/MiWiDemoBoard.${IMAGE_TYPE}.${OUTPUT_SUFFIX}

MP_PROCESSOR_OPTION=32MX695F512L
MP_LINKER_FILE_OPTION=
# ------------------------------------------------------------------------------------
# Rules for buildStep: assemble
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
else
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: assembleWithPreprocess
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
else
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: compile
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
${OBJECTDIR}/_ext/1198648459/SelfTestMode.o: ../bsp_wireless_eval_board/SelfTestMode.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1198648459" 
	@${RM} ${OBJECTDIR}/_ext/1198648459/SelfTestMode.o.d 
	@${RM} ${OBJECTDIR}/_ext/1198648459/SelfTestMode.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1198648459/SelfTestMode.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1198648459/SelfTestMode.o.d" -o ${OBJECTDIR}/_ext/1198648459/SelfTestMode.o ../bsp_wireless_eval_board/SelfTestMode.c  
	
${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o: ../bsp_wireless_eval_board/SPIEEPROM.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1198648459" 
	@${RM} ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o.d 
	@${RM} ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o.d" -o ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o ../bsp_wireless_eval_board/SPIEEPROM.c  
	
${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o: ../bsp_wireless_eval_board/BSP_PC32MX_WirelessEvalBoard.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1198648459" 
	@${RM} ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o.d 
	@${RM} ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o.d" -o ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o ../bsp_wireless_eval_board/BSP_PC32MX_WirelessEvalBoard.c  
	
${OBJECTDIR}/_ext/1472/TempDemo.o: ../TempDemo.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/TempDemo.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/TempDemo.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/TempDemo.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/TempDemo.o.d" -o ${OBJECTDIR}/_ext/1472/TempDemo.o ../TempDemo.c  
	
${OBJECTDIR}/_ext/1472/RangeDemo.o: ../RangeDemo.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/RangeDemo.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/RangeDemo.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/RangeDemo.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/RangeDemo.o.d" -o ${OBJECTDIR}/_ext/1472/RangeDemo.o ../RangeDemo.c  
	
${OBJECTDIR}/_ext/1472/LCD_ST7032.o: ../LCD_ST7032.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/LCD_ST7032.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/LCD_ST7032.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/LCD_ST7032.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/LCD_ST7032.o.d" -o ${OBJECTDIR}/_ext/1472/LCD_ST7032.o ../LCD_ST7032.c  
	
${OBJECTDIR}/_ext/1472/MAC_EEProm.o: ../MAC_EEProm.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/MAC_EEProm.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/MAC_EEProm.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/MAC_EEProm.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/MAC_EEProm.o.d" -o ${OBJECTDIR}/_ext/1472/MAC_EEProm.o ../MAC_EEProm.c  
	
${OBJECTDIR}/_ext/1472/SST_SerialFlash.o: ../SST_SerialFlash.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/SST_SerialFlash.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/SST_SerialFlash.o.d" -o ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o ../SST_SerialFlash.c  
	
${OBJECTDIR}/_ext/1472/DemoCustom.o: ../DemoCustom.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/DemoCustom.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/DemoCustom.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/DemoCustom.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/DemoCustom.o.d" -o ${OBJECTDIR}/_ext/1472/DemoCustom.o ../DemoCustom.c  
	
${OBJECTDIR}/_ext/1472/rtcc.o: ../rtcc.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/rtcc.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/rtcc.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/rtcc.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/rtcc.o.d" -o ${OBJECTDIR}/_ext/1472/rtcc.o ../rtcc.c  
	
${OBJECTDIR}/_ext/1427073070/MSPI.o: ../WirelessProtocols/MSPI.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1427073070" 
	@${RM} ${OBJECTDIR}/_ext/1427073070/MSPI.o.d 
	@${RM} ${OBJECTDIR}/_ext/1427073070/MSPI.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1427073070/MSPI.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1427073070/MSPI.o.d" -o ${OBJECTDIR}/_ext/1427073070/MSPI.o ../WirelessProtocols/MSPI.c  
	
${OBJECTDIR}/_ext/1954962658/Delay.o: ../../../Microchip/TCPIP\ Stack/Delay.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1954962658" 
	@${RM} ${OBJECTDIR}/_ext/1954962658/Delay.o.d 
	@${RM} ${OBJECTDIR}/_ext/1954962658/Delay.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1954962658/Delay.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1954962658/Delay.o.d" -o ${OBJECTDIR}/_ext/1954962658/Delay.o "../../../Microchip/TCPIP Stack/Delay.c"  
	
${OBJECTDIR}/_ext/35256690/MiWi.o: ../../../Microchip/WirelessProtocols/MiWi/MiWi.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/35256690" 
	@${RM} ${OBJECTDIR}/_ext/35256690/MiWi.o.d 
	@${RM} ${OBJECTDIR}/_ext/35256690/MiWi.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/35256690/MiWi.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/35256690/MiWi.o.d" -o ${OBJECTDIR}/_ext/35256690/MiWi.o ../../../Microchip/WirelessProtocols/MiWi/MiWi.c  
	
${OBJECTDIR}/_ext/1109514802/P2P.o: ../../../Microchip/WirelessProtocols/P2P/P2P.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1109514802" 
	@${RM} ${OBJECTDIR}/_ext/1109514802/P2P.o.d 
	@${RM} ${OBJECTDIR}/_ext/1109514802/P2P.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1109514802/P2P.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1109514802/P2P.o.d" -o ${OBJECTDIR}/_ext/1109514802/P2P.o ../../../Microchip/WirelessProtocols/P2P/P2P.c  
	
${OBJECTDIR}/_ext/1427073070/NVM.o: ../WirelessProtocols/NVM.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1427073070" 
	@${RM} ${OBJECTDIR}/_ext/1427073070/NVM.o.d 
	@${RM} ${OBJECTDIR}/_ext/1427073070/NVM.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1427073070/NVM.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1427073070/NVM.o.d" -o ${OBJECTDIR}/_ext/1427073070/NVM.o ../WirelessProtocols/NVM.c  
	
${OBJECTDIR}/_ext/1427073070/SymbolTime.o: ../WirelessProtocols/SymbolTime.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1427073070" 
	@${RM} ${OBJECTDIR}/_ext/1427073070/SymbolTime.o.d 
	@${RM} ${OBJECTDIR}/_ext/1427073070/SymbolTime.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1427073070/SymbolTime.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1427073070/SymbolTime.o.d" -o ${OBJECTDIR}/_ext/1427073070/SymbolTime.o ../WirelessProtocols/SymbolTime.c  
	
${OBJECTDIR}/_ext/80596674/MiWiPRO.o: ../WirelessProtocols/MiWiPRO/MiWiPRO.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/80596674" 
	@${RM} ${OBJECTDIR}/_ext/80596674/MiWiPRO.o.d 
	@${RM} ${OBJECTDIR}/_ext/80596674/MiWiPRO.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/80596674/MiWiPRO.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/80596674/MiWiPRO.o.d" -o ${OBJECTDIR}/_ext/80596674/MiWiPRO.o ../WirelessProtocols/MiWiPRO/MiWiPRO.c  
	
${OBJECTDIR}/_ext/1427073070/Console.o: ../WirelessProtocols/Console.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1427073070" 
	@${RM} ${OBJECTDIR}/_ext/1427073070/Console.o.d 
	@${RM} ${OBJECTDIR}/_ext/1427073070/Console.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1427073070/Console.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1427073070/Console.o.d" -o ${OBJECTDIR}/_ext/1427073070/Console.o ../WirelessProtocols/Console.c  
	
${OBJECTDIR}/_ext/1931865268/MRF24J40.o: ../Transceivers/MRF24J40/MRF24J40.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1931865268" 
	@${RM} ${OBJECTDIR}/_ext/1931865268/MRF24J40.o.d 
	@${RM} ${OBJECTDIR}/_ext/1931865268/MRF24J40.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1931865268/MRF24J40.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1931865268/MRF24J40.o.d" -o ${OBJECTDIR}/_ext/1931865268/MRF24J40.o ../Transceivers/MRF24J40/MRF24J40.c  
	
${OBJECTDIR}/_ext/1127682237/security.o: ../../../Microchip/Transceivers/security.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1127682237" 
	@${RM} ${OBJECTDIR}/_ext/1127682237/security.o.d 
	@${RM} ${OBJECTDIR}/_ext/1127682237/security.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1127682237/security.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1127682237/security.o.d" -o ${OBJECTDIR}/_ext/1127682237/security.o ../../../Microchip/Transceivers/security.c  
	
${OBJECTDIR}/_ext/1697003801/MRF89XA.o: ../../../Microchip/Transceivers/MRF89XA/MRF89XA.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1697003801" 
	@${RM} ${OBJECTDIR}/_ext/1697003801/MRF89XA.o.d 
	@${RM} ${OBJECTDIR}/_ext/1697003801/MRF89XA.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1697003801/MRF89XA.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE) -g -D__DEBUG   -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1697003801/MRF89XA.o.d" -o ${OBJECTDIR}/_ext/1697003801/MRF89XA.o ../../../Microchip/Transceivers/MRF89XA/MRF89XA.c  
	
else
${OBJECTDIR}/_ext/1198648459/SelfTestMode.o: ../bsp_wireless_eval_board/SelfTestMode.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1198648459" 
	@${RM} ${OBJECTDIR}/_ext/1198648459/SelfTestMode.o.d 
	@${RM} ${OBJECTDIR}/_ext/1198648459/SelfTestMode.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1198648459/SelfTestMode.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1198648459/SelfTestMode.o.d" -o ${OBJECTDIR}/_ext/1198648459/SelfTestMode.o ../bsp_wireless_eval_board/SelfTestMode.c  
	
${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o: ../bsp_wireless_eval_board/SPIEEPROM.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1198648459" 
	@${RM} ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o.d 
	@${RM} ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o.d" -o ${OBJECTDIR}/_ext/1198648459/SPIEEPROM.o ../bsp_wireless_eval_board/SPIEEPROM.c  
	
${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o: ../bsp_wireless_eval_board/BSP_PC32MX_WirelessEvalBoard.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1198648459" 
	@${RM} ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o.d 
	@${RM} ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o.d" -o ${OBJECTDIR}/_ext/1198648459/BSP_PC32MX_WirelessEvalBoard.o ../bsp_wireless_eval_board/BSP_PC32MX_WirelessEvalBoard.c  
	
${OBJECTDIR}/_ext/1472/TempDemo.o: ../TempDemo.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/TempDemo.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/TempDemo.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/TempDemo.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/TempDemo.o.d" -o ${OBJECTDIR}/_ext/1472/TempDemo.o ../TempDemo.c  
	
${OBJECTDIR}/_ext/1472/RangeDemo.o: ../RangeDemo.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/RangeDemo.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/RangeDemo.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/RangeDemo.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/RangeDemo.o.d" -o ${OBJECTDIR}/_ext/1472/RangeDemo.o ../RangeDemo.c  
	
${OBJECTDIR}/_ext/1472/LCD_ST7032.o: ../LCD_ST7032.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/LCD_ST7032.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/LCD_ST7032.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/LCD_ST7032.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/LCD_ST7032.o.d" -o ${OBJECTDIR}/_ext/1472/LCD_ST7032.o ../LCD_ST7032.c  
	
${OBJECTDIR}/_ext/1472/MAC_EEProm.o: ../MAC_EEProm.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/MAC_EEProm.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/MAC_EEProm.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/MAC_EEProm.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/MAC_EEProm.o.d" -o ${OBJECTDIR}/_ext/1472/MAC_EEProm.o ../MAC_EEProm.c  
	
${OBJECTDIR}/_ext/1472/SST_SerialFlash.o: ../SST_SerialFlash.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/SST_SerialFlash.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/SST_SerialFlash.o.d" -o ${OBJECTDIR}/_ext/1472/SST_SerialFlash.o ../SST_SerialFlash.c  
	
${OBJECTDIR}/_ext/1472/DemoCustom.o: ../DemoCustom.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/DemoCustom.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/DemoCustom.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/DemoCustom.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/DemoCustom.o.d" -o ${OBJECTDIR}/_ext/1472/DemoCustom.o ../DemoCustom.c  
	
${OBJECTDIR}/_ext/1472/rtcc.o: ../rtcc.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/rtcc.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/rtcc.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/rtcc.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1472/rtcc.o.d" -o ${OBJECTDIR}/_ext/1472/rtcc.o ../rtcc.c  
	
${OBJECTDIR}/_ext/1427073070/MSPI.o: ../WirelessProtocols/MSPI.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1427073070" 
	@${RM} ${OBJECTDIR}/_ext/1427073070/MSPI.o.d 
	@${RM} ${OBJECTDIR}/_ext/1427073070/MSPI.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1427073070/MSPI.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1427073070/MSPI.o.d" -o ${OBJECTDIR}/_ext/1427073070/MSPI.o ../WirelessProtocols/MSPI.c  
	
${OBJECTDIR}/_ext/1954962658/Delay.o: ../../../Microchip/TCPIP\ Stack/Delay.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1954962658" 
	@${RM} ${OBJECTDIR}/_ext/1954962658/Delay.o.d 
	@${RM} ${OBJECTDIR}/_ext/1954962658/Delay.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1954962658/Delay.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1954962658/Delay.o.d" -o ${OBJECTDIR}/_ext/1954962658/Delay.o "../../../Microchip/TCPIP Stack/Delay.c"  
	
${OBJECTDIR}/_ext/35256690/MiWi.o: ../../../Microchip/WirelessProtocols/MiWi/MiWi.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/35256690" 
	@${RM} ${OBJECTDIR}/_ext/35256690/MiWi.o.d 
	@${RM} ${OBJECTDIR}/_ext/35256690/MiWi.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/35256690/MiWi.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/35256690/MiWi.o.d" -o ${OBJECTDIR}/_ext/35256690/MiWi.o ../../../Microchip/WirelessProtocols/MiWi/MiWi.c  
	
${OBJECTDIR}/_ext/1109514802/P2P.o: ../../../Microchip/WirelessProtocols/P2P/P2P.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1109514802" 
	@${RM} ${OBJECTDIR}/_ext/1109514802/P2P.o.d 
	@${RM} ${OBJECTDIR}/_ext/1109514802/P2P.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1109514802/P2P.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1109514802/P2P.o.d" -o ${OBJECTDIR}/_ext/1109514802/P2P.o ../../../Microchip/WirelessProtocols/P2P/P2P.c  
	
${OBJECTDIR}/_ext/1427073070/NVM.o: ../WirelessProtocols/NVM.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1427073070" 
	@${RM} ${OBJECTDIR}/_ext/1427073070/NVM.o.d 
	@${RM} ${OBJECTDIR}/_ext/1427073070/NVM.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1427073070/NVM.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1427073070/NVM.o.d" -o ${OBJECTDIR}/_ext/1427073070/NVM.o ../WirelessProtocols/NVM.c  
	
${OBJECTDIR}/_ext/1427073070/SymbolTime.o: ../WirelessProtocols/SymbolTime.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1427073070" 
	@${RM} ${OBJECTDIR}/_ext/1427073070/SymbolTime.o.d 
	@${RM} ${OBJECTDIR}/_ext/1427073070/SymbolTime.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1427073070/SymbolTime.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1427073070/SymbolTime.o.d" -o ${OBJECTDIR}/_ext/1427073070/SymbolTime.o ../WirelessProtocols/SymbolTime.c  
	
${OBJECTDIR}/_ext/80596674/MiWiPRO.o: ../WirelessProtocols/MiWiPRO/MiWiPRO.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/80596674" 
	@${RM} ${OBJECTDIR}/_ext/80596674/MiWiPRO.o.d 
	@${RM} ${OBJECTDIR}/_ext/80596674/MiWiPRO.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/80596674/MiWiPRO.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/80596674/MiWiPRO.o.d" -o ${OBJECTDIR}/_ext/80596674/MiWiPRO.o ../WirelessProtocols/MiWiPRO/MiWiPRO.c  
	
${OBJECTDIR}/_ext/1427073070/Console.o: ../WirelessProtocols/Console.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1427073070" 
	@${RM} ${OBJECTDIR}/_ext/1427073070/Console.o.d 
	@${RM} ${OBJECTDIR}/_ext/1427073070/Console.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1427073070/Console.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1427073070/Console.o.d" -o ${OBJECTDIR}/_ext/1427073070/Console.o ../WirelessProtocols/Console.c  
	
${OBJECTDIR}/_ext/1931865268/MRF24J40.o: ../Transceivers/MRF24J40/MRF24J40.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1931865268" 
	@${RM} ${OBJECTDIR}/_ext/1931865268/MRF24J40.o.d 
	@${RM} ${OBJECTDIR}/_ext/1931865268/MRF24J40.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1931865268/MRF24J40.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1931865268/MRF24J40.o.d" -o ${OBJECTDIR}/_ext/1931865268/MRF24J40.o ../Transceivers/MRF24J40/MRF24J40.c  
	
${OBJECTDIR}/_ext/1127682237/security.o: ../../../Microchip/Transceivers/security.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1127682237" 
	@${RM} ${OBJECTDIR}/_ext/1127682237/security.o.d 
	@${RM} ${OBJECTDIR}/_ext/1127682237/security.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1127682237/security.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1127682237/security.o.d" -o ${OBJECTDIR}/_ext/1127682237/security.o ../../../Microchip/Transceivers/security.c  
	
${OBJECTDIR}/_ext/1697003801/MRF89XA.o: ../../../Microchip/Transceivers/MRF89XA/MRF89XA.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1697003801" 
	@${RM} ${OBJECTDIR}/_ext/1697003801/MRF89XA.o.d 
	@${RM} ${OBJECTDIR}/_ext/1697003801/MRF89XA.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1697003801/MRF89XA.o.d" $(SILENT) -rsi ${MP_CC_DIR}../ -c ${MP_CC} $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION) -DENABLE_CONSOLE -I".." -I"../WirelessProtocols" -I"../WirelessProtocols/MiWiPRO" -I"../Transceivers" -I"../Transceivers/MRF24J40" -I"../../../Microchip/Include" -I"../../../Microchip/Include/WirelessProtocols" -MMD -MF "${OBJECTDIR}/_ext/1697003801/MRF89XA.o.d" -o ${OBJECTDIR}/_ext/1697003801/MRF89XA.o ../../../Microchip/Transceivers/MRF89XA/MRF89XA.c  
	
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: link
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
dist/${CND_CONF}/${IMAGE_TYPE}/MiWiDemoBoard.${IMAGE_TYPE}.${OUTPUT_SUFFIX}: ${OBJECTFILES}  nbproject/Makefile-${CND_CONF}.mk    
	@${MKDIR} dist/${CND_CONF}/${IMAGE_TYPE} 
	${MP_CC} $(MP_EXTRA_LD_PRE)    -mprocessor=$(MP_PROCESSOR_OPTION)  -o dist/${CND_CONF}/${IMAGE_TYPE}/MiWiDemoBoard.${IMAGE_TYPE}.${OUTPUT_SUFFIX} ${OBJECTFILES_QUOTED_IF_SPACED}       -Wl,--defsym=__MPLAB_BUILD=1$(MP_EXTRA_LD_POST)$(MP_LINKER_FILE_OPTION),--defsym=__ICD2RAM=1,--defsym=__MPLAB_DEBUG=1,--defsym=__DEBUG=1,--defsym=_min_heap_size=4096,--defsym=_min_stack_size=1024,-Map="${DISTDIR}/${PROJECTNAME}.${IMAGE_TYPE}.map" 
else
dist/${CND_CONF}/${IMAGE_TYPE}/MiWiDemoBoard.${IMAGE_TYPE}.${OUTPUT_SUFFIX}: ${OBJECTFILES}  nbproject/Makefile-${CND_CONF}.mk   
	@${MKDIR} dist/${CND_CONF}/${IMAGE_TYPE} 
	${MP_CC} $(MP_EXTRA_LD_PRE)  -mprocessor=$(MP_PROCESSOR_OPTION)  -o dist/${CND_CONF}/${IMAGE_TYPE}/MiWiDemoBoard.${IMAGE_TYPE}.${DEBUGGABLE_SUFFIX} ${OBJECTFILES_QUOTED_IF_SPACED}       -Wl,--defsym=__MPLAB_BUILD=1$(MP_EXTRA_LD_POST)$(MP_LINKER_FILE_OPTION),--defsym=_min_heap_size=4096,--defsym=_min_stack_size=1024,-Map="${DISTDIR}/${PROJECTNAME}.${IMAGE_TYPE}.map"
	${MP_CC_DIR}\\pic32-bin2hex dist/${CND_CONF}/${IMAGE_TYPE}/MiWiDemoBoard.${IMAGE_TYPE}.${DEBUGGABLE_SUFFIX}  
endif


# Subprojects
.build-subprojects:


# Subprojects
.clean-subprojects:

# Clean Targets
.clean-conf: ${CLEAN_SUBPROJECTS}
	${RM} -r build/PIC32MX_WIRELESS_EVAL_BOARD
	${RM} -r dist/PIC32MX_WIRELESS_EVAL_BOARD

# Enable dependency checking
.dep.inc: .depcheck-impl

DEPFILES=$(shell mplabwildcard ${POSSIBLE_DEPFILES})
ifneq (${DEPFILES},)
include ${DEPFILES}
endif
