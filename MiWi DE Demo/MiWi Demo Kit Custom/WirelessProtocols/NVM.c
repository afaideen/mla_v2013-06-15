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

        #if defined(NVM_ASYNC_ENABLED)
        /* PHASE16.4 NVM ASYNC BEGIN */
        enum { NVM_ASYNC_IDLE, NVM_ASYNC_WAIT_READY, NVM_ASYNC_WREN,
               NVM_ASYNC_CHECK_WEL, NVM_ASYNC_WRITE, NVM_ASYNC_WAIT_PAGE,
               NVM_ASYNC_VERIFY };
        static BYTE nvmAsyncState;
        static BYTE nvmAsyncData[TOTAL_NVM_BYTES];
        static WORD nvmAsyncAddr, nvmAsyncRemaining, nvmAsyncOffset, nvmAsyncChunk;
        static DWORD nvmAsyncWaitStart;
        volatile DWORD nvmAsyncAccepted, nvmAsyncCompleted, nvmAsyncRejected, nvmAsyncFailed;
        volatile DWORD nvmAsyncBusyPolls, nvmAsyncPages, nvmAsyncFlushes;

        BOOL NVMAsyncBusy(void) { return nvmAsyncState != NVM_ASYNC_IDLE; }

        BOOL NVMAsyncSchedule(const BYTE *source, WORD addr, WORD count)
        {
            WORD i;
            if (NVMFaultActive() || NVMAsyncBusy() || !source || !count ||
                addr >= EEPROM_MAC_ADDR || count > (WORD)(EEPROM_MAC_ADDR - addr) ||
                count > (WORD)sizeof(nvmAsyncData))
            {
                ++nvmAsyncRejected;
                return FALSE;
            }
            for (i = 0; i < count; ++i) nvmAsyncData[i] = source[i];
            nvmAsyncAddr = addr;
            nvmAsyncRemaining = count;
            nvmAsyncOffset = 0;
            nvmAsyncWaitStart = (DWORD)_CP0_GET_COUNT();
            nvmAsyncState = NVM_ASYNC_WAIT_READY;
            ++nvmAsyncAccepted;
            return TRUE;
        }

        void NVMAsyncTask(void)
        {
            BYTE status;
            if (!NVMAsyncBusy()) return;
            if (NVMFaultActive()) goto failed;
            Delay10us(1);
            switch (nvmAsyncState)
            {
                case NVM_ASYNC_WAIT_READY:
                case NVM_ASYNC_WAIT_PAGE:
                    if (!NVMReadStatus(&status) || !NVMCheckBusy(status, nvmAsyncWaitStart))
                        goto failed;
                    if (status & 1) ++nvmAsyncBusyPolls;
                    else nvmAsyncState = (nvmAsyncState == NVM_ASYNC_WAIT_READY) ?
                        NVM_ASYNC_WREN : NVM_ASYNC_VERIFY;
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
                    if (!NVMWritePage(nvmAsyncData + nvmAsyncOffset, nvmAsyncAddr, nvmAsyncChunk))
                        goto failed;
                    nvmAsyncWaitStart = (DWORD)_CP0_GET_COUNT();
                    nvmAsyncState = NVM_ASYNC_WAIT_PAGE;
                    break;
                case NVM_ASYNC_VERIFY:
                    if (!NVMVerifyPage(nvmAsyncData + nvmAsyncOffset, nvmAsyncAddr, nvmAsyncChunk))
                        goto failed;
                    ++nvmAsyncPages;
                    nvmAsyncAddr += nvmAsyncChunk;
                    nvmAsyncOffset += nvmAsyncChunk;
                    nvmAsyncRemaining -= nvmAsyncChunk;
                    if (nvmAsyncRemaining) nvmAsyncState = NVM_ASYNC_WREN;
                    else { nvmAsyncState = NVM_ASYNC_IDLE; ++nvmAsyncCompleted; }
                    break;
            }
            return;
        failed:
            nvmAsyncState = NVM_ASYNC_IDLE;
            ++nvmAsyncFailed;
        }

        void NVMAsyncFlush(void)
        {
            if (NVMAsyncBusy()) ++nvmAsyncFlushes;
            while (NVMAsyncBusy()) NVMAsyncTask();
        }
        /* PHASE16.4 NVM ASYNC END */
        #endif

        BOOL NVMReadChecked(BYTE *dest, WORD addr, WORD count)
        {
            WORD chunk, i;
            if (!count) return !NVMFaultActive();
            #if defined(NVM_ASYNC_ENABLED)
                NVMAsyncFlush();
            #endif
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

        BOOL NVMWriteChecked(const BYTE *source, WORD addr, WORD count)
        {
            WORD chunk;
            if (!count) return !NVMFaultActive();
            #if defined(NVM_ASYNC_ENABLED)
                NVMAsyncFlush();
            #endif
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
            //WORD retval;
    
            if ((nextEEPosition + size) > TOTAL_NVM_BYTES)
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
            
            return result;
        }
        
    #endif 
 
    #endif 
 
 
 
#else
    extern char bogusVar;
    
#endif   
