/********************************************************************
* FileName:		MRF24J40.c
* Dependencies:    
* Processor:	PIC18, PIC24, PIC32, dsPIC30, dsPIC33
*               tested with 18F4620, dsPIC33FJ256GP710	
* Complier:     Microchip C18 v3.04 or higher
*				Microchip C30 v2.03 or higher	
*               Microchip C32 v1.02 or higher	
* Company:		Microchip Technology, Inc.
*
* Copyright and Disclaimer Notice
*
* Copyright © 2007-2010 Microchip Technology Inc.  All rights reserved.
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
* SOFTWARE AND DOCUMENTATION ARE PROVIDED ?AS IS? WITHOUT WARRANTY OF ANY 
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
*  This file provides transceiver driver functionality for MRF24J40 
*  IEEE 802.15.4 compatible 2.4GHz transceiver. The transceiver
*  driver interfaces are based on Microchip MAC strategy. The 
*  transceiver driver interfaces works with all Microchip wireless 
*  protocols
*
* Change History:
*  Rev   Date         Author    Description
*  1.0   2/15/2009    yfy       Initial revision
*  2.0   4/15/2009    yfy       MiMAC and MiApp revision
*  2.1   6/20/2009    yfy       Add LCD support
*  3.1   5/28/2010    yfy       MiWi DE 3.1
*  4.1   6/3/2011     yfy       MAL v2011-06
********************************************************************/
#include "SystemProfile.h"
//#include "../../Include/TimeDelay.h"
#include "TCPIP Stack/Delay.h"
void HandleInterruptFlags(void);
void InterruptHandling(void);
static void HandleMRF24J40RXInterrupt(void);
static void HandleMRF24J40TXInterrupt(void);
static void HandleMRF24J40SecurityInterrupt(void);
void HandleSecurity(void);

#if defined(MRF24J40)
    #define MAX_PAYLOAD_SIZE (RX_PACKET_SIZE - PROTOCOL_HEADER_SIZE - MY_ADDRESS_LENGTH - MY_ADDRESS_LENGTH - MIC_SIZE - 17)

    #include "Compiler.h"
    #include "GenericTypeDefs.h"
    #include "Transceivers/MCHP_MAC.h"
    #include "WirelessProtocols/MSPI.h"
    #include "Transceivers/MRF24J40/MRF24J40_IRQ.h"
    #include "Transceivers/Transceivers.h"
    #include "WirelessProtocols/Console.h"
    #include "WirelessProtocols/SymbolTime.h"
    #include "WirelessProtocols/NVM.h"
    #include "WirelessProtocols/NVMFault.h"
#if defined(__PIC32MX__)
    #include <cp0defs.h>
#endif

/* All radio SPI transfers are bounded on this PIC32MX board. */
#if defined(__PIC32MX__)
    static volatile MRF24J40_RX_STATS rxStats;
#endif
#if defined(__PIC32MX__) && defined(WIRELESS_EVAL_BOARD) && defined(HARDWARE_SPI)
    #define RADIO_SPI_GUARD 1
    #define MRF24J40_FAST_RX_ACTIVE MRF24J40_FAST_RX_SPI
    #define RADIO_SPI_TIMEOUT_TICKS ((DWORD)(CLOCK_FREQ / 2000000ul) * MRF24J40_SPI_TIMEOUT_US)
    static volatile BOOL radioSpiFault = FALSE;
    static BOOL radioConfigured = FALSE;
    static BYTE recoveryAttempts = 0;
    static DWORD recoveryLast = 0;
    static DWORD radioSpiCon, radioSpiBrg;
#if MRF24J40_SPI_FAULT_INJECTION
    volatile DWORD MRF24J40_DebugFaultAfter = 0;
#endif
    #define RADIO_SPI_FAILED() (radioSpiFault)
    /* PHASE16.6 IRQ COORDINATION BEGIN */
    /* INT2 is edge triggered; MRF24J40 IRQ can remain low. Acknowledge
     * one status snapshot per ISR, then re-pend only a bounded chain.
     * An empty/unhandled snapshot or exhausted chain defers to foreground. */
    #define RADIO_IRQ_TAIL_BUDGET 3u
    #define RADIO_IRQ_EMPTY_LIMIT 8u
    static volatile BYTE radioIrqEmptyRun;
    volatile DWORD radioIrqStuckFaults;
    static volatile BOOL radioIrqInHandler = FALSE;
    static volatile BYTE radioIrqTailChain;
    volatile DWORD radioIrqRestoreKicks;
    volatile DWORD radioIrqTailKicks;
    volatile DWORD radioIrqDeferred;
    volatile DWORD radioIrqEmptySnapshots;

    static __inline__ __attribute__((always_inline)) void RadioRestoreRFIE(BYTE saved)
    {
        if (radioSpiFault || !saved)
        {
            RFIE = 0;
            return;
        }
        /* Do not synthesize IRQs inside the ISR's register transactions.
         * Its tail owns the held-low check; preserve any genuine edge. */
        if (!radioIrqInHandler && !RFIF && RF_INT_PIN == 0)
        {
            radioIrqTailChain = 0;
            ++radioIrqRestoreKicks;
            RFIF = 1;
        }
        RFIE = 1;
    }

    void MRF24J40_RestoreInterrupt(BYTE saved)
    {
        /* Caller owns the masked interval and both CS pins are high. */
        RadioRestoreRFIE(saved);
    }

    static void RadioIrqPoll(void)
    {
        BYTE saved;
        /* Foreground fallback, never override a disabled/faulted INT2. */
        if (radioSpiFault || !RFIE || RFIF || RF_INT_PIN != 0) return;
        saved = RFIE;
        RFIE = 0;
        RadioRestoreRFIE(saved);
    }

    static void RadioIrqFinish(BOOL handled)
    {
        radioIrqInHandler = FALSE;
        if (radioSpiFault || !RFIE) return;
        if (RF_INT_PIN != 0)
        {
            radioIrqTailChain = 0;
            radioIrqEmptyRun = 0;
            return;
        }
        if (handled) radioIrqEmptyRun = 0;
        /* A hardware edge is already pending; don't clear it. */
        if (RFIF) return;
        if (!handled)
        {
            ++radioIrqEmptySnapshots;
            ++radioIrqDeferred;
            /* Escalate repeated empty status snapshots on a continuously
             * asserted IRQ; genuine TX/RX/SEC progress resets the run. */
            if (++radioIrqEmptyRun >= RADIO_IRQ_EMPTY_LIMIT)
            {
                ++radioIrqStuckFaults;
                RFIE = 0;
                radioSpiFault = TRUE;
            }
            return;
        }
        if (radioIrqTailChain >= RADIO_IRQ_TAIL_BUDGET)
        {
            ++radioIrqDeferred;
            return;
        }
        ++radioIrqTailChain;
        ++radioIrqTailKicks;
        RFIF = 1;
    }
    /* PHASE16.6 IRQ COORDINATION END */
    #define RADIO_RESTORE_RFIE(v) RadioRestoreRFIE(v)
    #define RADIO_POLL_IRQ() RadioIrqPoll()
    static void RadioSpiLatchFault(void)
    {
        PHY_CS = 1;
        RFIE = 0;
        radioSpiFault = TRUE;
    }
    void MRF24J40_NotifySharedSpiFault(void)
    {
        RadioSpiLatchFault();
    }
    static __inline__ __attribute__((always_inline)) BOOL RadioSpiExchange(BYTE tx, BYTE *rx)
    {
        DWORD start = (DWORD)_CP0_GET_COUNT();
        if (radioSpiFault) return FALSE;
#if MRF24J40_SPI_FAULT_INJECTION
        /* One synthetic timeout BEFORE writing SPIBUF; recovery is real. */
        if (radioConfigured && MRF24J40_DebugFaultAfter && --MRF24J40_DebugFaultAfter == 0)
        {
            ++rxStats.spiRxTimeouts;
            RadioSpiLatchFault();
            return FALSE;
        }
#endif
        if (SPI1STATbits.SPIROV || SPI1STATbits.SPIRBF)
        {
            ++rxStats.spiOverflows;
            RadioSpiLatchFault();
            return FALSE;
        }
        while (!SPI1STATbits.SPITBE)
        {
            if ((DWORD)((DWORD)_CP0_GET_COUNT() - start) >= RADIO_SPI_TIMEOUT_TICKS)
            {
                ++rxStats.spiTxTimeouts;
                RadioSpiLatchFault();
                return FALSE;
            }
        }
        SPI1BUF = tx;
        while (!SPI1STATbits.SPIRBF)
        {
            if (SPI1STATbits.SPIROV)
            {
                ++rxStats.spiOverflows;
                RadioSpiLatchFault();
                return FALSE;
            }
            if ((DWORD)((DWORD)_CP0_GET_COUNT() - start) >= RADIO_SPI_TIMEOUT_TICKS)
            {
                ++rxStats.spiRxTimeouts;
                RadioSpiLatchFault();
                return FALSE;
            }
        }
        if (SPI1STATbits.SPIROV)
        {
            ++rxStats.spiOverflows;
            RadioSpiLatchFault();
            return FALSE;
        }
        *rx = (BYTE)SPI1BUF;
        return TRUE;
    }
    /* Never change EEPROM CS: it belongs to the EEPROM driver. */
    static __inline__ __attribute__((always_inline)) BOOL RadioSpiTransaction(
        BYTE first, BOOL longAddress, BYTE second, BYTE tx, BYTE *rx)
    {
        BYTE discard;
        BOOL ok;
        if (radioSpiFault) return FALSE;
        if (!RF_EEnCS)
        {
            ++rxStats.spiBusBusy;
            RadioSpiLatchFault();
            return FALSE;
        }
        PHY_CS = 0;
        ok = RadioSpiExchange(first, &discard);
        if (ok && longAddress) ok = RadioSpiExchange(second, &discard);
        if (ok) ok = RadioSpiExchange(tx, rx);
        PHY_CS = 1;
        return ok;
    }
    static __inline__ __attribute__((always_inline)) BOOL PHYReadLongOwned(WORD address, BYTE *value)
    {
        return RadioSpiTransaction((BYTE)(((address >> 3) & 0x7F) | 0x80),
            TRUE, (BYTE)((address << 5) & 0xE0), 0, value);
    }
#else
    #define RADIO_SPI_GUARD 0
    #define MRF24J40_FAST_RX_ACTIVE 0
    #define RADIO_SPI_FAILED() FALSE
    #define RADIO_RESTORE_RFIE(v) do { RFIE = (v); } while (0)
    #define RADIO_POLL_IRQ() do { if (RF_INT_PIN == 0) RFIF = 1; } while (0)
#endif
  
    /************************ VARIABLES ********************************/
    MACINIT_PARAM   MACInitParams;
    
    #if defined(__18CXX) || defined(__XC8)
        #define MIPS    (CLOCK_FREQ/4000000)
    #elif defined(__PIC24F__) || defined(__PIC24FK__) || defined(__PIC24H__) || defined(__dsPIC33F__)
        #define MIPS    (CLOCK_FREQ/2000000)
    #elif defined(__PIC32MX__) || defined(__PIC32MZ__)
        #define MIPS    (CLOCK_FREQ/1000000)   // PIC32 has various execution timing. Here assumes the best situation
//        #define MIPS (CLOCK_FREQ / PBCLK1_DIV / 1000000) //for PIC32MZ, use PBCLK1_DIV = 1
    #else
        #error "Unsupported MCU family. Please contact Microchip Technology for more support information"
    #endif
    
    #define FAILURE_COUNTER ((WORD)0x20 * MIPS)
    
    #ifdef ENABLE_SECURITY
        #if defined(__18CXX)
            #pragma romdata securityKey = 0x2E
        #endif
            ROM unsigned char mySecurityKey[16] = {SECURITY_KEY_00, SECURITY_KEY_01, SECURITY_KEY_02, SECURITY_KEY_03, SECURITY_KEY_04,
    	        SECURITY_KEY_05, SECURITY_KEY_06, SECURITY_KEY_07, SECURITY_KEY_08, SECURITY_KEY_09, SECURITY_KEY_10, SECURITY_KEY_11, 
    	        SECURITY_KEY_12, SECURITY_KEY_13, SECURITY_KEY_14, SECURITY_KEY_15}; // The 16-byte security key used in the 
    	                                                                             // security module. 
        #if defined(__18CXX)    	                                                                             
            #pragma romdata
        #endif
        ROM unsigned char mySecurityLevel = SECURITY_LEVEL;             // The security level used in the security module. 
                                                                        // The security level is defined in IEEE 802.15.4 specification
                                                                        // It can be from 1 to 7.
        ROM unsigned char myKeySequenceNumber = KEY_SEQUENCE_NUMBER;    // The sequence number of security key. Used to identify
                                                                        // the security key
    	
    	DWORD_VAL OutgoingFrameCounter;     
        
        BYTE tmpSourceLongAddress[MY_ADDRESS_LENGTH];
        DWORD_VAL tmpFrameCounter;  
        
        #include "WirelessProtocols/MCHP_API.h"
    #endif	
    
    #if defined(__18CXX)
        #pragma udata MAC_RX_BUFF
    #endif
	    struct
	    {
	        BYTE PayloadLen;
	        BYTE Payload[RX_PACKET_SIZE];
	    } RxBuffer[BANK_SIZE]; 
    #if defined(__18CXX)
        #pragma udata
    #endif
    BYTE BankIndex = 0xFF;
    /* ISR producer, foreground consumer. The claimed head remains owned
       until MiMAC_DiscardPacket releases it. */
    static volatile BYTE rxHead = 0, rxTail = 0, rxCount = 0;
#if defined(__PIC32MX__)
    #define RX_STAT_INC(field) (++rxStats.field)
    void MRF24J40_GetRxStats(MRF24J40_RX_STATS *stats)
    {
        BYTE savedRFIE;
        savedRFIE = RFIE;
        RFIE = 0;
        *stats = rxStats;
        stats->queued = rxCount;
        stats->spiFault = RADIO_SPI_FAILED();
        RADIO_RESTORE_RFIE(savedRFIE);
    }
#else
    #define RX_STAT_INC(field) ((void)0)
#endif
    
    BYTE IEEESeqNum;
    volatile WORD failureCounter = 0;
    BYTE MACCurrentChannel;
    
    WORD_VAL MAC_PANID;
    WORD_VAL myNetworkAddress;

    volatile MRF24J40_STATUS MRF24J40Status;
#if defined(__PIC32MX__)
    static volatile BYTE asyncTxResult = MRF_TX_IDLE;
    static MIWI_TICK asyncTxStart;

    /* One aligned PIC32MX word read captures validity and TXSTAT together.
     * A legacy send can finish before a previous async result is released. */
    #define MRF_TXSTAT_VALID 0x100u
    static volatile WORD syncTxSnapshot, asyncTxSnapshot;

    /* Preserve local errors in the same atomic sample as the status byte. */
    #define MRF_SAMPLE_SPI_FAULT 0x200u
    #define MRF_SAMPLE_TIMEOUT   0x400u
    #define MRF_TXNSTAT_MASK     0x01u
    #define MRF_CCAFAIL_MASK     0x20u

    static BOOL CopyTxSnapshot(WORD sample, MRF24J40_TX_SNAPSHOT *out)
    {
        out->txStatus = (BYTE)sample;
        out->retryCount = (BYTE)((sample >> 6) & 3u);
        return (sample & MRF_TXSTAT_VALID) != 0;
    }

    BOOL MRF24J40_GetTxSnapshot(BOOL async, MRF24J40_TX_SNAPSHOT *out)
    {
        if (!out) return FALSE;
        return CopyTxSnapshot(async ? asyncTxSnapshot : syncTxSnapshot, out);
    }

    MRF_MAC_RESULT MRF24J40_GetTxDiagnostics(BOOL async, MRF24J40_TX_SNAPSHOT *out)
    {
        WORD sample = async ? asyncTxSnapshot : syncTxSnapshot;
        MRF24J40_TX_SNAPSHOT local;
        if (!out) out = &local;
        if (!CopyTxSnapshot(sample, out))
        {
            if (sample == MRF_SAMPLE_SPI_FAULT) return MRF_MAC_SPI_FAULT;
            if (sample == MRF_SAMPLE_TIMEOUT) return MRF_MAC_TIMEOUT;
            return MRF_MAC_NO_SAMPLE;
        }
        if (!(out->txStatus & MRF_TXNSTAT_MASK)) return MRF_MAC_SUCCESS;
        if (out->txStatus & MRF_CCAFAIL_MASK) return MRF_MAC_CHANNEL_BUSY;
        /* Only TX_PENDING_ACK frames supply valid TXSTAT. A missing ACK
         * is inferred from retry exhaustion, never proof of parent loss. */
        if (out->retryCount == 3u) return MRF_MAC_NO_ACK_LIKELY;
        return MRF_MAC_UNKNOWN_FAILURE;
    }

    static void FailPendingAsyncSpi(void)
    {
        if (asyncTxResult == MRF_TX_PENDING)
        {
            asyncTxSnapshot = MRF_SAMPLE_SPI_FAULT;
            asyncTxResult = MRF_TX_FAILED;
        }
    }
#endif
#if defined(PIC32MZ_CURIOSITY_V2)
    void SPIPut2(BYTE v);
    BYTE SPIGet2(void);
#else
    void SPIPut(BYTE v);
    BYTE SPIGet(void);
#endif
    /*********************************************************************
     * void PHYSetLongRAMAddr(INPUT WORD address, INPUT BYTE value)
     *
     * Overview:        This function writes a value to a LONG RAM address
     *
     * PreCondition:    Communication port to the MRF24J40 initialized
     *
     * Input:           address - the address of the LONG RAM address
     *                      that you want to write to
     *                  value   - the value that you want to write to
     *                      that register
     *
     * Output:          None
     *
     * Side Effects:    The register value is changed
     *                  Interrupt from radio is turned off before accessing
     *                  the SPI and turned back on after accessing the SPI
     *
     ********************************************************************/
    void PHYSetLongRAMAddr(INPUT WORD address, INPUT BYTE value)
    {
#if RADIO_SPI_GUARD
        BYTE saved = RFIE, discard;
        RFIE = 0;
        (void)RadioSpiTransaction((BYTE)(((address >> 3) & 0x7F) | 0x80), TRUE,
            (BYTE)(((address << 5) & 0xE0) | 0x10), value, &discard);
        RADIO_RESTORE_RFIE(saved);
#else
        volatile BYTE tmpRFIE = RFIE;
        
        RFIE = 0;
        PHY_CS = 0;
        #if defined(PIC32MZ_CURIOSITY_V2)
        SPIPut2((((BYTE)(address>>3))&0x7F)|0x80);
        SPIPut2((((BYTE)(address<<5))&0xE0)|0x10);
        SPIPut2(value);
   
        #else
        SPIPut((((BYTE)(address>>3))&0x7F)|0x80);
        SPIPut((((BYTE)(address<<5))&0xE0)|0x10);
        SPIPut(value);

        #endif
        PHY_CS = 1;
        RADIO_RESTORE_RFIE(tmpRFIE);
#endif
    }
    
    /*********************************************************************
     * void PHYSetShortRAMAddr(INPUT BYTE address, INPUT BYTE value)
     *
     * Overview:        This function writes a value to a short RAM address
     *
     * PreCondition:    Communication port to the MRF24J40 initialized
     *
     * Input:           address - the address of the short RAM address
     *                      that you want to write to.  Should use the
     *                      WRITE_ThisAddress definition in the MRF24J40 
     *                      include file.
     *                  value   - the value that you want to write to
     *                      that register
     *
     * Output:          None
     *
     * Side Effects:    The register value is changed
     *                  Interrupt from radio is turned off before accessing
     *                  the SPI and turned back on after accessing the SPI
     *
     ********************************************************************/
    void PHYSetShortRAMAddr(INPUT BYTE address, INPUT BYTE value)
    {
#if RADIO_SPI_GUARD
        BYTE saved = RFIE, discard;
        RFIE = 0;
        (void)RadioSpiTransaction(address, FALSE, 0, value, &discard);
        RADIO_RESTORE_RFIE(saved);
#else
        volatile BYTE tmpRFIE = RFIE;
        
        RFIE = 0;
        PHY_CS = 0;     
#if defined(PIC32MZ_CURIOSITY_V2)
        SPIPut2(address);
        SPIPut2(value);
   
#else
        SPIPut(address);
        SPIPut(value);
   
#endif
        PHY_CS = 1;
        RADIO_RESTORE_RFIE(tmpRFIE);
#endif
    }
    
    /*********************************************************************
     * BYTE PHYGetShortRAMAddr(INPUT BYTE address)
     *
     * Overview:        This function reads a value from a short RAM address
     *
     * PreCondition:    Communication port to the MRF24J40 initialized
     *
     * Input:           address - the address of the short RAM address
     *                      that you want to read from.  Should use the
     *                      READ_ThisAddress definition in the MRF24J40 
     *                      include file.
     *
     * Output:          None
     *
     * Side Effects:    Interrupt from radio is turned off before accessing
     *                  the SPI and turned back on after accessing the SPI
     *
     ********************************************************************/
    BYTE PHYGetShortRAMAddr(INPUT BYTE address)
    {
#if RADIO_SPI_GUARD
        BYTE saved = RFIE, value = 0;
        RFIE = 0;
        (void)RadioSpiTransaction(address, FALSE, 0, 0, &value);
        RADIO_RESTORE_RFIE(saved);
        return value; /* legacy signature: check fault latch */
#else
        BYTE toReturn;
        volatile BYTE tmpRFIE = RFIE;
        
        RFIE = 0;
        PHY_CS = 0;
#if defined(PIC32MZ_CURIOSITY_V2)
        SPIPut2(address);
        toReturn = SPIGet2();
   
#else
        SPIPut(address);
        toReturn = SPIGet();
   
#endif
        PHY_CS = 1;
        RADIO_RESTORE_RFIE(tmpRFIE);
        
        return toReturn;
#endif
    }
    
    /*********************************************************************
     * BYTE PHYGetLongRAMAddr(INPUT WORD address)
     *
     * Overview:        This function reads a value from a long RAM address
     *
     * PreCondition:    Communication port to the MRF24J40 initialized
     *
     * Input:           address - the address of the long RAM address
     *                      that you want to read from.  
     *
     * Output:          the value read from the specified Long register
     *
     * Side Effects:    Interrupt from radio is turned off before accessing
     *                  the SPI and turned back on after accessing the SPI
     *
     ********************************************************************/
    BYTE PHYGetLongRAMAddr(INPUT WORD address)
    {
#if RADIO_SPI_GUARD
        BYTE saved = RFIE, value = 0;
        RFIE = 0;
        (void)PHYReadLongOwned(address, &value);
        RADIO_RESTORE_RFIE(saved);
        return value; /* legacy signature: check fault latch */
#else
        BYTE toReturn;
        volatile BYTE tmpRFIE = RFIE;
        
        RFIE = 0;
        PHY_CS = 0;
#if defined(PIC32MZ_CURIOSITY_V2)
        SPIPut2(((address>>3)&0x7F)|0x80);
        SPIPut2(((address<<5)&0xE0));
        toReturn = SPIGet2();   
#else   
        SPIPut(((address>>3)&0x7F)|0x80);
        SPIPut(((address<<5)&0xE0));
        toReturn = SPIGet();
#endif
        PHY_CS = 1;
        RADIO_RESTORE_RFIE(tmpRFIE);
        
        return toReturn;
#endif
    }

    BOOL InitMRF24J40(void)
    {
        BYTE i;
        WORD j;
        
        if (RADIO_SPI_FAILED()) return FALSE;
        // first perform a hardware reset
        PHY_RESETn = 0;
        for(j=0;j<(WORD)300;j++){}
    
        PHY_RESETn = 1;
        for(j=0;j<(WORD)300;j++){}
      
        /* do a soft reset */
        PHYSetShortRAMAddr(WRITE_SOFTRST,0x07);
        j = 1000;
        do
        {
            i = PHYGetShortRAMAddr(READ_SOFTRST);
            if (RADIO_SPI_FAILED() || --j == 0) return FALSE;
        }
        while((i&0x07) != (BYTE)0x00);   
    
        for(j=0;j<(WORD)1000;j++){}
     
        /* flush the RX fifo */
        PHYSetShortRAMAddr(WRITE_RXFLUSH,0x01);
        
        /* Program the short MAC Address, 0xffff */
        PHYSetShortRAMAddr(WRITE_SADRL,0xFF);
        PHYSetShortRAMAddr(WRITE_SADRH,0xFF);
        PHYSetShortRAMAddr(WRITE_PANIDL,0xFF);
        PHYSetShortRAMAddr(WRITE_PANIDH,0xFF);
        
        /* Program Long MAC Address*/
        for(i=0;i<(BYTE)8;i++)
        {
            PHYSetShortRAMAddr(WRITE_EADR0+i*2,MACInitParams.PAddress[i]);
        } 
        
        /* setup */
        PHYSetLongRAMAddr(RFCTRL2,0x80);
        
        #if defined(ENABLE_PA_LNA)
            #if defined(MRF24J40MB)
                // There are special MRF24J40 transceiver output power
                // setting for Microchip MRF24J40MB module.
                #if APPLICATION_SITE == EUROPE
                    // MRF24J40 output power set to be -14.9dB
                    PHYSetLongRAMAddr(RFCTRL3, 0x70);
                #else
                    // MRF24J40 output power set to be -1.9dB
                    PHYSetLongRAMAddr(RFCTRL3, 0x18);
                #endif
            #elif defined(MRF24J40MC)
                // MRF24J40 output power set to be -3.7dB for MRF24J40MB
                PHYSetLongRAMAddr(RFCTRL3, 0x28);
            #else
                // power level set to be 0dBm, must adjust according to
                // FCC/IC/ETSI requirement
                PHYSetLongRAMAddr(RFCTRL3,0x00);
            #endif
        #else
            // power level to be 0dBm
            PHYSetLongRAMAddr(RFCTRL3,0x00);
        #endif
        
        /* program RSSI ADC with 2.5 MHz clock */
        PHYSetLongRAMAddr(RFCTRL6,0x90);
        
        PHYSetLongRAMAddr(RFCTRL7,0x80);
        
        PHYSetLongRAMAddr(RFCTRL8,0x10); 
        
        PHYSetLongRAMAddr(SCLKDIV, 0x21);
    
        /* Program CCA mode using RSSI */
        PHYSetShortRAMAddr(WRITE_BBREG2,0x80);
        /* Enable the packet RSSI */
        PHYSetShortRAMAddr(WRITE_BBREG6,0x40);
        /* Program CCA, RSSI threshold values */
        PHYSetShortRAMAddr(WRITE_RSSITHCCA,0x60);
    
        #if defined(ENABLE_PA_LNA)
            
            #if defined(MRF24J40MC)
                PHYSetShortRAMAddr(WRITE_GPIODIR, 0x08); 
                PHYSetShortRAMAddr(WRITE_GPIO, 0x08);
            #endif
            PHYSetLongRAMAddr(TESTMODE, 0x0F);
            
        #endif
        
        PHYSetShortRAMAddr(WRITE_FFOEN, 0x98);
        PHYSetShortRAMAddr(WRITE_TXPEMISP, 0x95);
    
        // wait until the MRF24J40 in receive mode
        // ?? Wait for MRF24J40 to enter Receive Mode (Add timeout)
        j = 1000;
        do
        {
            i = PHYGetLongRAMAddr(RFSTATE);
            if (RADIO_SPI_FAILED() || --j == 0) 
            {
//                printf("? ERROR: MRF24J40 did not enter Receive Mode!\n");
                return FALSE;
            }
        }
        while((i&0xA0) != 0xA0);
        // ?? Enable Interrupts
        PHYSetShortRAMAddr(WRITE_INTMSK,0xE6);

        #ifdef ENABLE_INDIRECT_MESSAGE
            PHYSetShortRAMAddr(WRITE_ACKTMOUT, 0xB9);
        #endif
        
        // Make RF communication stable under extreme temperatures
        PHYSetLongRAMAddr(RFCTRL0, 0x03);
        PHYSetLongRAMAddr(RFCTRL1, 0x02);
        
        // 1??1?? Set Channel
        if (!MiMAC_SetChannel(MACCurrentChannel, 0)) {
            //printf("? ERROR: Failed to set channel %d\n", MACCurrentChannel);
            return FALSE;
        }
                    
        // Define TURBO_MODE if more bandwidth is required
        // to enable radio to operate to TX/RX maximum 
        // 625Kbps
        #ifdef TURBO_MODE
        
            PHYSetShortRAMAddr(WRITE_BBREG0, 0x01);
            PHYSetShortRAMAddr(WRITE_BBREG3, 0x38);
            PHYSetShortRAMAddr(WRITE_BBREG4, 0x5C);
            
            PHYSetShortRAMAddr(WRITE_RFCTL,0x04);
            PHYSetShortRAMAddr(WRITE_RFCTL,0x00);
    
        #endif          
        
        // 1??2?? Verify MRF24J40 is operational
//        if (PHYGetShortRAMAddr(READ_SOFTRST) & 0x07) {
//                //printf("? ERROR: MRF24J40 did not reset correctly!\n");
//                return FALSE;
//        }
        return !RADIO_SPI_FAILED();
    }
        
    volatile MRF24J40_IFREG flags;     
    volatile BOOL flags_bits_RF_RXIF = FALSE;
    volatile BOOL flags_bits_RF_TXIF = FALSE;
    volatile BOOL flags_bits_RF_SECIF = FALSE;
    void HandleInterruptFlags(void)
    {
        if (flags_bits_RF_TXIF)
        {
            flags_bits_RF_TXIF = FALSE;
            HandleMRF24J40TXInterrupt();
        }
    
//        if (flags_bits_RF_RXIF)
//        {
//            flags_bits_RF_RXIF = FALSE;
//            HandleMRF24J40RXInterrupt();
//        }
        
//        if (flags_bits_RF_SECIF)
//        {
//            flags_bits_RF_SECIF = FALSE;            
//            HandleMRF24J40SecurityInterrupt();  // Now safely executed
//
//		}

//#if defined(__18CXX)
//	    //check to see if the symbol timer overflowed
//            if(TMR_IF)
//            {
//                if(TMR_IE)
//                {
//                    /* there was a timer overflow */
//                    TMR_IF = 0;
//                    timerExtension1++;
//                    if(timerExtension1 == 0)
//                    {
//                        timerExtension2++;
//                    }
//                }
//            }
//
//            UserInterruptHandler();
//#endif
    }

    /************************************************************************************
     * Function:
     *      BOOL MiMAC_ReceivedPacket(void)
     *
     * Summary:
     *      This function check if a new packet has been received by the RF transceiver
     *
     * Description:        
     *      This is the primary MiMAC interface for the protocol layer to 
     *      check if a packet has been received by the RF transceiver. When a packet has
     *      been received, all information will be stored in the global variable 
     *      MACRxPacket in the format of MAC_RECEIVED_PACKET;
     *
     * PreCondition:    
     *      MiMAC initialization has been done. 
     *
     * Parameters: 
     *      None
     *
     * Returns: 
     *      A boolean to indicate if a packet has been received by the RF transceiver.
     *
     * Example:
     *      <code>
     *      if( TRUE == MiMAC_ReceivedPacket() )
     *      {
     *          // handle the raw data from RF transceiver
     * 
     *          // discard the current packet
     *          MiMAC_DiscardPacket();
     *      }
     *      </code>
     *
     * Remarks:    
     *      None
     *
     *****************************************************************************************/ 
    BOOL MiMAC_ReceivedPacket(void)
    {
        if (RADIO_SPI_FAILED()) return FALSE;
        
        
//        HandleInterruptFlags();
        //set the interrupt flag just in case the interrupt was missed
        RADIO_POLL_IRQ();
        
        //If the stack TX has been busy for a long time then
        //time out the TX because we may have missed the interrupt 
        //and don't want to lock up the stack forever
        if(MRF24J40Status.bits.TX_BUSY)
        {
            if(failureCounter >= FAILURE_COUNTER)
            {
                failureCounter = 0;
                MRF24J40Status.bits.TX_BUSY = 0;
            }
            else
            {
                failureCounter++;
            }
        }
  
        if (BankIndex < BANK_SIZE)
            return TRUE;
        if (rxCount != 0)
            BankIndex = rxHead;        
  
        //if(MRF24J40Status.bits.RX_BUFFERED == 1)
        if( BankIndex < BANK_SIZE )
        {
            BYTE addrMode;
            #ifndef TARGET_SMALL
                BOOL bIntraPAN = TRUE;
            
                if( (RxBuffer[BankIndex].Payload[0] & 0x40) == 0 )
                {
                    bIntraPAN = FALSE;   
                }
            #endif
            MACRxPacket.flags.Val = 0;
            MACRxPacket.altSourceAddress = FALSE;

            //Determine the start of the MAC payload
            addrMode = RxBuffer[BankIndex].Payload[1] & 0xCC;
            switch(addrMode)
            {
                case 0xC8: //short dest, long source
                    // for P2P only broadcast allows short destination address
                    if( RxBuffer[BankIndex].Payload[5] == 0xFF && RxBuffer[BankIndex].Payload[6] == 0xFF )
                    {
                        MACRxPacket.flags.bits.broadcast = 1;
                    }
                    MACRxPacket.flags.bits.sourcePrsnt = 1;
                    
                    #ifndef TARGET_SMALL
                        if( bIntraPAN ) // check if it is intraPAN
                    #endif
                    {
                        #ifndef TARGET_SMALL
                            MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[3];
                            MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[4];
                        #endif
                        MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[7]);
                        
                        MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 19;
                        MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[15]);   
                    }
                    #ifndef TARGET_SMALL
                        else
                        {
                            MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[7];
                            MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[8];
                            MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[9]);
                            MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 21;
                            MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[17]);
                        }
                    #endif

                    break;
                
                case 0xCC: // long dest, long source
                    MACRxPacket.flags.bits.sourcePrsnt = 1;
                    #ifndef TARGET_SMALL
                        if( bIntraPAN ) // check if it is intraPAN
                    #endif
                    {
                        //rxFrame.flags.bits.intraPAN = 1;
                        #ifndef TARGET_SMALL
                            MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[3];
                            MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[4];
                        #endif
                        MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[13]);
                        MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 25;
                        MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[21]);    
                    } 
                    #ifndef TARGET_SMALL
                        else
                        {
                            MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[13];
                            MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[14];
                            MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[15]);
                            MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 27;
                            MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[23]);
                        }
                    #endif
                    break;
                
                case 0x80:      // short source only. used in beacon
                    {
                        MACRxPacket.flags.bits.broadcast = 1;
                        MACRxPacket.flags.bits.sourcePrsnt = 1;
                        MACRxPacket.altSourceAddress = TRUE;
                        MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[3];
                        MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[4];
                        MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[5]);
                        MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 11;
                        MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[7]);
                    }
                    break;
                        
                case 0x88: // short dest, short source
                    {
                        if( RxBuffer[BankIndex].Payload[5] == 0xFF && RxBuffer[BankIndex].Payload[6] == 0xFF )
                        {
                            MACRxPacket.flags.bits.broadcast = 1;
                        }
                        MACRxPacket.flags.bits.sourcePrsnt = 1;
                        MACRxPacket.altSourceAddress = TRUE;
                        #ifndef TARGET_SMALL
                            if( bIntraPAN == FALSE )
                            {
                                MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[7];
                                MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[8];
                                MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[9]);
                                MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 15;
                                MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[11]);
                            }
                            else
                        #endif
                        {
                            MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[3];
                            MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[4];
                            MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[7]);
                            MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 13;
                            MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[9]);
                        }     
                    }
                    break;
                
                case 0x8C:  // long dest, short source
                    {
                        MACRxPacket.flags.bits.sourcePrsnt = 1;
                        MACRxPacket.altSourceAddress = TRUE;
                        #ifndef TARGET_SMALL
                            if( bIntraPAN ) // check if it is intraPAN
                        #endif
                        {
                            #ifndef TARGET_SMALL
                                MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[3];
                                MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[4];
                            #endif
                            MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[12]);
                            
                            MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 19;
                            MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[15]);   
                        }
                        #ifndef TARGET_SMALL
                            else
                            {
                                MACRxPacket.SourcePANID.v[0] = RxBuffer[BankIndex].Payload[12];
                                MACRxPacket.SourcePANID.v[1] = RxBuffer[BankIndex].Payload[13];
                                MACRxPacket.SourceAddress = &(RxBuffer[BankIndex].Payload[14]);
                                MACRxPacket.PayloadLen = RxBuffer[BankIndex].PayloadLen - 21;
                                MACRxPacket.Payload = &(RxBuffer[BankIndex].Payload[17]);
                            }
                        #endif
                    }
                    break;
 
                
                case 0x08: //dest-short, source-none
                    // all other addressing mode will not be supported in P2P
                default:
                    // not valid addressing mode or no addressing info
                    MiMAC_DiscardPacket();
                    return FALSE;             
            }  
            
            /* Reject an underflow from an invalid address header length. */
            if (MACRxPacket.PayloadLen > RxBuffer[BankIndex].PayloadLen)
            {
                MiMAC_DiscardPacket();
                return FALSE;
            }
            #ifdef ENABLE_SECURITY
                if( RxBuffer[BankIndex].Payload[0] & 0x08 )
                {
                    // if security is used, remove the security header and MIC from
                    // the payload size
                    switch(mySecurityLevel)
                    {
                        case 0x02:
                        case 0x05:
                            MACRxPacket.PayloadLen -= 21;
                            break;
                        case 0x03:
                        case 0x06:
                            MACRxPacket.PayloadLen -= 13;
                            break;
                        case 0x04:
                        case 0x07:
                            MACRxPacket.PayloadLen -= 9;
                            break;
                        case 0x01:
                            MACRxPacket.PayloadLen -= 5;
                            break;
                        default:
                            break;    
                    }
                    // remove the security header from the payload 
                    MACRxPacket.Payload = &(MACRxPacket.Payload[5]);
                    MACRxPacket.flags.bits.secEn = 1;
                }
            #else
                if( RxBuffer[BankIndex].Payload[0] & 0x08 )
                {
                    MiMAC_DiscardPacket();
                    return FALSE;
                }
            #endif
    
            if (MACRxPacket.PayloadLen > RxBuffer[BankIndex].PayloadLen)
            {
                MiMAC_DiscardPacket();
                return FALSE;
            }
            // check the frame type. Only the data and command frame type
            // are supported. Acknowledgement frame type is handled in 
            // MRF24J40 transceiver hardware.
            switch( RxBuffer[BankIndex].Payload[0] & 0x07 ) // check frame type
            {
                case 0x01:  // data frame
                    MACRxPacket.flags.bits.packetType = PACKET_TYPE_DATA;
                    break;
                case 0x03:  // command frame
                    MACRxPacket.flags.bits.packetType = PACKET_TYPE_COMMAND;
                    break;
                case 0x00:
                    // use reserved packet type to represent beacon packet
                    MACRxPacket.flags.bits.packetType = PACKET_TYPE_RESERVE;
                    
                    break;
                default:    // not support frame type
                    MiMAC_DiscardPacket();
                    return FALSE;
            }
            #ifndef TARGET_SMALL
                MACRxPacket.LQIValue = RxBuffer[BankIndex].Payload[RxBuffer[BankIndex].PayloadLen-2];
                MACRxPacket.RSSIValue = RxBuffer[BankIndex].Payload[RxBuffer[BankIndex].PayloadLen-1];
            #endif
            
            return TRUE;
        }
        return FALSE;
    }
    
    
    /************************************************************************************
     * Function:
     *      void MiMAC_DiscardPacket(void)
     *
     * Summary:
     *      This function discard the current packet received from the RF transceiver
     *
     * Description:        
     *      This is the primary MiMAC interface for the protocol layer to 
     *      discard the current packet received from the RF transceiver.
     *
     * PreCondition:    
     *      MiMAC initialization has been done. 
     *
     * Parameters: 
     *      None
     *
     * Returns: 
     *      None
     *
     * Example:
     *      <code>
     *      if( TRUE == MiMAC_ReceivedPacket() )
     *      {
     *          // handle the raw data from RF transceiver
     * 
     *          // discard the current packet
     *          MiMAC_DiscardPacket();
     *      }
     *      </code>
     *
     * Remarks:    
     *      None
     *
     *****************************************************************************************/ 
    void MiMAC_DiscardPacket(void)
    {
        BYTE savedRFIE;
        savedRFIE = RFIE;
        RFIE = 0;
        if (BankIndex < BANK_SIZE && rxCount != 0 && BankIndex == rxHead)
        {
            RxBuffer[BankIndex].PayloadLen = 0;
            if (++rxHead >= BANK_SIZE)
                rxHead = 0;
            --rxCount;
            if (rxCount == 0)
                MRF24J40Status.bits.RX_BUFFERED = 0;
            RX_STAT_INC(released);
        }
        BankIndex = 0xFF;
        RADIO_RESTORE_RFIE(savedRFIE);
    }
    
    
    /************************************************************************************
     * Function:
     *      BOOL MiMAC_SendPacket(  MAC_TRANS_PARAM transParam, 
     *                              BYTE *MACPayload, BYTE MACPayloadLen)
     *
     * Summary:
     *      This function transmit a packet
     *
     * Description:        
     *      This is the primary MiMAC interface for the protocol layer to 
     *      send a packet. Input parameter transParam configure the way
     *      to transmit the packet.
     *
     * PreCondition:    
     *      MiMAC initialization has been done. 
     *
     * Parameters: 
     *      MAC_TRANS_PARAM transParam -    The struture to configure the transmission way
     *      BYTE * MACPaylaod -             Pointer to the buffer of MAC payload
     *      BYTE MACPayloadLen -            The size of the MAC payload
     *
     * Returns: 
     *      A boolean to indicate if a packet has been received by the RF transceiver.
     *
     * Example:
     *      <code>
     *      MiMAC_SendPacket(transParam, MACPayload, MACPayloadLen);
     *      </code>
     *
     * Remarks:    
     *      None
     *
     *****************************************************************************************/    
    static BOOL SendPacketInternal( INPUT MAC_TRANS_PARAM transParam,
                        INPUT BYTE *MACPayload,
                        INPUT BYTE MACPayloadLen, BOOL async)
    {
        BYTE headerLength;
        BYTE loc = 0;
        BYTE i = 0;
        #ifndef TARGET_SMALL
            BOOL IntraPAN;
        #endif
        MIWI_TICK t1, t2;

#if defined(__PIC32MX__)
        if (!async) syncTxSnapshot = 0;
#endif
        if (RADIO_SPI_FAILED())
        {
#if defined(__PIC32MX__)
            if (!async) syncTxSnapshot = MRF_SAMPLE_SPI_FAULT;
#endif
            return FALSE;
        }
        #if defined(NVM_FAULT_ENABLED) && defined(ENABLE_SECURITY) && defined(ENABLE_NETWORK_FREEZER)
            if (transParam.flags.bits.secEn && NVMFaultActive()) return FALSE;
        #endif
        if( transParam.flags.bits.broadcast )
        {
            transParam.altDestAddr = TRUE;
        }
        
        if( transParam.flags.bits.secEn )
        {
            transParam.altSrcAddr = FALSE;
        }
        
    
#if defined(__PIC32MX__)
        /* A legacy protocol send may arrive while an async MAC TX is pending.
         * Wait only for that radio transaction, preserving its separate result.
         * The application async path itself never enters this loop.
         */
        if (!async)
        {
            while (MRF24J40_PollTx() == MRF_TX_PENDING)
            {
                RADIO_POLL_IRQ();
            }
        }
        else if (MRF24J40Status.bits.TX_BUSY || asyncTxResult != MRF_TX_IDLE)
            return FALSE;
#endif
        // wait for the previous transmission finish
        #if !defined(VERIFY_TRANSMIT)
            t1 = MiWi_TickGet();
            while( MRF24J40Status.bits.TX_BUSY ) 
            {
                if (RADIO_SPI_FAILED())
                {
#if defined(__PIC32MX__)
                    if (!async) syncTxSnapshot = MRF_SAMPLE_SPI_FAULT;
#endif
                    return FALSE;
                }
                RADIO_POLL_IRQ();

                t2 = MiWi_TickGet();
                t2.Val = MiWi_TickGetDiff(t2, t1);
                if( t2.Val > TWENTY_MILI_SECOND ) // 20 ms
                {
                    InitMRF24J40();    
                    //MiMAC_SetChannel(MACCurrentChannel, 0);
                    MiMAC_SetAltAddress(myNetworkAddress.v, MAC_PANID.v);  
                    MRF24J40Status.bits.TX_BUSY = 0;
                }
            }
        #endif
        
        // set the frame control in variable i    
        if( transParam.flags.bits.packetType == PACKET_TYPE_COMMAND )
        {
            i = 0x03;
        }
        else if( transParam.flags.bits.packetType == PACKET_TYPE_DATA)
        {
            i = 0x01;
        }
        

        // decide the header length for different addressing mode
        #ifndef TARGET_SMALL
            if( (transParam.DestPANID.Val == MAC_PANID.Val) && (MAC_PANID.Val != 0xFFFF) ) // this is intraPAN
        #endif
        {
            headerLength = 5;
            i |= 0x40;
            #ifndef TARGET_SMALL
                IntraPAN = TRUE;
            #endif
        }
        
        #ifndef TARGET_SMALL
        else
        {
            headerLength = 7;
            IntraPAN = FALSE;
        }
        #endif
        
        if( transParam.altDestAddr )
        {
            headerLength += 2;
        }
        else
        {
            headerLength += 8;
        }
        
        if( transParam.altSrcAddr )
        {
            headerLength += 2;
        }
        else
        {
            headerLength += 8;
        }
        
        #ifdef ENABLE_SECURITY
            if( transParam.flags.bits.secEn )
            {
                i |= 0x08;   
            }
        #endif
        
        if( transParam.flags.bits.ackReq && transParam.flags.bits.broadcast == FALSE ) 
        {
            i |= 0x20;   
        }
        
        // use PACKET_TYPE_RESERVE to represent beacon. Fixed format for beacon packet
        if( transParam.flags.bits.packetType == PACKET_TYPE_RESERVE)
        {
            i = 0x00;
            headerLength = 7;
            #if !defined(TARGET_SMALL)
                IntraPAN = FALSE;
            #endif
            transParam.altSrcAddr = TRUE;
            transParam.flags.bits.ackReq = FALSE;
        }
    
        // set header length
        PHYSetLongRAMAddr(loc++, headerLength);
        // set packet length
        #ifdef ENABLE_SECURITY
            if( transParam.flags.bits.secEn )
            {
                PHYSetLongRAMAddr(loc++, headerLength + MACPayloadLen + 5);
            }
            else
        #endif
        {
            PHYSetLongRAMAddr(loc++, headerLength + MACPayloadLen);
        }
        
        // set frame control LSB
        PHYSetLongRAMAddr(loc++, i);
        
        // set frame control MSB
        if( transParam.flags.bits.packetType == PACKET_TYPE_RESERVE )
        {
            PHYSetLongRAMAddr(loc++, 0x80);
            // sequence number
            PHYSetLongRAMAddr(loc++, IEEESeqNum++);
        }
        else 
        {
            if( transParam.altDestAddr && transParam.altSrcAddr )
            {
                PHYSetLongRAMAddr(loc++, 0x88);
            }
            else if( transParam.altDestAddr && transParam.altSrcAddr == 0 )
            {
                PHYSetLongRAMAddr(loc++, 0xC8);
            }
            else if( transParam.altDestAddr == 0 && transParam.altSrcAddr == 1 )
            {
                PHYSetLongRAMAddr(loc++, 0x8C);
            }
            else
            {
                PHYSetLongRAMAddr(loc++, 0xCC);
            }
            
            // sequence number
            PHYSetLongRAMAddr(loc++, IEEESeqNum++);
            
            // destination PANID     
            PHYSetLongRAMAddr(loc++, transParam.DestPANID.v[0]);
            PHYSetLongRAMAddr(loc++, transParam.DestPANID.v[1]);
            
            // destination address
            if( transParam.flags.bits.broadcast )
            {
                PHYSetLongRAMAddr(loc++, 0xFF);
                PHYSetLongRAMAddr(loc++, 0xFF);
            }
            else
            {
                if( transParam.altDestAddr )
                {
					// used for short address
                    PHYSetLongRAMAddr(loc++, transParam.DestAddress[0]);
                    PHYSetLongRAMAddr(loc++, transParam.DestAddress[1]);
                }
                else
                {
					// Used for long address
//                    printf("[DEBUG] Destination Long Address: ");
                    for (i = 0; i < 8; i++) {
//                        printf("0x%02X ", transParam.DestAddress[i]);
                        PHYSetLongRAMAddr(loc++, transParam.DestAddress[i]);
                    }
                }
            }
        }
        
        #ifndef TARGET_SMALL
            // source PANID if necessary
            if( IntraPAN == FALSE )
            {
                PHYSetLongRAMAddr(loc++, MAC_PANID.v[0]);
                PHYSetLongRAMAddr(loc++, MAC_PANID.v[1]);
            }
        #endif
        
        // source address
        if( transParam.altSrcAddr )
        {
            PHYSetLongRAMAddr(loc++, myNetworkAddress.v[0]);
            PHYSetLongRAMAddr(loc++, myNetworkAddress.v[1]);
        }
        else
        {
            for(i = 0; i < 8; i++)
            {
                PHYSetLongRAMAddr(loc++, MACInitParams.PAddress[i]);
            }
        }
        
        #ifdef ENABLE_SECURITY
            if( transParam.flags.bits.secEn )
            {
                // fill the additional security aux header
                for(i = 0; i < 4; i++)
                {
                    PHYSetLongRAMAddr(loc++, OutgoingFrameCounter.v[i]);
                }
                OutgoingFrameCounter.Val++;
                #if defined(ENABLE_NETWORK_FREEZER)
                    if( (OutgoingFrameCounter.v[0] == 0) && ((OutgoingFrameCounter.v[1] & 0x03) == 0) )
                    {
                        nvmPutOutFrameCounter(OutgoingFrameCounter.v);
                        #if defined(NVM_FAULT_ENABLED)
                            if (NVMFaultActive()) return FALSE;
                        #endif
                    }    
                #endif

                PHYSetLongRAMAddr(loc++, myKeySequenceNumber);
                
                // fill the security key
                for(i = 0; i < 16; i++)
                {
                    PHYSetLongRAMAddr(0x280 + i, mySecurityKey[i]);
                }
                
                // set the cipher mode
                PHYSetShortRAMAddr(WRITE_SECCR0, mySecurityLevel);
            }
        #endif
        
        
        // write the payload
        for(i = 0; i < MACPayloadLen; i++)
        {
            PHYSetLongRAMAddr(loc++, MACPayload[i]);
        }
        
        MRF24J40Status.bits.TX_FAIL = 0;
#if defined(__PIC32MX__)
        if (async)
        {
            asyncTxSnapshot = 0;
            asyncTxStart = MiWi_TickGet();
            asyncTxResult = MRF_TX_PENDING;
        }
#endif
        MRF24J40Status.bits.TX_BUSY = 1;
    
        // set the trigger value
        if( transParam.flags.bits.ackReq && transParam.flags.bits.broadcast == FALSE )
        {
            i = 0x05;
            #ifndef TARGET_SMALL
                MRF24J40Status.bits.TX_PENDING_ACK = 1;
            #endif
        }
        else
        {
            i = 0x01;
            #ifndef TARGET_SMALL
                MRF24J40Status.bits.TX_PENDING_ACK = 0;
            #endif
        }
        #ifdef ENABLE_SECURITY
            if( transParam.flags.bits.secEn )
            {
                i |= 0x02;
            }
        #endif
        
        // now trigger the transmission
        PHYSetShortRAMAddr(WRITE_TXNMTRIG, i);
        if (RADIO_SPI_FAILED())
        {
            MRF24J40Status.bits.TX_BUSY = 0;
            MRF24J40Status.bits.TX_PENDING_ACK = 0;
#if defined(__PIC32MX__)
            if (async) FailPendingAsyncSpi();
            else syncTxSnapshot = MRF_SAMPLE_SPI_FAULT;
#endif
            return FALSE;
        }
        if (async)
            return TRUE; 
        
        #ifdef VERIFY_TRANSMIT
            t1 = MiWi_TickGet();
            while(1)
            {   
                if (RADIO_SPI_FAILED())
                {
#if defined(__PIC32MX__)
                    if (!async) syncTxSnapshot = MRF_SAMPLE_SPI_FAULT;
#endif
                    return FALSE;
                }
                RADIO_POLL_IRQ();
                if( MRF24J40Status.bits.TX_BUSY == 0 )
                {
//                    //Transmission complete
//                    CheckPacketACK();//For Unicast    //unnecessary
                    if( MRF24J40Status.bits.TX_FAIL )//Only for unicast not broadcast
                    {
                        MRF24J40Status.bits.TX_FAIL = 0;
                        return FALSE;
                    }
                    Nop();
					//For Unicast, packet ACK is expected true here, loop breaks and MiMAC_SendPacket() returns TRUE
                    break;   //For broadcast transmission will never expect packet ACK
                }
                t2 = MiWi_TickGet();
//                if( MiWi_TickGetDiff(t2, t1) > HUNDRED_MILI_SECOND )
//                if( MiWi_TickGetDiff(t2, t1) > TWENTY_MILI_SECOND )
//                if( MiWi_TickGetDiff(t2, t1) > FIFTY_MILI_SECOND )
                if( MiWi_TickGetDiff(t2, t1) > FORTY_MILI_SECOND )
                {
                    LED0_INV(); 
                    LED1_INV(); 
                    LED2_INV(); 
                    InitMRF24J40();
                    MiMAC_SetAltAddress(myNetworkAddress.v, MAC_PANID.v);
                    MRF24J40Status.bits.TX_BUSY = 0;
#if defined(__PIC32MX__)
                    syncTxSnapshot = MRF_SAMPLE_TIMEOUT;
#endif
                            
                    return FALSE;
                }
            }
        #endif
        
        return TRUE;    
        
    }

    
    BOOL MiMAC_SendPacket(INPUT MAC_TRANS_PARAM transParam,
                         INPUT BYTE *MACPayload, INPUT BYTE MACPayloadLen)
    {
        return SendPacketInternal(transParam, MACPayload, MACPayloadLen, FALSE);
    }

#if defined(__PIC32MX__)
    /* Association uses a long source until a short address is assigned. */
    BOOL MRF24J40_StartAssociation(BYTE *destination, WORD_VAL pan, BYTE *request, BYTE length)
    {
        MAC_TRANS_PARAM param;
        param.flags.Val = 0;
        param.flags.bits.packetType = PACKET_TYPE_COMMAND;
        param.flags.bits.ackReq = 1;
        param.flags.bits.sourcePrsnt = 1;
        param.altDestAddr = TRUE;
        param.altSrcAddr = FALSE;
        param.DestAddress = destination;
        param.DestPANID.Val = pan.Val;
        return SendPacketInternal(param, request, length, TRUE);
    }

    /* Same frame as SendMACPacket with a NULL destination and mode 0.
     * SendPacketInternal copies the payload into the FIFO before returning. */
    BOOL MRF24J40_StartBeaconRequest(BYTE command, BYTE channel)
    {
        MAC_TRANS_PARAM param;
        BYTE payload[2];
        payload[0] = command;
        payload[1] = channel;
        param.flags.Val = 0;
        param.flags.bits.packetType = PACKET_TYPE_COMMAND;
        param.flags.bits.broadcast = 1;
        param.flags.bits.sourcePrsnt = 1;
        param.altDestAddr = TRUE;
        param.altSrcAddr = FALSE;
        param.DestAddress = NULL;
        param.DestPANID.Val = 0xFFFF;
        return SendPacketInternal(param, payload, sizeof(payload), TRUE);
    }

    BOOL MRF24J40_StartAsyncTx(BYTE *destination, WORD_VAL pan, BOOL secure,
                              BYTE packetType, BYTE *payload, BYTE length)
    {
        MAC_TRANS_PARAM param;
        param.flags.Val = 0;
        param.flags.bits.packetType = packetType;
        param.flags.bits.ackReq = 1;
        param.flags.bits.secEn = secure;
        param.altDestAddr = TRUE;
        param.altSrcAddr = TRUE;
        param.DestAddress = destination;
        param.DestPANID.Val = pan.Val;
        return SendPacketInternal(param, payload, length, TRUE);
    }

    BOOL MRF24J40_StartDirectTx(BYTE *destination, WORD_VAL pan, BOOL secure,
                              BYTE *payload, BYTE length)
    {
        return MRF24J40_StartAsyncTx(destination, pan, secure, PACKET_TYPE_DATA,
                                    payload, length);
    }

    BYTE MRF24J40_PollTx(void)
    {
        BYTE savedRFIE;
        if (RADIO_SPI_FAILED())
        {
            FailPendingAsyncSpi();
            return asyncTxResult;
        }
        if (asyncTxResult == MRF_TX_PENDING)
        {
            RADIO_POLL_IRQ();
            if (MiWi_TickGetDiff(MiWi_TickGet(), asyncTxStart) > FORTY_MILI_SECOND)
            {
                savedRFIE = RFIE;
                RFIE = 0;
                if (asyncTxResult == MRF_TX_PENDING)
                {
                    /* Same radio recovery as the legacy timeout path. */
                    asyncTxSnapshot = MRF_SAMPLE_TIMEOUT;
                    asyncTxResult = MRF_TX_TIMEOUT;
                    InitMRF24J40();
                    MiMAC_SetAltAddress(myNetworkAddress.v, MAC_PANID.v);
                    MRF24J40Status.bits.TX_BUSY = 0;
                    MRF24J40Status.bits.TX_PENDING_ACK = 0;
                    MRF24J40Status.bits.TX_FAIL = 0;
                    #if !RADIO_SPI_GUARD
                    RFIF = 0;
                    #endif
                }
                RADIO_RESTORE_RFIE(savedRFIE);
            }
        }
        return asyncTxResult;
    }

    void MRF24J40_ReleaseTx(void)
    {
        if (asyncTxResult != MRF_TX_PENDING)
        {
            asyncTxSnapshot = 0;
            asyncTxResult = MRF_TX_IDLE;
        }
    }

    BOOL MRF24J40_SpiFaultActive(void)
    {
        return RADIO_SPI_FAILED();
    }

    BOOL MRF24J40_SpiRecoveryTask(void)
    {
#if RADIO_SPI_GUARD
        DWORD now;
        BYTE discard;
        BOOL ok;
        if (!radioSpiFault) return TRUE;
        RFIE = 0;
        if (!radioConfigured || recoveryAttempts >= MRF24J40_SPI_RECOVERY_MAX || !RF_EEnCS)
            return FALSE;
        now = (DWORD)_CP0_GET_COUNT();
        if (recoveryAttempts && (DWORD)(now - recoveryLast) < (CLOCK_FREQ / 20ul))
            return FALSE;
        recoveryLast = now;
        ++recoveryAttempts;
        /* Radio/EEPROM share SPI1; foreground, EEPROM deselected, INT2 masked. */
        PHY_CS = 1;
        SPI1CON = 0;
        discard = (BYTE)SPI1BUF;
        (void)discard;
        SPI1STATCLR = 0x40;
        SPI1BRG = radioSpiBrg;
        SPI1CON = radioSpiCon;
        MRF24J40Status.bits.TX_BUSY = 0;
        MRF24J40Status.bits.TX_PENDING_ACK = 0;
        MRF24J40Status.bits.TX_FAIL = 1;
        MRF24J40Status.bits.RX_SECURITY = 0;
        MRF24J40Status.bits.RX_IGNORE_SECURITY = 0;
        FailPendingAsyncSpi();
        /* Init the transceiver only, not MiMAC_Init: preserve queue and security counters. */
        radioSpiFault = FALSE;
        ++rxStats.spiRadioResets;
        PHY_WAKE = 1;
        ok = InitMRF24J40();
        if (ok && !radioSpiFault)
        {
            MiMAC_SetAltAddress(myNetworkAddress.v, MAC_PANID.v);
            ok = (PHYGetLongRAMAddr(RFCTRL0) == (BYTE)(((MACCurrentChannel-11)<<4)|0x03) &&
                  PHYGetShortRAMAddr(READ_SADRL) == myNetworkAddress.v[0] &&
                  PHYGetShortRAMAddr(READ_SADRH) == myNetworkAddress.v[1] &&
                  PHYGetShortRAMAddr(READ_PANIDL) == MAC_PANID.v[0] &&
                  PHYGetShortRAMAddr(READ_PANIDH) == MAC_PANID.v[1] &&
                  !(PHYGetShortRAMAddr(READ_BBREG1) & 0x04));
        }
        if (!ok || radioSpiFault)
        {
            ++rxStats.spiRecoveryFailures;
            RadioSpiLatchFault();
            return FALSE;
        }
        ++rxStats.spiRecoveries;
        recoveryAttempts = 0;
        radioIrqTailChain = 0;
        radioIrqEmptyRun = 0;
        RADIO_RESTORE_RFIE(1);
#endif
        return TRUE;
    }
#endif

    #if defined(ENABLE_ED_SCAN) 
        /************************************************************************************
         * Function:
         *      BYTE MiMAC_ChannelAssessment(BYTE AssessmentMode)
         *
         * Summary:
         *      This function perform the noise detection on current operating channel
         *
         * Description:        
         *      This is the primary MiMAC interface for the protocol layer to 
         *      perform the noise detection scan. Not all assessment modes are supported
         *      for all RF transceivers.
         *
         * PreCondition:    
         *      MiMAC initialization has been done.  
         *
         * Parameters: 
         *      BYTE AssessmentMode -   The mode to perform noise assessment. The possible 
         *                              assessment modes are
         *                              * CHANNEL_ASSESSMENT_CARRIER_SENSE Carrier sense detection mode
         *                              * CHANNEL_ASSESSMENT_ENERGY_DETECT Energy detection mode
         *
         * Returns: 
         *      A byte to indicate the noise level at current channel.
         *
         * Example:
         *      <code>
         *      NoiseLevel = MiMAC_ChannelAssessment(CHANNEL_ASSESSMENT_CARRIER_SENSE);
         *      </code>
         *
         * Remarks:    
         *      None
         *
         *****************************************************************************************/     
        BYTE MiMAC_ChannelAssessment(INPUT BYTE AssessmentMode)
        {
            BYTE RSSIcheck;
            
            #if defined(ENABLE_PA_LNA)
                PHYSetLongRAMAddr(TESTMODE, 0x08);              // Disable automatic switch on PA/LNA
                #if defined(MRF24J40MC)
                    PHYSetShortRAMAddr(WRITE_GPIODIR, 0x0F);        // Set GPIO direction
                    PHYSetShortRAMAddr(WRITE_GPIO, 0x0C);           // Enable LNA
                #else
                    PHYSetShortRAMAddr(WRITE_GPIODIR, 0x0F);        // Set GPIO direction
                    PHYSetShortRAMAddr(WRITE_GPIO, 0x04);           // Enable LNA
                #endif
            #endif
            
            // calculate RSSI for firmware request
            PHYSetShortRAMAddr(WRITE_BBREG6, 0x80);                                                 
            
            // Firmware Request the RSSI
            RSSIcheck = PHYGetShortRAMAddr (READ_BBREG6);
            {
                WORD attempts = 1000;
                while ((RSSIcheck & 0x01) != 0x01)
                {
                    if (RADIO_SPI_FAILED() || --attempts == 0) return 0xFF;
                    RSSIcheck = PHYGetShortRAMAddr (READ_BBREG6);
                }
            }
            
            // read the RSSI
            RSSIcheck = PHYGetLongRAMAddr(0x210);
            
            // enable RSSI attached to received packet again after
            // the energy scan is finished
            PHYSetShortRAMAddr(WRITE_BBREG6, 0x40);
            
            #if defined(ENABLE_PA_LNA)
                #if defined(MRF24J40MC)
                    PHYSetShortRAMAddr(WRITE_GPIODIR, 0x08);
                    PHYSetShortRAMAddr(WRITE_GPIO, 0x08);
                #else
                    PHYSetShortRAMAddr(WRITE_GPIODIR, 0x00);
                    PHYSetShortRAMAddr(WRITE_GPIO, 0);
                #endif
                PHYSetLongRAMAddr(TESTMODE, 0x0F);
            #endif
            
            return RSSIcheck;
        }
    #endif
    

    #if defined(ENABLE_SLEEP)
        /************************************************************************************
         * Function:
         *      BOOL MiMAC_PowerState(BYTE PowerState)
         *
         * Summary:
         *      This function puts the RF transceiver into sleep or wake it up
         *
         * Description:        
         *      This is the primary MiMAC interface for the protocol layer to 
         *      set different power state for the RF transceiver. There are minimal 
         *      power states defined as deep sleep and operating mode. Additional
         *      power states can be defined for individual RF transceiver depends
         *      on hardware design.
         *
         * PreCondition:    
         *      MiMAC initialization has been done. 
         *
         * Parameters: 
         *      BYTE PowerState -   The power state of the RF transceiver to be set to. 
         *                          The minimum definitions for all RF transceivers are
         *                          * POWER_STATE_DEEP_SLEEP RF transceiver deep sleep mode.
         *                          * POWER_STATE_OPERATE RF transceiver operating mode.
         * Returns: 
         *      A boolean to indicate if chaning power state of RF transceiver is successful.
         *
         * Example:
         *      <code>
         *      // Put RF transceiver into sleep
         *      MiMAC_PowerState(POWER_STATE_DEEP_SLEEP);
         *      // Put MCU to sleep
         *      Sleep();
         *      // Wake up the MCU by WDT, external interrupt or any other means
         *
         *      // Wake up the RF transceiver
         *      MiMAC_PowerState(POWER_STATE_OPERATE); 
         *      </code>
         *
         * Remarks:    
         *      None
         *
         *****************************************************************************************/    
        BOOL MiMAC_PowerState(INPUT BYTE PowerState)
        {
            if (RADIO_SPI_FAILED()) return FALSE;
            switch(PowerState)
            {
                case POWER_STATE_DEEP_SLEEP:
                    {
                        //;clear the WAKE pin in order to allow the device to go to sleep
                        PHY_WAKE = 0;
                        
                        #if defined(ENABLE_PA_LNA)
                            PHYSetLongRAMAddr(TESTMODE, 0x08);              // Disable automatic switch on PA/LNA
                            PHYSetShortRAMAddr(WRITE_GPIODIR, 0x0F);        // Set GPIO direction
                            PHYSetShortRAMAddr(WRITE_GPIO, 0x00);           // Disable PA and LNA
                        #endif
                        
                        // make a power management reset to ensure device goes to sleep
                        PHYSetShortRAMAddr(WRITE_SOFTRST, 0x04);
                        
                        //;write the registers required to place the device in sleep
                        PHYSetShortRAMAddr(WRITE_TXBCNINTL,0x80);
                        PHYSetShortRAMAddr(WRITE_RXFLUSH,0x60);
                        PHYSetShortRAMAddr(WRITE_SLPACK,0x80);
                    }
                    break;
                    
                case POWER_STATE_OPERATE:
                    {
                        #if 1
                            // use wake pin to wake up the radio 
                            // enable the radio to wake up quicker
                            
                            BYTE results;
                            MIWI_TICK t1, t2;
                            
                            //wake up the device
                            PHY_WAKE = 1;
                        
                            t1 = MiWi_TickGet();
                            
                            while(1)
                            {
                                t2 = MiWi_TickGet();
                                t2.Val = MiWi_TickGetDiff(t2, t1);
                                
                                // if timeout, assume the device has waken up
                                if( t2.Val > HUNDRED_MILI_SECOND)
                                {
                                    InitMRF24J40();
                                    //MiMAC_SetChannel(MACCurrentChannel);
                                    MiMAC_SetAltAddress(myNetworkAddress.v, MAC_PANID.v);
                                    break;
                                }
                            
                                results = PHYGetShortRAMAddr(READ_ISRSTS);
                                if (RADIO_SPI_FAILED()) return FALSE;
                                if((results & 0x40) != 0x00)
                                {
                                    break;
                                }
                            }
                    
                            while(1)
                            {
                                t2 = MiWi_TickGet();
                                t2.Val = MiWi_TickGetDiff(t2, t1);
                                
                                // if timeout, assume the device has waken up
                                if( t2.Val > HUNDRED_MILI_SECOND )
                                {
                                    InitMRF24J40();
                                    //MiMAC_SetChannel(MACCurrentChannel);
                                    MiMAC_SetAltAddress(myNetworkAddress.v, MAC_PANID.v);
                                    break;
                                }
                                
                                results = PHYGetLongRAMAddr(RFSTATE);
                                if (RADIO_SPI_FAILED()) return FALSE;
                                if( (results & 0xE0) == 0xA0 )
                                {
                                    break;
                                }
                                
                            }
                            
                            PHYSetShortRAMAddr(WRITE_RFCTL, 0x04);  
                            PHYSetShortRAMAddr(WRITE_RFCTL, 0x00);              
                        
                        #else
                        
                            // use reset to wake up the radio is more
                            // reliable
                            InitMRF24J40();
                            MiMAC_SetAltAddress(myNetworkAddress.v, MAC_PANID.v);
                            
                        #endif
                        
                        #if defined(ENABLE_PA_LNA)
                            #if defined(MRF24J40MC)
                                PHYSetShortRAMAddr(WRITE_GPIODIR, 0x08);
                                PHYSetShortRAMAddr(WRITE_GPIO, 0x08);
                            #else
                                PHYSetShortRAMAddr(WRITE_GPIODIR, 0x00);
                                PHYSetShortRAMAddr(WRITE_GPIO, 0);
                            #endif
                            PHYSetLongRAMAddr(TESTMODE, 0x0F);
                        #endif             
                    }
                    break;
                    
                default:
                    return FALSE;
            }
            return !RADIO_SPI_FAILED();
        }
    #endif

    /************************************************************************************
     * Function:
     *      BOOL MiMAC_SetChannel(BYTE channel, BYTE offsetFreq)
     *
     * Summary:
     *      This function set the operating channel for the RF transceiver
     *
     * Description:        
     *      This is the primary MiMAC interface for the protocol layer to 
     *      set the operating frequency of the RF transceiver. Valid channel
     *      number are from 0 to 31. For different frequency band, data rate
     *      and other RF settings, some channels from 0 to 31 might be
     *      unavailable. Paramater offsetFreq is used to fine tune the center
     *      frequency across the frequency band. For transceivers that follow
     *      strict definition of channels, this parameter may be discarded.
     *      The center frequency is calculated as 
     *      (LowestFrequency + Channel * ChannelGap + offsetFreq)
     *
     * PreCondition:    
     *      Hardware initialization on MCU has been done. 
     *
     * Parameters: 
     *      BYTE channel -  Channel number. Range from 0 to 31. Not all channels
     *                      are available under all conditions.
     *      BYTE offsetFreq -   Offset frequency used to fine tune the center 
     *                          frequency. May not apply to all RF transceivers
     *
     * Returns: 
     *      A boolean to indicates if channel setting is successful.
     *
     * Example:
     *      <code>
     *      // Set center frequency to be exactly channel 12
     *      MiMAC_SetChannel(12, 0);
     *      </code>
     *
     * Remarks:    
     *      None
     *
     *****************************************************************************************/      
    BOOL MiMAC_SetChannel(INPUT BYTE channel, INPUT BYTE offsetFreq)
    {
        if( channel < 11 || channel > 26)
        {
            return FALSE;
        }
        
        #if defined(ENABLE_PA_LNA) && (defined(MRF24J40MB) || defined(MRF24J40MC))
            if( channel == 26 )
            {
                return FALSE;
            }
        #endif
        
        if (RADIO_SPI_FAILED()) return FALSE;
        PHYSetLongRAMAddr(RFCTRL0,((channel-11)<<4)|0x03);
        PHYSetShortRAMAddr(WRITE_RFCTL,0x04);
        PHYSetShortRAMAddr(WRITE_RFCTL,0x00);
        if (RADIO_SPI_FAILED()) return FALSE;
        MACCurrentChannel = channel;
        return TRUE;
    }
    
    
    /************************************************************************************
     * Function:
     *      BOOL MiMAC_SetPower(BYTE outputPower)
     *
     * Summary:
     *      This function set the output power for the RF transceiver
     *
     * Description:        
     *      This is the primary MiMAC interface for the protocol layer to 
     *      set the output power for the RF transceiver. Whether the RF
     *      transceiver can adjust output power depends on the hardware
     *      implementation.
     *
     * PreCondition:    
     *      MiMAC initialization has been done. 
     *
     * Parameters: 
     *      BYTE outputPower -  RF transceiver output power. 
     *
     * Returns: 
     *      A boolean to indicates if setting output power is successful.
     *
     * Example:
     *      <code>
     *      // Set output power to be 0dBm
     *      MiMAC_SetPower(TX_POWER_0_DB);
     *      </code>
     *
     * Remarks:    
     *      None
     *
     *****************************************************************************************/ 
    BOOL MiMAC_SetPower(INPUT BYTE outputPower)
    {
        BYTE reg;
        BYTE tmp = outputPower % 10;
    
        reg = (outputPower / 10) << 6;
        if( tmp > 5 )
        {
            reg += 0x38;
        }
        else if( tmp > 4 )
        {
            reg += 0x30;
        }
        else if( tmp > 3 )
        {
            reg += 0x28;
        }
        else if( tmp > 2 )
        {
            reg += 0x20;
        }
        else if( tmp > 1 )
        {
            reg += 0x18;
        }
        else if( tmp > 0 )
        {
            reg += 0x10;
        }
    
        PHYSetLongRAMAddr(RFCTRL3,reg);
        return !RADIO_SPI_FAILED();
    }
    
    
    /************************************************************************************
     * Function:
     *      BOOL MiMAC_SetAltAddress(BYTE *Address, BYTE *PANID)
     *
     * Summary:
     *      This function set the alternative network address and PAN identifier if
     *      applicable
     *
     * Description:        
     *      This is the primary MiMAC interface for the protocol layer to 
     *      set alternative network address and/or PAN identifier. This function
     *      call applies to only IEEE 802.15.4 compliant RF transceivers. In case
     *      alternative network address is not supported, this function will return
     *      FALSE.
     *
     * PreCondition:    
     *      MiMAC initialization has been done. 
     *
     * Parameters: 
     *      BYTE * Address -    The alternative network address of the host device.
     *      BYTE * PANID -      The PAN identifier of the host device
     *
     * Returns: 
     *      A boolean to indicates if setting alternative network address is successful.
     *
     * Example:
     *      <code>
     *      WORD NetworkAddress = 0x0000;
     *      WORD PANID = 0x1234;
     *      MiMAC_SetAltAddress(&NetworkAddress, &PANID);
     *      </code>
     *
     * Remarks:    
     *      None
     *
     *****************************************************************************************/ 
    BOOL MiMAC_SetAltAddress(INPUT BYTE *Address, INPUT BYTE *PANID)
    {
        if (RADIO_SPI_FAILED()) return FALSE;
        PHYSetShortRAMAddr(WRITE_SADRL,Address[0]);
        PHYSetShortRAMAddr(WRITE_SADRH,Address[1]);
        PHYSetShortRAMAddr(WRITE_PANIDL,PANID[0]);
        PHYSetShortRAMAddr(WRITE_PANIDH,PANID[1]);
        if (RADIO_SPI_FAILED()) return FALSE;
        myNetworkAddress.v[0] = Address[0];
        myNetworkAddress.v[1] = Address[1];
        MAC_PANID.v[0] = PANID[0];
        MAC_PANID.v[1] = PANID[1];
        return TRUE;
    }
    
    
    /************************************************************************************
     * Function:
     *      BOOL MiMAC_Init(MACINIT_PARAM initValue)
     *
     * Summary:
     *      This function initialize MiMAC layer
     *
     * Description:        
     *      This is the primary MiMAC interface for the protocol layer to 
     *      initialize the MiMAC layer. The initialization parameter is 
     *      assigned in the format of structure MACINIT_PARAM.
     *
     * PreCondition:    
     *      MCU initialization has been done. 
     *
     * Parameters: 
     *      MACINIT_PARAM initValue -   Initialization value for MiMAC layer
     *
     * Returns: 
     *      A boolean to indicates if initialization is successful.
     *
     * Example:
     *      <code>
     *      MiMAC_Init(initParameter);
     *      </code>
     *
     * Remarks:    
     *      None
     *
     *****************************************************************************************/ 
    BOOL MiMAC_Init(INPUT MACINIT_PARAM initValue)
    {   
        BYTE i;
        BYTE savedRFIE;
        
        MACInitParams = initValue;
#if RADIO_SPI_GUARD
        if (!radioConfigured)
        {
            radioSpiCon = SPI1CON;
            radioSpiBrg = SPI1BRG;
        }
#endif

        IEEESeqNum = TMRL;
        
        MACCurrentChannel = 11;
           
        // ?? Initialize MRF24J40 Transceiver & Check for Failure
        if (!InitMRF24J40()) 
        {
            //printf("? ERROR: Failed to initialize MRF24J40 Transceiver!\n");
            return FALSE;
        }
        
        savedRFIE = RFIE;
        RFIE = 0;
        MRF24J40Status.Val = 0;
#if defined(__PIC32MX__)
        syncTxSnapshot = asyncTxSnapshot = 0;
        asyncTxResult = MRF_TX_IDLE;
#endif
        rxHead = 0;
        rxTail = 0;
        rxCount = 0;
        BankIndex = 0xFF;
        for(i = 0; i < BANK_SIZE; i++)
        {
            RxBuffer[i].PayloadLen = 0;
        }
        RADIO_RESTORE_RFIE(savedRFIE);
        #ifdef ENABLE_SECURITY
            #if defined(ENABLE_NETWORK_FREEZER)
                if( initValue.actionFlags.bits.NetworkFreezer )
                {
                    nvmGetOutFrameCounter(OutgoingFrameCounter.v);
                    #if defined(NVM_FAULT_ENABLED)
                        if (NVMFaultActive()) { RFIE = 0; return FALSE; }
                    #endif
                    OutgoingFrameCounter.Val += FRAME_COUNTER_UPDATE_INTERVAL;
                    nvmPutOutFrameCounter(OutgoingFrameCounter.v);
                }
                else
                {
                    OutgoingFrameCounter.Val = 0;
                    nvmPutOutFrameCounter(OutgoingFrameCounter.v);
                    OutgoingFrameCounter.Val = 1;
                }        
            #else
        	    OutgoingFrameCounter.Val = 1;
        	#endif
        #endif 
#if defined(NVM_FAULT_ENABLED)
        if (NVMFaultActive()) { RFIE = 0; return FALSE; }
#endif
#if RADIO_SPI_GUARD
        radioConfigured = !radioSpiFault;
#endif
        return !RADIO_SPI_FAILED();
    }
    
    volatile BYTE overflowCounter = 0;  // Tracks FIFO overflow events
    
    void ResetWirelessConnection(void)
    {
        // Flush any pending received packets to prevent FIFO overflow issues
        PHYSetShortRAMAddr(WRITE_RXFLUSH, 0x01); 

        // Ensure no active transmission is pending
        MRF24J40Status.bits.TX_BUSY = 0;

        // Reset the RF state machine to clear any stuck operations
        PHYSetShortRAMAddr(WRITE_RFCTL, 0x04);
        DelayMs(2);
        PHYSetShortRAMAddr(WRITE_RFCTL, 0x00);  // Resume RF operation

        // Reset the overflow counter
        overflowCounter = 0; 

        // If using MiWi wireless stack, reinitialize the protocol
        MiApp_ProtocolInit(FALSE);  // Restore network connection
    }

static void HandleMRF24J40SecurityInterrupt()
{
//	MIWI_TICK fnStart = MiWi_TickGet();
	BYTE i, j;
//    printf("Handling security interrupt\r\n");
#ifdef ENABLE_SECURITY
	BYTE FrameControl;
    // If no security-related flags, exit early
//    if (!MRF24J40Status.bits.RX_SECURITY && !MRF24J40Status.bits.RX_IGNORE_SECURITY)
//        return;
	if( MRF24J40Status.bits.TX_BUSY )
	{
		MRF24J40Status.bits.RX_IGNORE_SECURITY = 1;
		PHYSetShortRAMAddr(WRITE_SECCR0, 0x80);
		PHYSetShortRAMAddr(WRITE_RXFLUSH,0x01);
		return;
	}

#ifndef TARGET_SMALL

	// all the code below is to check the key sequence
	// number

	i = 6;
	FrameControl = PHYGetLongRAMAddr(0x301);
	if( (FrameControl & 0x40) == 0 ) // intra PAN?
	{
		i += 2;
	}

	FrameControl = PHYGetLongRAMAddr(0x302);
	if( (FrameControl & 0x0C) == 0x0C )
	{
		i += 8;
	}
	else
	{
		i += 2;
	}

	// wait until the key sequence number is available
	for(j = 0; j < i + 10; j++)
	{
		PHYGetLongRAMAddr(0x301+j);
	}

	// get key sequence number
	j = PHYGetLongRAMAddr(0x30C + i);

	if( j != myKeySequenceNumber )
	{
		PHYSetShortRAMAddr(WRITE_SECCR0, 0x80); // ignore the packet
		MRF24J40Status.bits.RX_IGNORE_SECURITY = 1;
	}

	if( MRF24J40Status.bits.RX_IGNORE_SECURITY == 0 )
#endif
	{
		// supply the key
		for(i = 0; i < 16; i++)
		{
			PHYSetLongRAMAddr(0x2B0 + i, mySecurityKey[i]);
		}
		MRF24J40Status.bits.RX_SECURITY = 1;

		// set security level and trigger the decryption
		PHYSetShortRAMAddr(WRITE_SECCR0, mySecurityLevel << 3 | 0x40);
	}
#else
	PHYSetShortRAMAddr(WRITE_SECCR0, 0x80); // ignore the packet
    //MRF24J40Status.bits.RX_IGNORE_SECURITY = 1;
#endif
//	MIWI_TICK fnEnd = MiWi_TickGet();
//	uint32_t fnElapsed = MiWi_TickGetDiff(fnEnd, fnStart);
//	unsigned long fnElapsed_ms = TICK_TO_MS(fnElapsed);
//
//	// For debugging, buffer this value for later
//	 printf("SEC interrupt took %lu ticks (%lu ms)\r\n", (unsigned long)fnElapsed, fnElapsed_ms);

}
static void HandleMRF24J40RXInterrupt(void)
{
//	MIWI_TICK fnStart = MiWi_TickGet();
	BYTE i, j;
	BYTE RxBank;
    WORD rxLength;
#if defined(__PIC32MX__)
    DWORD pauseStart, fifoStart, elapsed;
#endif
#if MRF24J40_FAST_RX_ACTIVE
    BYTE savedRFIE;
    BYTE lengthByte;
#endif
    RX_STAT_INC(rxInterrupts);
    if (RADIO_SPI_FAILED()) return;
    RxBank = rxTail;
    if (rxCount < BANK_SIZE)
	{
#ifdef ENABLE_SECURITY
		if( MRF24J40Status.bits.RX_SECURITY )
		{
			BYTE DecryptionStatus = PHYGetShortRAMAddr(READ_SECISR);
			BYTE FrameControl;

			MRF24J40Status.bits.RX_SECURITY = 0;
            if (RADIO_SPI_FAILED()) goto rxSpiAbort;
			if( (DecryptionStatus & 0x02) != 0 )
			{
				RX_STAT_INC(securityDrops);
			PHYSetShortRAMAddr(WRITE_RXFLUSH,0x01);
				return;
			}

			i = 6;
			FrameControl = PHYGetLongRAMAddr(0x301);
			if( (FrameControl & 0x40) == 0 ) // intra PAN?
			{
				i += 2;
			}

			FrameControl = PHYGetLongRAMAddr(0x302);
			if( (FrameControl & 0x0C) == 0x0C )
			{
				i += 8;
			}
			else
			{
				i += 2;
			}

			// get the source address
			for(j = 0; j < 8; j++)
			{
				tmpSourceLongAddress[j] = PHYGetLongRAMAddr(0x300 + i + j);
			}

			for(j = 0; j < 4; j++)
			{
				tmpFrameCounter.v[j] = PHYGetLongRAMAddr(0x308 + i + j);
			}


            if (RADIO_SPI_FAILED()) goto rxSpiAbort;
			for(i = 0; i < CONNECTION_SIZE; i++)
			{
				if( (ConnectionTable[i].status.bits.isValid) &&
				    isSameAddress(ConnectionTable[i].Address, tmpSourceLongAddress) )
				{
					break;
				}
			}

			if( i < CONNECTION_SIZE )
			{
				if( IncomingFrameCounter[i].Val > tmpFrameCounter.Val )
				{
					RX_STAT_INC(securityDrops);
			PHYSetShortRAMAddr(WRITE_RXFLUSH,0x01);
					return;
				}
				else
				{
					if( tmpFrameCounter.Val == 0xFFFFFFFF )
					{
						IncomingFrameCounter[i].Val = 0;
					}
					else
					{
						IncomingFrameCounter[i].Val = tmpFrameCounter.Val;
					}

				}
			}

		}
		else
#endif
#if defined(ENABLE_SECURITY) && !defined(TARGET_SMALL)
		if( MRF24J40Status.bits.RX_IGNORE_SECURITY )
		{
			MRF24J40Status.bits.RX_IGNORE_SECURITY = 0;
			RX_STAT_INC(securityDrops);
			PHYSetShortRAMAddr(WRITE_RXFLUSH,0x01);
			return;
		}
#endif
		//If the part is enabled for receiving packets right now
		//(not pending an ACK)
		//indicate that we have a packet in the buffer pending to
		//be read into the buffer from the FIFO
#if defined(__PIC32MX__)
        pauseStart = (DWORD)_CP0_GET_COUNT();
#endif
		PHYSetShortRAMAddr(WRITE_BBREG1, 0x04);
        if (RADIO_SPI_FAILED()) goto rxSpiAbort;
#if defined(__PIC32MX__)
        fifoStart = (DWORD)_CP0_GET_COUNT();
#endif
#if MRF24J40_FAST_RX_ACTIVE
        /* Claim SPI1 once for the complete read, rather than once per byte.
           The normal path executes in INT2; the fallback caller also masks RFIE. */
        savedRFIE = RFIE;
        RFIE = 0;
#endif

		//get the size of the packet
		//2 more bytes for RSSI and LQI reading
#if MRF24J40_FAST_RX_ACTIVE
        if (!PHYReadLongOwned(0x300, &lengthByte)) goto rxSpiAbort;
        rxLength = (WORD)lengthByte + 2u;
#else
		rxLength = (WORD)PHYGetLongRAMAddr(0x300) + 2u;
#endif
        if (RADIO_SPI_FAILED()) goto rxSpiAbort;
        if (rxLength >= 7u && rxLength <= RX_PACKET_SIZE && rxLength <= 129u)
        {
            /* Frame length already includes FCS; add LQI and RSSI once. */
            for (i = 0; i < rxLength; i++)
            {
#if MRF24J40_FAST_RX_ACTIVE
                if (!PHYReadLongOwned(0x301u + i, &RxBuffer[RxBank].Payload[i])) goto rxSpiAbort;
#else
                RxBuffer[RxBank].Payload[i] = PHYGetLongRAMAddr(0x301u + i);
#endif
            }
            if (RADIO_SPI_FAILED()) goto rxSpiAbort;
            RxBuffer[RxBank].PayloadLen = (BYTE)rxLength;
            if (++rxTail >= BANK_SIZE)
                rxTail = 0;
            ++rxCount;
            MRF24J40Status.bits.RX_BUFFERED = 1;
            RX_STAT_INC(accepted);
#if defined(__PIC32MX__)
            if (rxCount > rxStats.highWater)
                rxStats.highWater = rxCount;
#endif
        }
        else
        {
            RX_STAT_INC(lengthDrops);
        }
#if MRF24J40_FAST_RX_ACTIVE
        RADIO_RESTORE_RFIE(savedRFIE);
#endif
#if defined(__PIC32MX__)
        elapsed = (DWORD)_CP0_GET_COUNT() - fifoStart;
        if (elapsed > rxStats.coreFifoMax)
            rxStats.coreFifoMax = elapsed;
#endif
        PHYSetShortRAMAddr(WRITE_RXFLUSH, 0x01);

		// enable radio to receive next packet
		PHYSetShortRAMAddr(WRITE_BBREG1, 0x00);
#if defined(__PIC32MX__)
        elapsed = (DWORD)_CP0_GET_COUNT() - pauseStart;
        if (elapsed > rxStats.corePauseMax)
            rxStats.corePauseMax = elapsed;
#endif
	}
	else
	{
		RX_STAT_INC(fullDrops);
		// No free RX bank.
		//flush the buffer
		PHYSetShortRAMAddr(WRITE_RXFLUSH,0x01);
#if defined(ENABLE_SECURITY)
		MRF24J40Status.bits.RX_SECURITY = 0;
#if !defined(TARGET_SMALL)
		MRF24J40Status.bits.RX_IGNORE_SECURITY = 0;
#endif
#endif
	}//end of RX_BUFFERED check
    return;
rxSpiAbort:
#if RADIO_SPI_GUARD
    ++rxStats.spiFrameAborts;
    RadioSpiLatchFault();
#endif
    return;
//	MIWI_TICK fnEnd = MiWi_TickGet();
//	uint32_t fnElapsed = MiWi_TickGetDiff(fnEnd, fnStart);
//	unsigned long fnElapsed_ms = TICK_TO_MS(fnElapsed);
//
//	// For debugging, buffer this value for later
//	 printf("RX interrupt took %lu ticks (%lu ms)\r\n", (unsigned long)fnElapsed, fnElapsed_ms);
}
static void HandleMRF24J40TXInterrupt(void)
{
//	MIWI_TICK fnStart = MiWi_TickGet();
#if defined(__PIC32MX__) && !defined(TARGET_SMALL)
    /* Ignore late status after timeout or cancellation. */
    BYTE activeTx = MRF24J40Status.bits.TX_BUSY;
#endif
//	CheckPacketACK(); //No need

	failureCounter = 0;
//    printf("Handling tx interrupt\r\n");
#ifndef TARGET_SMALL
	//if we were waiting for an ACK
	if(MRF24J40Status.bits.TX_PENDING_ACK)
	{
		BYTE_VAL results;

		//read out the results of the transmission
		results.Val = PHYGetShortRAMAddr(READ_TXSR);
        if (RADIO_SPI_FAILED())
        {
            MRF24J40Status.bits.TX_FAIL = 1;
            MRF24J40Status.bits.TX_PENDING_ACK = 0;
#if defined(__PIC32MX__)
            if (activeTx && asyncTxResult != MRF_TX_PENDING)
                syncTxSnapshot = MRF_SAMPLE_SPI_FAULT;
            FailPendingAsyncSpi();
#endif
            MRF24J40Status.bits.TX_BUSY = 0;
            return;
        }
#if defined(__PIC32MX__)
        if (activeTx)
        {
            WORD sample = MRF_TXSTAT_VALID | results.Val;
            if (asyncTxResult == MRF_TX_PENDING)
                asyncTxSnapshot = sample;
            else
                syncTxSnapshot = sample;
        }
#endif

		if(results.bits.b0 == 1)
		{
			//the transmission wasn't successful and the number
			//of retries is located in bits 7-6 of TXSR
			MRF24J40Status.bits.TX_FAIL = 1;
		}

		//transmission finished
		//clear that I am pending an ACK, already got it
		MRF24J40Status.bits.TX_PENDING_ACK = 0;

	}
#endif
#if defined(__PIC32MX__)
    if (asyncTxResult == MRF_TX_PENDING)
        asyncTxResult = MRF24J40Status.bits.TX_FAIL ? MRF_TX_FAILED : MRF_TX_OK;
#endif
    MRF24J40Status.bits.TX_BUSY = 0;
//	MIWI_TICK fnEnd = MiWi_TickGet();
//	uint32_t fnElapsed = MiWi_TickGetDiff(fnEnd, fnStart);
//	unsigned long fnElapsed_ms = TICK_TO_MS(fnElapsed);

	// For debugging, buffer this value for later
//	 printf("TX interrupt took %lu ticks (%lu ms)\r\n", (unsigned long)fnElapsed, fnElapsed_ms);

}

//#include "mla/middleware/WirelessProtocols/SymbolTime.h"
//extern volatile BOOL JoiningNetwork;

 
MIWI_TICK isrStart, isrEnd;
    /*********************************************************************
     * void HighISR(void)
     *
     * Overview:        This is the interrupt handler for the MRF24J40 and
     *                  P2P stack. 
     *
     * PreCondition:    None
     *
     * Input:           None
     *
     * Output:          None
     *
     * Side Effects:    Various flags and registers set.
     *
     ********************************************************************/
    #if defined(__18CXX)
        #pragma interruptlow HighISR
        void HighISR(void)
    #elif defined(__XC8)
        void __interrupt(high_priority) HighISR(void)
    #elif defined(__dsPIC30F__) || defined(__dsPIC33F__) || defined(__PIC24F__) || defined(__PIC24FK__) || defined(__PIC24H__)
        void _ISRFAST __attribute__((interrupt, auto_psv)) _INT1Interrupt(void)
    #elif defined(__PIC32MX__)
        #if defined(WIRELESS_EVAL_BOARD)
            void __ISR(_EXTERNAL_2_VECTOR, ipl4) _INT2Interrupt(void)
        #else
            void __ISR(_EXTERNAL_1_VECTOR, ipl4) _INT1Interrupt(void)
        #endif
    #elif defined(__PIC32MZ__)
//        void __ISR(_EXTERNAL_2_VECTOR, ipl4srs) _INT2Interrupt(void)
//        void __ISR(_EXTERNAL_3_VECTOR, ipl4srs) _INT3Interrupt(void) //For CURIOSITY V2
        void __ISR(_EXTERNAL_3_VECTOR, IPL4AUTO) _INT3Interrupt(void) //For CURIOSITY V2
    #else
        void _ISRFAST _INT1Interrupt(void)
    #endif
    {
#if defined(__PIC32MX__) && defined(MRF24J40)
    DWORD isrStartCount = (DWORD)_CP0_GET_COUNT();
    DWORD isrElapsed;
#endif
    InterruptHandling();
#if defined(__PIC32MX__) && defined(MRF24J40)
    isrElapsed = (DWORD)_CP0_GET_COUNT() - isrStartCount;
    if (isrElapsed > rxStats.coreIsrMax)
        rxStats.coreIsrMax = isrElapsed;
#endif

} //end of interrupt handler
    
    void InterruptHandling(void)
    {
//        isrStart = MiWi_TickGet();
    
        if (RADIO_SPI_FAILED()) { RFIE = 0; return; }
        if(RFIE && RFIF)
        {  
            BYTE i;
            BYTE j;
              
            #if RADIO_SPI_GUARD
            radioIrqInHandler = TRUE;
            #endif

            //clear the interrupt flag as soon as possible such that another interrupt can
            //occur quickly.
            RFIF = 0;
            LED2 ^= 1;

            //create a new scope for the MRF24J40 interrupts so that we can clear the interrupt
            //flag quickly and then handle the interrupt that we have already received
            {
//                MRF24J40_IFREG flags;
    
                //read the interrupt status register to see what caused the interrupt        
                flags.Val=PHYGetShortRAMAddr(READ_ISRSTS);
                if (RADIO_SPI_FAILED())
                {
                    #if RADIO_SPI_GUARD
                    RadioIrqFinish(FALSE);
                    #endif
                    return;
                }

                if(flags.bits.RF_TXIF)
                {
//                    flags_bits_RF_TXIF = TRUE;
                    HandleMRF24J40TXInterrupt();
//                    (void)PHYGetShortRAMAddr(READ_TXSR);  // Acknowledge TX complete
                    
                }
                    
                if(!RADIO_SPI_FAILED() && flags.bits.RF_RXIF)
                {
//                    flags_bits_RF_RXIF = TRUE;
#if defined(__PIC32MX__)
                    MIWI_TICK rxStart;
                    MIWI_TICK rxEnd;
                    DWORD rxElapsed;
                    DWORD coreStart, coreElapsed;
                    rxStart = MiWi_TickGet();
                    coreStart = (DWORD)_CP0_GET_COUNT();
                    HandleMRF24J40RXInterrupt();
                    coreElapsed = (DWORD)_CP0_GET_COUNT() - coreStart;
                    rxEnd = MiWi_TickGet();
                    if (coreElapsed > rxStats.coreRxMax)
                        rxStats.coreRxMax = coreElapsed;
                    rxStats.coreRxTotal += coreElapsed;
                    ++rxStats.coreRxSamples;
                    rxElapsed = MiWi_TickGetDiff(rxEnd, rxStart);
                    if (rxElapsed > rxStats.maxRxTicks)
                        rxStats.maxRxTicks = rxElapsed;
#else
                    HandleMRF24J40RXInterrupt();
#endif
//                    PHYSetShortRAMAddr(WRITE_RXFLUSH, 0x01);  // Acknowledge RX by flushing FIFO
                            
                } //end of RXIF check
                            
    START_OF_SEC_INT:
                if( !RADIO_SPI_FAILED() && flags.bits.SECIF )
                {
//                    flags_bits_RF_SECIF = TRUE;
                    HandleMRF24J40SecurityInterrupt();
//                    PHYSetShortRAMAddr(WRITE_SECCR0, 0x80);  // Ignore secured packet
//                    BYTE secStatus = PHYGetShortRAMAddr(READ_SECISR);
//                    PHYSetShortRAMAddr(READ_SECISR, secStatus);  // Clear SECIF
                }
            } //end of scope of RF interrupt handler
            #if RADIO_SPI_GUARD
            RadioIrqFinish(flags.bits.RF_TXIF || flags.bits.RF_RXIF || flags.bits.SECIF);
            #endif
        } //end of if(RFIE && RFIF)

    END_OF_RF_INT:
    #if defined(__18CXX)
        //check to see if the symbol timer overflowed
        if(TMR_IF)
        {
            if(TMR_IE)
            {
                /* there was a timer overflow */
                TMR_IF = 0;
                timerExtension1++;
                if(timerExtension1 == 0)
                {
                    timerExtension2++;
                }
            }
        }

//        UserInterruptHandler();
    #endif

//        isrEnd = MiWi_TickGet();
//        uint32_t elapsed = MiWi_TickGetDiff(isrEnd, isrStart);
//        unsigned long elapsed_ms = TICK_TO_MS(elapsed);
////         Debug info AFTER handling everything
//        printf("[INT] RF_INT_PIN: %d, ISR took %lu ticks (%lu ms)\r\n",
//               RF_INT_PIN, (unsigned long)elapsed, elapsed_ms);
        return;
        
    }
                
    
#if defined(__18CXX)
    #pragma code highVector=0x08
    void HighVector (void)
                {  
        _asm goto HighISR _endasm
                            }
    #pragma code /* return to default code section */
                    
    #pragma code lowhVector=0x18
    void LowVector (void)
                            {
        _asm goto HighISR _endasm
                            }
    #pragma code /* return to default code section */
#elif defined(__XC8)
    void __interrupt(low_priority) LowISR(void) {
        // Low-priority interrupt service routine
        Nop();
    }
#endif

                                
void HandlePacketReception(void)
{
    BYTE savedRFIE;
    savedRFIE = RFIE;
    RFIE = 0;
    HandleMRF24J40RXInterrupt();
    RADIO_RESTORE_RFIE(savedRFIE);
}
void HandleSecurity()
{
    BYTE FrameControl, i, j;

        if( flags.bits.SECIF )
        {
//                printf("[DEBUG] Security Interrupt Triggered (SECIF Set)\n");
        BYTE secStatus = PHYGetShortRAMAddr(0x32);  // Read Security ISR
//                printf("[DEBUG] Security Status Register: 0x%02X\n", secStatus);

        PHYSetShortRAMAddr(0x32, secStatus);  // Clear Security Interrupt

//                BYTE seccr2 = PHYGetShortRAMAddr(0x21);
//                if (!(seccr2 & 0x80))
//                {
//                    printf("[WARNING] Security Processing is DISABLED. Ignoring SECIF.\n");
//                    return;
//                }


            #ifdef ENABLE_SECURITY

                if( MRF24J40Status.bits.TX_BUSY )
                {
                    MRF24J40Status.bits.RX_IGNORE_SECURITY = 1;
                    PHYSetShortRAMAddr(WRITE_SECCR0, 0x80);
                    PHYSetShortRAMAddr(WRITE_RXFLUSH,0x01);
                return;
                }

                #ifndef TARGET_SMALL

                    // all the code below is to check the key sequence
                    // number

                    i = 6;
                    FrameControl = PHYGetLongRAMAddr(0x301);
                    if( (FrameControl & 0x40) == 0 ) // intra PAN?
                    {
                        i += 2;
                    }

                    FrameControl = PHYGetLongRAMAddr(0x302);
                    if( (FrameControl & 0x0C) == 0x0C )
                    {
                        i += 8;
                    }
                    else
                    {
                        i += 2;
                    }

                    // wait until the key sequence number is available
                    for(j = 0; j < i + 10; j++)
                    {
                        PHYGetLongRAMAddr(0x301+j);
                    }

                    // get key sequence number
                    j = PHYGetLongRAMAddr(0x30C + i);

                    if( j != myKeySequenceNumber )
                    {
//                            printf("[WARNING] Invalid Key Sequence! Ignoring Packet.\n");
                        PHYSetShortRAMAddr(WRITE_SECCR0, 0x80); // ignore the packet
                        MRF24J40Status.bits.RX_IGNORE_SECURITY = 1;
                    }

            #endif
                    if( MRF24J40Status.bits.RX_IGNORE_SECURITY == 0 )
                {
//                        printf("[INFO] Security Key Applied - Triggering Decryption\n");
                    // supply the key
                    for(i = 0; i < 16; i++)
                    {
                        PHYSetLongRAMAddr(0x2B0 + i, mySecurityKey[i]);
                    }
                    MRF24J40Status.bits.RX_SECURITY = 1;

                    // set security level and trigger the decryption
                    PHYSetShortRAMAddr(WRITE_SECCR0, mySecurityLevel << 3 | 0x40);
                }
            #else
//                    printf("[WARNING] Security Not Enabled - Ignoring Packet\n");
                PHYSetShortRAMAddr(WRITE_SECCR0, 0x80); // ignore the packet
                //MRF24J40Status.bits.RX_IGNORE_SECURITY = 1;
            #endif 
        }                

    return;
}

        #ifdef ENABLE_SECURITY
            BOOL ProcessSecurityHeader(BYTE RxBank)
            {
                BYTE i, j;
                BYTE DecryptionStatus = PHYGetShortRAMAddr(READ_SECISR);

                MRF24J40Status.bits.RX_SECURITY = 0;
                        
                if (DecryptionStatus & 0x02)
                {
                    return FALSE;  // ? Security processing failed
                }
                        
                i = 6;
                if (!(PHYGetLongRAMAddr(0x301) & 0x40)) i += 2;  // ? Check intra-PAN
                            
                if ((PHYGetLongRAMAddr(0x302) & 0x0C) == 0x0C) i += 8;
                else i += 2;
                            
                // ? Get Source Address
                for (j = 0; j < 8; j++) 
                    {
                    tmpSourceLongAddress[j] = PHYGetLongRAMAddr(0x300 + i + j);
                    }
                            
                // ? Get Frame Counter
                for (j = 0; j < 4; j++) 
                {
                    tmpFrameCounter.v[j] = PHYGetLongRAMAddr(0x308 + i + j);
                }

                // ? Validate Frame Counter to prevent replay attacks
                for (i = 0; i < CONNECTION_SIZE; i++)
                {
                    if (ConnectionTable[i].status.bits.isValid && 
                        isSameAddress(ConnectionTable[i].Address, tmpSourceLongAddress))
                    {
                        break;
            }
                }
            
                if (i < CONNECTION_SIZE)
                {
                    if (IncomingFrameCounter[i].Val > tmpFrameCounter.Val)
                    {
                        return FALSE;  // ? Discard old/replayed frames
                    }
                    IncomingFrameCounter[i].Val = (tmpFrameCounter.Val == 0xFFFFFFFF) ? 0 : tmpFrameCounter.Val;
                }

                return TRUE;
            }
        #endif
            void ResetMRF24J40(void)
            {
                InitMRF24J40();
                MiMAC_SetAltAddress(myNetworkAddress.v, MAC_PANID.v);
            }

        // Function to perform MRF24J40 diagnostic at initialization
//        void MRF24J40_PerformDiagnostics()
//        {
//            printf("\n--- MRF24J40 Initialization Diagnostics ---\n");
//        
//            // **1. Check CRC Filtering**
//            uint8_t rxmcr = PHYGetShortRAMAddr(READ_RXMCR);
//            printf("RXMCR Register (CRC Config): 0x%02X\n", rxmcr);
//            if ((rxmcr & 0x01) == 0) {
//                printf("? CRC filtering is ENABLED.\n");
//            } else {
//                printf("?? Warning: CRC filtering is DISABLED!\n");
//            }
//        
//            // **2. Check CRC Error Status**
//            uint8_t rxflush = PHYGetShortRAMAddr(READ_RXFLUSH);
//            printf("RXFLUSH Register: 0x%02X\n", rxflush);
//            if (rxflush & 0x02) {
//                printf("?? CRC Error Detected: Packets are being discarded.\n");
//            } else {
//                printf("? No CRC errors detected.\n");
//            }
//    
//            // **3. Check Transmission Power Level**
//            uint8_t rfcon3 = PHYGetLongRAMAddr(RFCTRL3);
//            printf("RFCON3 Register (TX Power): 0x%02X\n", rfcon3);
//            uint8_t powerLevel = rfcon3 & 0x0F;
//            printf("Current TX Power Level: %d\n", powerLevel);
//            if (powerLevel == 0x00) {
//                printf("?? Warning: TX power is set to MINIMUM.\n");
//            } else {
//                printf("? TX Power Level is correctly set.\n");
//            }
//    
//            // **4. Check Transmission Status**
//            uint8_t txncon = PHYGetShortRAMAddr(READ_TXSTATE0);
//            printf("TXNCON Register (Transmission Status): 0x%02X\n", txncon);
//            if (txncon & 0x08) {
//                printf("?? Transmission is currently in progress...\n");
//            } else {
//                printf("? Transmission is complete or idle.\n");
//            }
//    
//            printf("--- End of MRF24J40 Diagnostics ---\n\n");
//        }
        
        /**
                    Power Level (dBm) Mapping
                        RFCON3(Bits [3:0])   |     Transmit Power (dBm)
                        0x00                 |           -30 dBm (Minimum Power)
                        0x01                 |           -20 dBm
                        0x02                 |           -10 dBm
                        0x03                 |           0 dBm (Maximum Power)
                        ? Setting RFCON3 = 0x03 configures MRF24J40 to the highest TX power of 0 dBm.
         **/
//        void SetMaxTxPower()
//        {
//            uint8_t rfcon3 = PHYGetLongRAMAddr(RFCTRL3);  // Read current value
//            PHYSetLongRAMAddr(RFCTRL3, (rfcon3 & 0xF0) | 0x03);  // Set TX power to 0 dBm
//            printf("\r\n? TX Power Level Set to Maximum (0 dBm).\n");
//        }

#else

    /*******************************************************************
     * C18 compiler cannot compile an empty C file. define following 
     * bogus variable to bypass the limitation of the C18 compiler if
     * a different transceiver is chosen.
     ******************************************************************/
    extern char bogusVariable;
#endif

