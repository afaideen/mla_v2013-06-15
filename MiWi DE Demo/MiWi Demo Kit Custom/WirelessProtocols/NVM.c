/********************************************************************
* FileName:		NVM.c
* Dependencies: NVM.h
* Processor:	PIC18, PIC24, PIC32, dsPIC30, dsPIC33
*               tested with 18F4620, dsPIC33FJ256GP710	
* Complier:     Microchip C18 v3.04 or higher
*				Microchip C30 v2.03 or higher
*               Microchip C32 v1.02 or higher	
* Company:		Microchip Technology, Inc.
*
* Copyright � 2007-2010 Microchip Technology Inc.  All rights reserved.
*
* Microchip licenses to you the right to use, modify, copy and distribute 
* Software only when embedded on a Microchip microcontroller or digital 
* signal controller and used with a Microchip radio frequency transceiver, 
* which are integrated into your product or third party product (pursuant 
* to the terms in the accompanying license agreement).  
*
* You should refer to the license agreement accompanying this Software for 
* additional information regarding your rights and obligations.
*
* SOFTWARE AND DOCUMENTATION ARE PROVIDED �AS IS� WITHOUT WARRANTY OF ANY 
* KIND, EITHER EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION, ANY 
* WARRANTY OF MERCHANTABILITY, TITLE, NON-INFRINGEMENT AND FITNESS FOR A 
* PARTICULAR PURPOSE. IN NO EVENT SHALL MICROCHIP OR ITS LICENSORS BE 
* LIABLE OR OBLIGATED UNDER CONTRACT, NEGLIGENCE, STRICT LIABILITY, 
* CONTRIBUTION, BREACH OF WARRANTY, OR OTHER LEGAL EQUITABLE THEORY ANY 
* DIRECT OR INDIRECT DAMAGES OR EXPENSES INCLUDING BUT NOT LIMITED TO 
* ANY INCIDENTAL, SPECIAL, INDIRECT, PUNITIVE OR CONSEQUENTIAL DAMAGES, 
* LOST PROFITS OR LOST DATA, COST OF PROCUREMENT OF SUBSTITUTE GOODS, 
* TECHNOLOGY, SERVICES, OR ANY CLAIMS BY THIRD PARTIES (INCLUDING BUT 
* NOT LIMITED TO ANY DEFENSE THEREOF), OR OTHER SIMILAR COSTS.
*
*********************************************************************
* File Description:
*
*   This file access MAC EEPROM through SPI interface
*
* Change History:
*  Rev   Date         Author    Description
*  2.0   4/15/2009    yfy       MiMAC and MiApp revision
*  3.1   5/28/2010    yfy       MiWi DE 3.1
*  4.1   6/3/2011     yfy       MAL v2011-06
********************************************************************/

#include "SystemProfile.h"

#if defined(ENABLE_NVM)

    #include "WirelessProtocols/NVM.h"
    #include "WirelessProtocols/MSPI.h"
    #include "MSPI_EEPROM.h"
    #include "NVMAsync.h"
    #include "NVMFault.h"
    #if defined(NVM_FAULT_ENABLED)
        #include <cp0defs.h>
    #endif
    #include "WirelessProtocols/Console.h"
    #include "ConfigApp.h"
    #include "TCPIP Stack/Delay.h" //#include "TimeDelay.h"

    void SPIPut(BYTE v);
    BYTE SPIGet(void);
    
    extern void MacroNop(void);
      
    #if defined(USE_EXTERNAL_EEPROM) || defined(USE_DATA_EEPROM) || defined(USE_EXTERNAL_SPIFLASH)

        WORD        nvmMyPANID;
        WORD        nvmCurrentChannel;
        WORD        nvmConnMode;
        WORD        nvmConnectionTable;
        WORD        nvmOutFrameCounter;
      
        #if defined(PROTOCOL_MIWI)
            WORD        nvmMyShortAddress;
            WORD        nvmMyLongAddress;
            WORD        nvmMyParent;
            
            #ifdef NWK_ROLE_COORDINATOR
                WORD    nvmRoutingTable;
                WORD    nvmKnownCoordinators;
                WORD    nvmRole;
            #endif
        #endif
        
        #if defined(PROTOCOL_MIWI_PRO)
            WORD        nvmMyShortAddress;
            WORD        nvmMyLongAddress;
            WORD        nvmMyParent;
            WORD        nvmSecurity;            
            
            #ifdef NWK_ROLE_COORDINATOR
                WORD    nvmRoutingTable;
                WORD    nvmNeighborRoutingTable;
                WORD    nvmFamilyTree;
                WORD    nvmRole;
            #endif
        #endif
        
    #else
        
        ROM BYTE filler[ERASE_BLOCK_SIZE] = {0x00};
        
        ROM WORD_VAL            nvmMyPANID;
        ROM BYTE                nvmCurrentChannel;
        ROM BYTE                nvmConnMode;
        ROM CONNECTION_ENTRY    nvmConnectionTable[CONNECTION_SIZE];
        ROM DWORD_VAL           nvmOutFrameCounter;               
        
        #if defined(PROTOCOL_MIWI)
            
            ROM WORD_VAL        nvmMyShortAddress;
            ROM BYTE            nvmMyParent;
            
            #if defined(NWK_ROLE_COORDINATOR)
                ROM BYTE        nvmRoutingTable[8];
                ROM BYTE        nvmKnownCoordinators;
                ROM BYTE        nvmRole;
            #endif

        #endif
        
        #if defined(PROTOCOL_MIWI_PRO)
            
            ROM WORD_VAL        nvmMyShortAddress;
            ROM BYTE            nvmMyParent;
            
            #if defined(NWK_ROLE_COORDINATOR)
                ROM BYTE        nvmRoutingTable[NUM_COORDINATOR/8];
                ROM BYTE        nvmNeighborRoutingTable[NUM_COORDINATOR][NUM_COORDINATOR/8];
                ROM BYTE        nvmFamilyTree[NUM_COORDINATOR];
                ROM BYTE        nvmRole;
            #endif
            
        #endif
        
        ROM BYTE filler2[ERASE_BLOCK_SIZE] = {0x00};
    #endif
    
    #if defined(USE_EXTERNAL_EEPROM)
        #if defined(EEPROM_SHARE_SPI)
        
            #define EESPIPut( x )       SPIPut( x )
            #define EESPIGet()          SPIGet()
            
        #else
            void SPIPut2(BYTE);
            BYTE SPIGet2(void);
            
            #define EESPIPut( x )       SPIPut2( x )
            #define EESPIGet()          SPIGet2()
  
        #endif
    #endif
    
    
    #if defined(USE_EXTERNAL_EEPROM)

        #if defined(__PIC32MX__) && defined(WIRELESS_EVAL_BOARD) && defined(HARDWARE_SPI) && defined(MRF24J40) && defined(EEPROM_SHARE_SPI)
        /* PHASE16 EEPROM NVM BEGIN */
        /* Foreground only; each command releases CS and restores IRQ ownership.
         * No retries after uncertain writes. Sticky until explicit reset/service. */
        #define NVM_WIP_TIMEOUT_TICKS ((DWORD)(CLOCK_FREQ / 2UL / 50UL))
        volatile BYTE nvmFaultCode;
        volatile DWORD nvmFaults;
        static BYTE nvmReadBuffer[NVM_PAGE_SIZE];

        BOOL NVMFaultActive(void) { return nvmFaultCode != NVM_FAULT_NONE; }
        static BOOL NVMFail(BYTE code)
        {
            if (!NVMFaultActive()) { nvmFaultCode = code; ++nvmFaults; }
            return FALSE;
        }

        static void NVMAddress(MSPI_EEPROM_TRANSACTION *t, BYTE opcode, WORD addr)
        {
            #if MCHP_EEPROM < MCHP_4KBIT
                MSPI_EepromTransfer(t, opcode, 0);
            #elif MCHP_EEPROM == MCHP_4KBIT
                MSPI_EepromTransfer(t, (BYTE)(opcode | ((addr > 0xFF) ? 0x08 : 0)), 0);
            #else
                MSPI_EepromTransfer(t, opcode, 0);
                MSPI_EepromTransfer(t, (BYTE)(addr >> 8), 0);
            #endif
            MSPI_EepromTransfer(t, (BYTE)addr, 0);
        }

        static BOOL NVMEnd(MSPI_EEPROM_TRANSACTION *t)
        {
            MSPI_EepromEnd(t);
            if (t->failed) return NVMFail(NVM_FAULT_SPI);
            return TRUE;
        }

        static BOOL NVMReadStatus(BYTE *status)
        {
            MSPI_EEPROM_TRANSACTION t;
            MSPI_EepromBegin(&t);
            MSPI_EepromTransfer(&t, SPI_RD_STATUS, 0);
            MSPI_EepromTransfer(&t, 0, status);
            return NVMEnd(&t);
        }

        static BOOL NVMCheckBusy(BYTE status, DWORD start)
        {
            if ((status & 1) &&
                (DWORD)((DWORD)_CP0_GET_COUNT() - start) >= NVM_WIP_TIMEOUT_TICKS)
                return NVMFail(NVM_FAULT_WIP);
            return TRUE;
        }

        static BOOL NVMWaitReady(void)
        {
            BYTE status;
            DWORD start = (DWORD)_CP0_GET_COUNT();
            do {
                Delay10us(1);
                if (!NVMReadStatus(&status) || !NVMCheckBusy(status, start)) return FALSE;
            } while (status & 1);
            return TRUE;
        }

        static BOOL NVMWriteEnable(void)
        {
            MSPI_EEPROM_TRANSACTION t;
            MSPI_EepromBegin(&t);
            MSPI_EepromTransfer(&t, SPI_EN_WRT, 0);
            return NVMEnd(&t);
        }

        static BOOL NVMCheckWEL(void)
        {
            BYTE status;
            if (!NVMReadStatus(&status)) return FALSE;
            if ((status & 3) != 2) return NVMFail(NVM_FAULT_WEL);
            return TRUE;
        }

        static BOOL NVMReadPage(WORD addr, WORD count)
        {
            MSPI_EEPROM_TRANSACTION t;
            WORD i;
            MSPI_EepromBegin(&t);
            NVMAddress(&t, SPI_READ, addr);
            for (i = 0; i < count && !t.failed; ++i)
                MSPI_EepromTransfer(&t, 0, &nvmReadBuffer[i]);
            return NVMEnd(&t);
        }

        static BOOL NVMWritePage(const BYTE *source, WORD addr, WORD count)
        {
            MSPI_EEPROM_TRANSACTION t;
            WORD i;
            #if defined(NVM_ASYNC_ENABLED)
            /* Keep the factory-protected upper quarter untouched even if BP is clear. */
            if (addr >= 192 || count > (WORD)(192-addr))
                return NVMFail(NVM_FAULT_JOURNAL);
            #endif
            MSPI_EepromBegin(&t);
            NVMAddress(&t, SPI_WRITE, addr);
            for (i = 0; i < count && !t.failed; ++i)
                MSPI_EepromTransfer(&t, source[i], 0);
            return NVMEnd(&t);
        }

        static BOOL NVMVerifyPage(const BYTE *source, WORD addr, WORD count)
        {
            WORD i;
            if (!NVMReadPage(addr, count)) return FALSE;
            for (i = 0; i < count; ++i)
                if (source[i] != nvmReadBuffer[i]) return NVMFail(NVM_FAULT_VERIFY);
            return TRUE;
        }

        static BOOL NVMRawRead(BYTE *dest, WORD addr, WORD count)
        {
            WORD chunk, i;
            if (!count) return !NVMFaultActive();
            if (NVMFaultActive() || !NVMWaitReady()) return FALSE;
            while (count)
            {
                chunk = (count > NVM_PAGE_SIZE) ? NVM_PAGE_SIZE : count;
                Delay10us(1);
                if (!NVMReadPage(addr, chunk)) return FALSE;
                /* Never publish a partially transferred page. */
                for (i = 0; i < chunk; ++i) *dest++ = nvmReadBuffer[i];
                addr += chunk;
                count -= chunk;
            }
            return TRUE;
        }

        static BOOL NVMRawWrite(const BYTE *source, WORD addr, WORD count)
        {
            WORD chunk;
            if (!count) return !NVMFaultActive();
            if (NVMFaultActive() || !NVMWaitReady()) return FALSE;
            while (count)
            {
                chunk = NVM_PAGE_SIZE - (addr & (NVM_PAGE_SIZE - 1));
                if (chunk > count) chunk = count;
                Delay10us(1);
                if (!NVMWriteEnable()) return FALSE;
                Delay10us(1);
                if (!NVMCheckWEL()) return FALSE;
                Delay10us(1);
                if (!NVMWritePage(source, addr, chunk) || !NVMWaitReady()) return FALSE;
                Delay10us(1);
                if (!NVMVerifyPage(source, addr, chunk)) return FALSE;
                source += chunk;
                addr += chunk;
                count -= chunk;
            }
            return TRUE;
        }

        #if defined(NVM_ASYNC_ENABLED)
        /* PHASE22 JOURNAL BEGIN
         * 0..69 table, 70..79 format marker, 80..111 scalar records.
         * 112..175 journal payload, 176..191 final 6 payload bytes + header.
         * 192..255 factory-protected: never issue a WRITE to these addresses.
         * Commit-page CRC16 covers its payload tail and metadata; CRC32 covers
         * all logical redo bytes. Home pages are replayed in full.
         */
        #if NVM_PAGE_SIZE != 16 || TOTAL_NVM_BYTES != 256 || EEPROM_MAC_ADDR != 250
            #error Phase 22 journal requires the 25AA02E48 EEPROM geometry
        #endif
        #define NVM_HOME_SIZE NVM_JOURNAL_HOME_SIZE
        #define NVM_TABLE_SIZE 70
        #define NVM_SCALAR_BASE 80
        #define NVM_JOURNAL_PAYLOAD 112
        #define NVM_JOURNAL_HEADER 176
        #define NVM_JOURNAL_PREFIX 64
        #define NVM_JOURNAL_RESET 0xFF
        /* High address bit tags a split redo. Two aligned table pages
         * cover any 14-byte parent slot, followed by both scalar pages. */
        #define NVM_JOIN_FLAG 0x80
        #define NVM_JOIN_HALF 32
        #define NVM_ENTRY_BYTES 14
        static const BYTE nvmFormatMarker[10] = {0x4D,0x49,0x57,0x49,0x32,0x32,0x01,0xA5,0x5A,0xC3};
        static BYTE nvmJournalData[NVM_HOME_SIZE];
        static BYTE nvmJournalHeader[NVM_PAGE_SIZE];
        static const BYTE nvmJournalClear[NVM_PAGE_SIZE] = {0};
        static BOOL nvmJournalReady;
        volatile DWORD nvmJournalRecovered, nvmJournalFormats;

        static DWORD NVMJournalCRC(const BYTE *p, WORD len)
        {
            DWORD crc = 0xFFFFFFFFUL;
            BYTE bit;
            while (len--)
            {
                crc ^= *p++;
                for (bit = 0; bit < 8; ++bit)
                    crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320UL : 0);
            }
            return crc ^ 0xFFFFFFFFUL;
        }

        static void NVMJournalPut32(BYTE *p, DWORD v)
        {
            BYTE i;
            for (i = 0; i < 4; ++i) { p[i] = (BYTE)v; v >>= 8; }
        }

        static DWORD NVMJournalGet32(const BYTE *p)
        {
            return (DWORD)p[0] | ((DWORD)p[1] << 8) |
                   ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24);
        }

        static BOOL NVMJournalRange(WORD addr, WORD count)
        {
            if (!count) return FALSE;
            if (addr < NVM_TABLE_SIZE)
                return count <= (WORD)(NVM_TABLE_SIZE-addr);
            return addr >= NVM_SCALAR_BASE && addr < NVM_HOME_SIZE &&
                   count <= (WORD)(NVM_HOME_SIZE-addr);
        }

        static void NVMJournalMarker(BYTE *p)
        {
            BYTE i;
            for (i = 0; i < sizeof(nvmFormatMarker); ++i) p[i] = nvmFormatMarker[i];
        }

        static void NVMJournalMakeHeader(WORD addr, WORD count)
        {
            WORD i;
            DWORD crc;
            for (i = 0; i < 6; ++i)
                nvmJournalHeader[i] = (count != NVM_JOURNAL_RESET && count > NVM_JOURNAL_PREFIX+i) ?
                    nvmJournalData[NVM_JOURNAL_PREFIX+i] : 0;
            nvmJournalHeader[6] = 0xC2;
            nvmJournalHeader[7] = 0x22;
            nvmJournalHeader[8] = (BYTE)addr;
            nvmJournalHeader[9] = (BYTE)count;
            NVMJournalPut32(nvmJournalHeader+10, NVMJournalCRC(nvmJournalData,
                count == NVM_JOURNAL_RESET ? NVM_HOME_SIZE : count));
            crc = NVMJournalCRC(nvmJournalHeader, 14);
            nvmJournalHeader[14] = (BYTE)crc;
            nvmJournalHeader[15] = (BYTE)(crc >> 8);
        }

        static BOOL NVMJournalHeaderValid(void)
        {
            DWORD crc = NVMJournalCRC(nvmJournalHeader,14);
            return nvmJournalHeader[6] == 0xC2 && nvmJournalHeader[7] == 0x22 &&
                   nvmJournalHeader[14] == (BYTE)crc && nvmJournalHeader[15] == (BYTE)(crc >> 8);
        }

        static void NVMJournalBlank(void)
        {
            WORD i;
            for (i = 0; i < NVM_HOME_SIZE; ++i) nvmJournalData[i] = 0xFF;
            NVMJournalMarker(nvmJournalData+NVM_TABLE_SIZE);
        }

        /* Caller has recovered any old transaction or is formatting an unmarked
         * legacy layout. A reset is itself a redo transaction with implicit data. */
        static BOOL NVMJournalResetRaw(void)
        {
            NVMJournalBlank();
            NVMJournalMakeHeader(0, NVM_JOURNAL_RESET);
            if (!NVMRawWrite(nvmJournalHeader, NVM_JOURNAL_HEADER, NVM_PAGE_SIZE) ||
                !NVMRawWrite(nvmJournalData, 0, NVM_HOME_SIZE) ||
                !NVMRawWrite(nvmJournalClear, NVM_JOURNAL_HEADER, NVM_PAGE_SIZE))
                return FALSE;
            return TRUE;
        }

        static BOOL NVMJournalRecover(void)
        {
            WORD addr, count, prefix, i, homeCount;
            BYTE marker[10];
            BOOL split = FALSE;
            nvmJournalReady = FALSE;
            if (!NVMRawRead(nvmJournalHeader, NVM_JOURNAL_HEADER, NVM_PAGE_SIZE))
                return FALSE;
            if (NVMJournalHeaderValid())
            {
                addr = nvmJournalHeader[8];
                count = nvmJournalHeader[9];
                if (count == NVM_JOURNAL_RESET && addr == 0)
                {
                    NVMJournalBlank();
                    count = homeCount = NVM_HOME_SIZE;
                }
                else
                {
                    if (addr & NVM_JOIN_FLAG)
                    {
                        split = TRUE;
                        addr &= ~NVM_JOIN_FLAG;
                        if (count != 2*NVM_JOIN_HALF || addr > NVM_SCALAR_BASE-NVM_JOIN_HALF ||
                            (addr & (NVM_PAGE_SIZE-1)))
                            return NVMFail(NVM_FAULT_JOURNAL);
                    }
                    else if (!NVMJournalRange(addr,count) || (addr & (NVM_PAGE_SIZE-1)) ||
                        count > NVM_TABLE_SIZE ||
                        ((count & (NVM_PAGE_SIZE-1)) && addr+count != NVM_TABLE_SIZE))
                        return NVMFail(NVM_FAULT_JOURNAL);
                    homeCount = (count+NVM_PAGE_SIZE-1) & ~(NVM_PAGE_SIZE-1);
                    prefix = count > NVM_JOURNAL_PREFIX ? NVM_JOURNAL_PREFIX : count;
                    if (!NVMRawRead(nvmJournalData, NVM_JOURNAL_PAYLOAD, prefix))
                        return FALSE;
                    for (i = prefix; i < count; ++i) nvmJournalData[i] = nvmJournalHeader[i-prefix];
                    if (homeCount != count) NVMJournalMarker(nvmJournalData+count);
                }
                if (NVMJournalGet32(nvmJournalHeader+10) != NVMJournalCRC(nvmJournalData,count))
                    return NVMFail(NVM_FAULT_JOURNAL);
                if (split && !NVMRawWrite(nvmJournalData+NVM_JOIN_HALF,NVM_SCALAR_BASE,NVM_JOIN_HALF))
                    return FALSE;
                if (!NVMRawWrite(nvmJournalData,addr,split ? NVM_JOIN_HALF : homeCount) ||
                    !NVMRawWrite(nvmJournalClear,NVM_JOURNAL_HEADER,NVM_PAGE_SIZE))
                    return FALSE;
                ++nvmJournalRecovered;
            }
            /* Legacy layout is deliberately not interpreted as the new schema. */
            if (!NVMRawRead(marker,NVM_TABLE_SIZE,sizeof(marker))) return FALSE;
            for (i = 0; i < sizeof(marker); ++i)
                if (marker[i] != nvmFormatMarker[i]) break;
            if (i != sizeof(marker))
            {
                if (!NVMJournalResetRaw()) return FALSE;
                ++nvmJournalFormats;
            }
            nvmJournalReady = TRUE;
            return TRUE;
        }

        /* PHASE16.4 NVM ASYNC BEGIN */
        enum { NVM_ASYNC_IDLE, NVM_ASYNC_WAIT_READY, NVM_ASYNC_PREPARE,
               NVM_ASYNC_WREN, NVM_ASYNC_CHECK_WEL, NVM_ASYNC_WRITE,
               NVM_ASYNC_WAIT_PAGE, NVM_ASYNC_VERIFY };
        enum { NVM_STAGE_PAYLOAD, NVM_STAGE_COMMIT, NVM_STAGE_HOME, NVM_STAGE_SCALARS, NVM_STAGE_CLEAR };
        static BYTE nvmAsyncState, nvmJournalStage;
        static BYTE nvmAsyncData[NVM_HOME_SIZE];
        static WORD nvmRequestAddr, nvmRequestCount, nvmHomeAddr, nvmHomeCount, nvmPrepareOffset, nvmRedoCount;
        static WORD nvmAsyncAddr, nvmAsyncRemaining, nvmAsyncOffset, nvmAsyncChunk;
        static const BYTE *nvmAsyncBuffer;
        static BOOL nvmAsyncPublic, nvmSplitJoin;
        static DWORD nvmAsyncWaitStart;
        volatile DWORD nvmAsyncAccepted, nvmAsyncCompleted, nvmAsyncRejected, nvmAsyncFailed;
        volatile DWORD nvmAsyncBusyPolls, nvmAsyncPages, nvmAsyncFlushes;

        BOOL NVMAsyncBusy(void) { return nvmAsyncState != NVM_ASYNC_IDLE; }

        static BOOL NVMJournalStart(const BYTE *source, WORD addr, WORD count, BOOL publicJob)
        {
            WORD i;
            if (NVMFaultActive() || NVMAsyncBusy() || !nvmJournalReady ||
                !source || !NVMJournalRange(addr, count))
                return FALSE;
            for (i = 0; i < count; ++i) nvmAsyncData[i] = source[i];
            nvmRequestAddr = addr;
            nvmRequestCount = count;
            nvmHomeAddr = addr & ~(NVM_PAGE_SIZE-1);
            nvmHomeCount = ((addr + count + NVM_PAGE_SIZE-1) & ~(NVM_PAGE_SIZE-1)) - nvmHomeAddr;
            nvmRedoCount = nvmHomeCount;
            if (nvmHomeAddr < NVM_TABLE_SIZE && nvmHomeAddr+nvmHomeCount > NVM_TABLE_SIZE)
                nvmRedoCount = NVM_TABLE_SIZE-nvmHomeAddr;
            nvmPrepareOffset = 0;
            nvmSplitJoin = FALSE;
            nvmAsyncPublic = publicJob;
            nvmAsyncWaitStart = (DWORD)_CP0_GET_COUNT();
            nvmAsyncState = NVM_ASYNC_WAIT_READY;
            return TRUE;
        }

        BOOL NVMAsyncSchedule(const BYTE *source, WORD addr, WORD count)
        {
            if (!NVMJournalStart(source, addr, count, TRUE))
            {
                ++nvmAsyncRejected;
                return FALSE;
            }
            ++nvmAsyncAccepted;
            return TRUE;
        }

        BOOL NVMAsyncScheduleJoin(BYTE slot, const BYTE *entry, const NVM_JOIN_STATE *state)
        {
            WORD i;
            if (!state || sizeof(*state) != 30 || slot >= NVM_TABLE_SIZE/NVM_ENTRY_BYTES ||
                !NVMAsyncSchedule(entry, slot*NVM_ENTRY_BYTES, NVM_ENTRY_BYTES))
                return FALSE;
            for (i = 0; i < sizeof(*state); ++i)
                nvmAsyncData[NVM_JOIN_HALF+i] = ((const BYTE *)state)[i];
            nvmSplitJoin = TRUE;
            nvmHomeCount = nvmRedoCount = 2*NVM_JOIN_HALF;
            return TRUE;
        }

        static void NVMJournalStage(BYTE stage, const BYTE *buffer, WORD addr, WORD count)
        {
            nvmJournalStage = stage;
            nvmAsyncBuffer = buffer;
            nvmAsyncAddr = addr;
            nvmAsyncRemaining = count;
            nvmAsyncOffset = 0;
            nvmAsyncState = NVM_ASYNC_WREN;
        }

        void NVMAsyncTask(void)
        {
            BYTE status;
            WORD i;
            if (!NVMAsyncBusy()) return;
            if (NVMFaultActive()) goto failed;
            Delay10us(1);
            switch (nvmAsyncState)
            {
                case NVM_ASYNC_WAIT_READY:
                case NVM_ASYNC_WAIT_PAGE:
                    if (!NVMReadStatus(&status) || !NVMCheckBusy(status, nvmAsyncWaitStart))
                        goto failed;
                    if (status & 1) { if (nvmAsyncPublic) ++nvmAsyncBusyPolls; }
                    else nvmAsyncState = (nvmAsyncState == NVM_ASYNC_WAIT_READY) ?
                        NVM_ASYNC_PREPARE : NVM_ASYNC_VERIFY;
                    break;
                case NVM_ASYNC_PREPARE:
                    if (!NVMReadPage((nvmSplitJoin && nvmPrepareOffset >= NVM_JOIN_HALF) ?
                        NVM_SCALAR_BASE+nvmPrepareOffset-NVM_JOIN_HALF :
                        nvmHomeAddr+nvmPrepareOffset, NVM_PAGE_SIZE))
                        goto failed;
                    for (i = 0; i < NVM_PAGE_SIZE; ++i)
                        nvmJournalData[nvmPrepareOffset+i] = nvmReadBuffer[i];
                    nvmPrepareOffset += NVM_PAGE_SIZE;
                    if (nvmPrepareOffset == nvmHomeCount)
                    {
                        for (i = 0; i < nvmRequestCount; ++i)
                            nvmJournalData[nvmRequestAddr-nvmHomeAddr+i] = nvmAsyncData[i];
                        if (nvmRedoCount != nvmHomeCount)
                            NVMJournalMarker(nvmJournalData+nvmRedoCount);
                        if (nvmSplitJoin)
                        {
                            for (i = 0; i < sizeof(NVM_JOIN_STATE); ++i)
                                if (i < 4 || i >= 8)
                                    nvmJournalData[NVM_JOIN_HALF+i] = nvmAsyncData[NVM_JOIN_HALF+i];
                        }
                        NVMJournalMakeHeader(nvmHomeAddr | (nvmSplitJoin ? NVM_JOIN_FLAG : 0), nvmRedoCount);
                        NVMJournalStage(NVM_STAGE_PAYLOAD, nvmJournalData,
                            NVM_JOURNAL_PAYLOAD, nvmRedoCount > NVM_JOURNAL_PREFIX ?
                            NVM_JOURNAL_PREFIX : nvmRedoCount);
                    }
                    break;
                case NVM_ASYNC_WREN:
                    if (!NVMWriteEnable()) goto failed;
                    nvmAsyncState = NVM_ASYNC_CHECK_WEL;
                    break;
                case NVM_ASYNC_CHECK_WEL:
                    if (!NVMCheckWEL()) goto failed;
                    nvmAsyncState = NVM_ASYNC_WRITE;
                    break;
                case NVM_ASYNC_WRITE:
                    nvmAsyncChunk = NVM_PAGE_SIZE - (nvmAsyncAddr & (NVM_PAGE_SIZE - 1));
                    if (nvmAsyncChunk > nvmAsyncRemaining) nvmAsyncChunk = nvmAsyncRemaining;
                    if (!NVMWritePage(nvmAsyncBuffer + nvmAsyncOffset, nvmAsyncAddr, nvmAsyncChunk))
                        goto failed;
                    nvmAsyncWaitStart = (DWORD)_CP0_GET_COUNT();
                    nvmAsyncState = NVM_ASYNC_WAIT_PAGE;
                    break;
                case NVM_ASYNC_VERIFY:
                    if (!NVMVerifyPage(nvmAsyncBuffer + nvmAsyncOffset, nvmAsyncAddr, nvmAsyncChunk))
                        goto failed;
                    if (nvmAsyncPublic) ++nvmAsyncPages;
                    nvmAsyncAddr += nvmAsyncChunk;
                    nvmAsyncOffset += nvmAsyncChunk;
                    nvmAsyncRemaining -= nvmAsyncChunk;
                    if (nvmAsyncRemaining) nvmAsyncState = NVM_ASYNC_WREN;
                    else if (nvmJournalStage == NVM_STAGE_PAYLOAD)
                        NVMJournalStage(NVM_STAGE_COMMIT, nvmJournalHeader,
                                        NVM_JOURNAL_HEADER, NVM_PAGE_SIZE);
                    else if (nvmJournalStage == NVM_STAGE_COMMIT)
                        NVMJournalStage(NVM_STAGE_HOME, nvmJournalData, nvmHomeAddr,
                                        nvmSplitJoin ? NVM_JOIN_HALF : nvmHomeCount);
                    else if (nvmJournalStage == NVM_STAGE_HOME && nvmSplitJoin)
                        NVMJournalStage(NVM_STAGE_SCALARS, nvmJournalData+NVM_JOIN_HALF,
                                        NVM_SCALAR_BASE, NVM_JOIN_HALF);
                    else if (nvmJournalStage == NVM_STAGE_HOME || nvmJournalStage == NVM_STAGE_SCALARS)
                        NVMJournalStage(NVM_STAGE_CLEAR, nvmJournalClear,
                                        NVM_JOURNAL_HEADER, NVM_PAGE_SIZE);
                    else
                    {
                        nvmAsyncState = NVM_ASYNC_IDLE;
                        if (nvmAsyncPublic) ++nvmAsyncCompleted;
                    }
                    break;
            }
            return;
        failed:
            nvmAsyncState = NVM_ASYNC_IDLE;
            nvmJournalReady = FALSE;
            if (nvmAsyncPublic) ++nvmAsyncFailed;
        }

        void NVMAsyncFlush(void)
        {
            if (NVMAsyncBusy()) ++nvmAsyncFlushes;
            while (NVMAsyncBusy()) NVMAsyncTask();
        }
        BOOL NVMJournalFactoryReset(void)
        {
            NVMAsyncFlush();
            if (!nvmJournalReady || NVMFaultActive()) return NVMFail(NVM_FAULT_JOURNAL);
            nvmJournalReady = FALSE;
            if (!NVMJournalResetRaw()) return FALSE;
            nvmJournalReady = TRUE;
            return TRUE;
        }
        /* PHASE16.4 NVM ASYNC END */
        /* PHASE22 JOURNAL END */
        #endif

        BOOL NVMReadChecked(BYTE *dest, WORD addr, WORD count)
        {
            if (!count) return !NVMFaultActive();
            #if defined(NVM_ASYNC_ENABLED)
                NVMAsyncFlush();
                if (!dest || (!(nvmJournalReady && NVMJournalRange(addr, count)) &&
                    !(addr >= EEPROM_MAC_ADDR && addr < TOTAL_NVM_BYTES &&
                      count <= (WORD)(TOTAL_NVM_BYTES-addr))))
                    return NVMFail(NVM_FAULT_JOURNAL);
            #endif
            return NVMRawRead(dest, addr, count);
        }

        BOOL NVMWriteChecked(const BYTE *source, WORD addr, WORD count)
        {
            if (!count) return !NVMFaultActive();
            #if defined(NVM_ASYNC_ENABLED)
                NVMAsyncFlush();
                if (!NVMJournalStart(source, addr, count, FALSE))
                    return NVMFail(NVM_FAULT_JOURNAL);
                while (NVMAsyncBusy()) NVMAsyncTask();
                return !NVMFaultActive();
            #else
                return NVMRawWrite(source, addr, count);
            #endif
        }

        void NVMRead(BYTE *dest, WORD addr, WORD count)
        {
            (void)NVMReadChecked(dest, addr, count);
        }

        void NVMWrite(BYTE *source, WORD addr, WORD count)
        {
            (void)NVMWriteChecked(source, addr, count);
        }
        /* PHASE16 EEPROM NVM END */
        #else
        /*********************************************************************
        * Function:         void NVMRead(BYTE *dest, BYTE addr, BYTE count)
        *
        * PreCondition:     SPI port has been initialized
        *
        * Input:		    dest -  pointer to the buffer to hold the read data
        *                   addr -  starting address for the read
        *                   count - total number of bytes to be read
        *
        * Output:		    none
        *
        * Side Effects:	    none
        *
        * Overview:		    This function will read count byte of data starting
        *                   from address addr, and store the read data to the
        *                   buffer starting from *dest.
        *
        * Note:			    None
        ********************************************************************/        
    	void NVMRead(BYTE *dest, WORD addr, WORD count)
        {
            
            #if defined(__18CXX)
                BYTE oldGIEH = INTCONbits.GIEH;
                
                INTCONbits.GIEH = 0;
            #else
                BYTE oldRFIE = RFIE;
                
                RFIE = 0;
            #endif
            Delay10us(10);
            DelayMs(10);
            MAC_nCS = 0;
            
            #if MCHP_EEPROM < MCHP_4KBIT
                EESPIPut(SPI_READ);
                EESPIPut(addr);
            #elif MCHP_EEPROM == MCHP_4KBIT
                if( addr > 0xFF )
                {
                    EESPIPut(SPI_READ | 0x08);
                }
                else
                {
                    EESPIPut(SPI_READ);
                }
                EESPIPut(addr);
            #elif MCHP_EEPROM < MCHP_1MBIT
                EESPIPut(SPI_READ);
                EESPIPut(addr>>8);
                EESPIPut(addr);
            #endif
            
        	while( count > 0 )
            {
                *dest++ = EESPIGet();
                count--;
            }
            Delay10us(10);
            DelayMs(1);
            MAC_nCS = 1;
            
            #if defined(__18CXX)
                INTCONbits.GIEH = oldGIEH;
            #else
                RFIE = oldRFIE;
            #endif
        }

    	void NVMWrite(BYTE *source, WORD addr, WORD count)
        {
            BYTE PageCounter = 0;
            //BYTE i;
            
            #if defined(__18CXX)
                BYTE oldGIEH = INTCONbits.GIEH;   
                INTCONbits.GIEH = 0;
            #else
                BYTE oldRFIE = RFIE;
                RFIE = 0;
            #endif
           Delay10us(10);
           DelayMs(5);
           
EEPROM_NEXT_PAGE:
            do
            {
                MAC_nCS = 0;
                EESPIPut(SPI_RD_STATUS);
                PageCounter = EESPIGet();
                MAC_nCS = 1;
                MacroNop();
            } while(PageCounter & 0x01 );
    
            MAC_nCS = 0;
            EESPIPut(SPI_EN_WRT);
            MAC_nCS = 1;
            MacroNop();
            MAC_nCS = 0;
            #if MCHP_EEPROM < MCHP_4KBIT
                EESPIPut(SPI_WRITE);
                EESPIPut(addr);
            #elif MCHP_EEPROM == MCHP_4KBIT
                if( addr > 0xFF )
                {
                    EESPIPut(SPI_WRITE | 0x08);
                }
                else
                {
                    EESPIPut(SPI_WRITE);
                }
                EESPIPut(addr);
            #elif MCHP_EEPROM < MCHP_1MBIT
                EESPIPut(SPI_WRITE);
                EESPIPut(addr>>8);
                EESPIPut(addr);
            #endif
            PageCounter = 0;
        	while( count > 0 )
            {
                EESPIPut(*source++);
                count--;
                PageCounter++;
                if( ((addr + PageCounter) & (NVM_PAGE_SIZE-1)) == 0 )
                {
                    MAC_nCS = 1;
                    addr += PageCounter;
                    goto EEPROM_NEXT_PAGE;
                }
            }
            Delay10us(10);
            DelayMs(5);
            MAC_nCS = 1;
            
            #if defined(__18CXX)
                INTCONbits.GIEH = oldGIEH;
            #else
                RFIE = oldRFIE;
            #endif
            
        }
        #endif /* shared PIC32MX SPI1 */
    #endif
 
 
    #if defined(USE_PROGRAMMING_SPACE)
    	void NVMWrite(BYTE *src, ROM BYTE* dest, WORD count)
        {
            ROM char *pEraseBlock;
            static BYTE memBlock[ERASE_BLOCK_SIZE];
            BYTE *pMemBlock;
            BYTE writeIndex;
            BYTE writeStart;
            BYTE writeCount;
            BYTE oldGIEH;
            DWORD oldTBLPTR;
        
            #if defined(VERIFY_WRITE)
                while( memcmppgm2ram( src, (MEM_MODEL ROM void *)dest, count))
            #elif defined(CHECK_BEFORE_WRITE)
                if (memcmppgm2ram( src, (MEM_MODEL ROM void *)dest, count ))
            #endif
            {
                // First of all get nearest "left" erase block boundary
                pEraseBlock = (ROM char*)((long)dest & (long)(~(ERASE_BLOCK_SIZE-1)));
                writeStart = (BYTE)((BYTE)dest & (BYTE)(ERASE_BLOCK_SIZE-1));

                while( count )
                {
                    // Now read the entire erase block size into RAM.
                    NVMRead(memBlock, (far ROM void*)pEraseBlock, ERASE_BLOCK_SIZE);
                                
                    // Erase the block.
                    // Erase flash memory, enable write control.
                    EECON1 = 0x94;
                    
                    oldGIEH = INTCONbits.GIEH;
                    INTCONbits.GIEH = 0;
                    
                    #if defined(__18CXX) 
                        TBLPTR = (unsigned short long)pEraseBlock;
                    #endif

                    EECON2 = 0x55;
                    EECON2 = 0xaa;
                    EECON1bits.WR = 1;
                    MacroNop();
        
                    EECON1bits.WREN = 0;
        
                    oldTBLPTR = TBLPTR;

                    INTCONbits.GIEH = oldGIEH;
        
                    // Modify 64-byte block of RAM buffer as per what is required.
                    pMemBlock = &memBlock[writeStart];
                    while( writeStart < ERASE_BLOCK_SIZE && count )
                    {
                        *pMemBlock++ = *src++;
        
                        count--;
                        writeStart++;
                    }
        
                    // After first block write, next start would start from 0.
                    writeStart = 0;
        
                    // Now write entire 64 byte block in one write block at a time.
                    writeIndex = ERASE_BLOCK_SIZE / WRITE_BLOCK_SIZE;
                    pMemBlock = memBlock;
                    while( writeIndex )
                    {
        
                        oldGIEH = INTCONbits.GIEH;
                        INTCONbits.GIEH = 0;
        
                        TBLPTR = oldTBLPTR;
        
                        // Load individual block
                        writeCount = WRITE_BLOCK_SIZE;
                        while( writeCount-- )
                        {
                            TABLAT = *pMemBlock++;
        
                            //TBLWTPOSTINC();
                            _asm tblwtpostinc _endasm
                        }
        
                        // Start the write process: reposition tblptr back into memory block that we want to write to.
                        #if defined(__18CXX) 
                            _asm tblrdpostdec _endasm
                        #endif
        
                        // Write flash memory, enable write control.
                        EECON1 = 0x84;
        
                        EECON2 = 0x55;
                        EECON2 = 0xaa;
                        EECON1bits.WR = 1;
                        MacroNop();
                        EECON1bits.WREN = 0;
        
                        // One less block to write
                        writeIndex--;
        
                        TBLPTR++;
        
                        oldTBLPTR = TBLPTR;

                        INTCONbits.GIEH = oldGIEH;
                    }
        
                    // Go back and do it all over again until we write all
                    // data bytes - this time the next block.
                    #if !defined(WIN32)
                        pEraseBlock += ERASE_BLOCK_SIZE;
                    #endif
                   
                }
            }
        }       
    #endif 
 
    #if defined(USE_DATA_EEPROM)
    
    	void NVMRead(BYTE *dest, WORD addr, WORD count)
        {
            while( count )
            {
                EEADRH = addr >> 8;
                EEADR = addr;
                EECON1bits.EEPGD = 0;
                EECON1bits.CFGS = 0;
                EECON1bits.RD = 1;   
                MacroNop();
                *dest++ = EEDATA;
                count--;
                addr++;
            }            
        }
        
    	void NVMWrite(BYTE *source, WORD addr, WORD count)
        {
            BYTE oldGIEH;
            
            while(count)
            {   
                EEADRH = addr >> 8;
                EEADR = addr;
                EEDATA = *source++;   
                EECON1bits.EEPGD = 0;
                EECON1bits.CFGS = 0;
                EECON1bits.WREN = 1;
                oldGIEH = INTCONbits.GIEH;
                INTCONbits.GIEH = 0; 
                EECON2 = 0x55;
                EECON2 = 0xAA;
                EECON1bits.WR = 1;
                INTCONbits.GIEH = oldGIEH;
                while(EECON1bits.WR) ;
                EECON1bits.WREN = 0;
                count--;
                addr++;
            }
        }
    #endif
 
    
    #if defined(USE_DATA_EEPROM) || defined(USE_EXTERNAL_EEPROM) || defined(USE_EXTERNAL_SPIFLASH)
        #if defined(USE_EXTERNAL_SPIFLASH)
        
            uint32_t nextFlashPosition = 0;  // Track next available SPI Flash position

            BOOL NVMalloc(WORD size, uint16_t *location) 
            {
                if ((nextFlashPosition + size) > TOTAL_NVM_BYTES) {
                    return FALSE;  // No space left in flash
                }
                *location = nextFlashPosition;  // Assign address in flash
                nextFlashPosition += size;  // Move pointer forward
                return TRUE;
            }
            BOOL NVMInit(void) {
                BOOL result = TRUE;

                nextFlashPosition = 0;  // Start from SPI flash base

                result &= NVMalloc(2, &nvmMyPANID);
                result &= NVMalloc(1, &nvmCurrentChannel);
                result &= NVMalloc(1, &nvmConnMode);
                result &= NVMalloc(sizeof(CONNECTION_ENTRY) * CONNECTION_SIZE, &nvmConnectionTable);
                result &= NVMalloc(4, &nvmOutFrameCounter);

                #if defined(PROTOCOL_MIWI)

                    result &= NVMalloc(2, &nvmMyShortAddress);
                    result &= NVMalloc(MY_ADDRESS_LENGTH, &nvmMyLongAddress);
                    result &= NVMalloc(1, &nvmMyParent);

                    #if defined(NWK_ROLE_COORDINATOR)
                        result &= NVMalloc(8, &nvmRoutingTable);
                        result &= NVMalloc(1, &nvmKnownCoordinators);
                        result &= NVMalloc(1, &nvmRole);
                    #endif
                #endif

                #if defined(PROTOCOL_MIWI_PRO)

                    result &= NVMalloc(2, &nvmMyShortAddress);
                    result &= NVMalloc(MY_ADDRESS_LENGTH, &nvmMyLongAddress);
                    result &= NVMalloc(1, &nvmMyParent);

                    #if defined(NWK_ROLE_COORDINATOR)
                        result &= NVMalloc((NUM_COORDINATOR/8), &nvmRoutingTable);
                        result &= NVMalloc(((WORD)NUM_COORDINATOR/8*(WORD)NUM_COORDINATOR), &nvmNeighborRoutingTable);
                        result &= NVMalloc(NUM_COORDINATOR, &nvmFamilyTree);
                        result &= NVMalloc(1, &nvmRole);
                    #endif
                #endif

                return result;
            }

        
        #else
    	WORD nextEEPosition;
        BOOL NVMalloc(WORD size, WORD *location)
        {
    
            #if defined(NVM_ASYNC_ENABLED)
            if (size > (WORD)(NVM_HOME_SIZE - nextEEPosition))
            #else
            if ((nextEEPosition + size) > TOTAL_NVM_BYTES)
            #endif
            {
                return FALSE;
            }
    
            *location = nextEEPosition;
            nextEEPosition += size;
            return TRUE;
        }
        
    
        BOOL NVMInit(void)
        {
            BOOL result = TRUE;
            #if defined(NVM_ASYNC_ENABLED)
                NVMAsyncFlush();
            #endif

            #if defined(NVM_FAULT_ENABLED)
                if (NVMFaultActive()) return FALSE;
            #endif
            #if defined(NVM_ASYNC_ENABLED)
                /* Table owns pages 0..4, with marker in the unused last 10 bytes.
                 * EUI is reconstructed from factory MAC; no duplicate RAM EUI
                 * is persisted. Non-target configurations retain legacy map. */
                #if !defined(ENABLE_NVM_MAC)
                    #error Phase 22 compact layout requires factory EUI
                #endif
                if (sizeof(CONNECTION_ENTRY)*CONNECTION_SIZE != NVM_TABLE_SIZE)
                    return NVMFail(NVM_FAULT_JOURNAL);
                nvmConnectionTable = 0;
                nvmMyLongAddress = 0xFFFF; /* not stored on this target */
                nextEEPosition = NVM_SCALAR_BASE;
                result &= NVMalloc(2,&nvmMyPANID);
                result &= NVMalloc(1,&nvmCurrentChannel);
                result &= NVMalloc(1,&nvmConnMode);
                result &= NVMalloc(4,&nvmOutFrameCounter);
                result &= NVMalloc(2,&nvmMyShortAddress);
                result &= NVMalloc(1,&nvmMyParent);
                result &= NVMalloc(1,&nvmSecurity);
                result &= NVMalloc(NUM_COORDINATOR/8,&nvmRoutingTable);
                result &= NVMalloc((WORD)NUM_COORDINATOR/8*(WORD)NUM_COORDINATOR,&nvmNeighborRoutingTable);
                result &= NVMalloc(NUM_COORDINATOR,&nvmFamilyTree);
                result &= NVMalloc(1,&nvmRole);
                if (!result || nextEEPosition > NVM_HOME_SIZE)
                    return NVMFail(NVM_FAULT_JOURNAL);
                if (!NVMJournalRecover()) return FALSE;
            #else
            nextEEPosition = 0;
            
            result &= NVMalloc(2, &nvmMyPANID);
            result &= NVMalloc(1, &nvmCurrentChannel);
            result &= NVMalloc(1, &nvmConnMode);
            result &= NVMalloc(sizeof(CONNECTION_ENTRY) * CONNECTION_SIZE, &nvmConnectionTable);
            result &= NVMalloc(4, &nvmOutFrameCounter);
            
            #if defined(PROTOCOL_MIWI)

                result &= NVMalloc(2, &nvmMyShortAddress);
                result &= NVMalloc(MY_ADDRESS_LENGTH, &nvmMyLongAddress);
                result &= NVMalloc(1, &nvmMyParent);
                
                #if defined(NWK_ROLE_COORDINATOR)
                    result &= NVMalloc(8, &nvmRoutingTable);
                    result &= NVMalloc(1, &nvmKnownCoordinators);
                    result &= NVMalloc(1, &nvmRole);
                #endif
            #endif
            
            #if defined(PROTOCOL_MIWI_PRO)

                result &= NVMalloc(2, &nvmMyShortAddress);
                result &= NVMalloc(MY_ADDRESS_LENGTH, &nvmMyLongAddress);
                result &= NVMalloc(1, &nvmMyParent);
                result &= NVMalloc(1, &nvmSecurity);
                
                #if defined(NWK_ROLE_COORDINATOR)
                    result &= NVMalloc((NUM_COORDINATOR/8), &nvmRoutingTable);
                    result &= NVMalloc(((WORD)NUM_COORDINATOR/8*(WORD)NUM_COORDINATOR), &nvmNeighborRoutingTable);
                    result &= NVMalloc(NUM_COORDINATOR, &nvmFamilyTree);
                    result &= NVMalloc(1, &nvmRole);
                #endif
            #endif
            
            #endif
            return result;
        }
        
    #endif 
 
    #endif 
 
 
 
#else
    extern char bogusVar;
    
#endif   
