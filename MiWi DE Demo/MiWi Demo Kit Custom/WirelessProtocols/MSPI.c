/********************************************************************
* FileName:		MSPI.c
* Dependencies: MSPI.h
* Processor:	PIC18, PIC24F, PIC32, dsPIC30, dsPIC33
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
* SOFTWARE AND DOCUMENTATION ARE PROVIDED “AS IS” WITHOUT WARRANTY OF ANY 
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
*   Configures and enables usage of the SPI ports
*
* Change History:
*  Rev   Date         Author    Description
*  0.1   11/09/2006   yfy       Initial revision
*  1.0   01/09/2007   yfy       Initial release
*  2.0   4/15/2009    yfy       MiMAC and MiApp revision
*  3.1   5/28/2010    yfy       MiWi DE 3.1
*  4.1   6/3/2011     yfy       MAL v2011-06
********************************************************************/

/************************ HEADERS **********************************/
#include "SystemProfile.h"
#include "Compiler.h"
#include "GenericTypeDefs.h"
#include "WirelessProtocols/Console.h"
#include "WirelessProtocols/MSPI.h"
#include "MSPI_EEPROM.h"
#include "Transceivers/MRF24J40/MRF24J40_IRQ.h"

#if defined(__PIC32MX__) && defined(WIRELESS_EVAL_BOARD) && defined(HARDWARE_SPI) && defined(MRF24J40) && defined(EEPROM_SHARE_SPI)
#include <cp0defs.h>

/* Debugger-readable counters; time is in CP0 core ticks (SYSCLK/2).
 * Only foreground EEPROM code writes these counters. */
volatile DWORD mspiEepromTransactions;
volatile DWORD mspiEepromMaskMaxTicks;
volatile DWORD mspiEepromPendingIrqs;

volatile DWORD mspiEepromSpiTimeouts, mspiEepromSpiOverflows;

/* PHASE16.7 EEPROM TRANSFER BEGIN */
#define EEPROM_SPI_TIMEOUT_TICKS ((DWORD)(CLOCK_FREQ / 2UL / 10000UL))
BOOL MSPI_EepromTransfer(MSPI_EEPROM_TRANSACTION *transaction, BYTE tx, BYTE *rx)
{
    DWORD start = (DWORD)_CP0_GET_COUNT();
    BYTE received;
    if (transaction->failed) return FALSE;
    if (SPI1STATbits.SPIROV || SPI1STATbits.SPIRBF) goto overflow;
    while (!SPI1STATbits.SPITBE)
    {
        if (SPI1STATbits.SPIROV) goto overflow;
        if ((DWORD)((DWORD)_CP0_GET_COUNT() - start) >= EEPROM_SPI_TIMEOUT_TICKS)
            goto timeout;
    }
    SPI1BUF = tx;
    while (!SPI1STATbits.SPIRBF)
    {
        if (SPI1STATbits.SPIROV) goto overflow;
        if ((DWORD)((DWORD)_CP0_GET_COUNT() - start) >= EEPROM_SPI_TIMEOUT_TICKS)
            goto timeout;
    }
    if (SPI1STATbits.SPIROV) goto overflow;
    received = (BYTE)SPI1BUF;
    if (rx) *rx = received;
    return TRUE;
overflow:
    ++mspiEepromSpiOverflows;
    transaction->failed = TRUE;
    return FALSE;
timeout:
    ++mspiEepromSpiTimeouts;
    transaction->failed = TRUE;
    return FALSE;
}
/* PHASE16.7 EEPROM TRANSFER END */

/* PHASE16 EEPROM GUARD BEGIN */
void MSPI_EepromBegin(MSPI_EEPROM_TRANSACTION *transaction)
{
    transaction->failed = FALSE;
    transaction->savedRFIE = RFIE;
    RFIE = 0;
    transaction->startTick = (DWORD)_CP0_GET_COUNT();
    if (MRF24J40_SpiFaultActive()) transaction->failed = TRUE;
    else MAC_nCS = 0;
}

void MSPI_EepromEnd(const MSPI_EEPROM_TRANSACTION *transaction)
{
    DWORD elapsed;
    MAC_nCS = 1;
    ++mspiEepromTransactions;
    /* Count held-low observations; the radio owner restores INT2 and re-pends if needed. */
    if (transaction->savedRFIE && RF_INT_PIN == 0)
    {
        ++mspiEepromPendingIrqs;
    }
    elapsed = (DWORD)((DWORD)_CP0_GET_COUNT() - transaction->startTick);
    if (elapsed > mspiEepromMaskMaxTicks)
        mspiEepromMaskMaxTicks = elapsed;
    if (transaction->failed) MRF24J40_NotifySharedSpiFault();
    MRF24J40_RestoreInterrupt(transaction->savedRFIE);
}
/* PHASE16 EEPROM GUARD END */
#endif

#if defined(__dsPIC30F__) || defined(__dsPIC33F__) || defined(__PIC24F__) || \
defined(__PIC24FK__) || defined(__PIC24H__) || defined(__PIC32MX__) || defined(__PIC32MZ__)

/************************ FUNCTIONS ********************************/
#define DataRdySPI1() (SPI1STATbits.SPIRBF)
#define ReadSPI1()  (SPI1BUF)
#define putcSPI1(data_out)  do{while(!SPI1STATbits.SPITBE); SPI1BUF=(data_out); }while(0)
unsigned int getcSPI1(void)
{
	while(!DataRdySPI1());		// wait receive data available
	return ReadSPI1();
}

#define DataRdySPI2() (SPI2STATbits.SPIRBF)
#define ReadSPI2()  (SPI2BUF)
#define putcSPI2(data_out)  do{while(!SPI2STATbits.SPITBE); SPI2BUF=(data_out); }while(0)

unsigned int getcSPI2(void)
{
	while(!DataRdySPI2());		// wait receive data available
	return ReadSPI2();			// TODO: use return SPI2BUF; directly?
}

/*********************************************************************
* Function:         void SPIPut(BYTE v)
*
* PreCondition:     SPI has been configured 
*
* Input:		    v - is the byte that needs to be transfered
*
* Output:		    none
*
* Side Effects:	    SPI transmits the byte
*
* Overview:		    This function will send a byte over the SPI
*
* Note:			    None
********************************************************************/
void SPIPut(BYTE v)
{
    BYTE i;
    
    #if !defined(HARDWARE_SPI)
        
        SPI_SDO = 0;
        SPI_SCK = 0;
        
        for(i = 0; i < 8; i++)
        {
            SPI_SDO = (v >> (7-i));      
            SPI_SCK = 1;
            SPI_SCK = 0;  
        }  
        SPI_SDO = 0; 
    #else
    
        #if defined(__PIC32MX__)||defined(__PIC32MZ__)
            putcSPI1(v);
            i = (BYTE)getcSPI1();
        #else
            IFS0bits.SPI1IF = 0;
            i = SPI1BUF;
            SPI1BUF = v;
            while(IFS0bits.SPI1IF == 0){}
        #endif
    #endif
}


/*********************************************************************
* Function:         BYTE SPIGet(void)
*
* PreCondition:     SPI has been configured 
*
* Input:		    none
*
* Output:		    BYTE - the byte that was last received by the SPI
*
* Side Effects:	    none
*
* Overview:		    This function will read a byte over the SPI
*
* Note:			    None
********************************************************************/
BYTE SPIGet(void)
{
    #if !defined(HARDWARE_SPI)
        BYTE i;
        BYTE spidata = 0;

        
        SPI_SDO = 0;
        SPI_SCK = 0;
        
        for(i = 0; i < 8; i++)
        {
            spidata = (spidata << 1) | SPI_SDI;  
            SPI_SCK = 1;
            SPI_SCK = 0; 
        }
        
        return spidata;
    #else 
        #if defined(__PIC32MX__)
            BYTE dummy;

            putcSPI1(0x00);
            dummy = (BYTE)getcSPI1();
            return(dummy);
        #else
            SPIPut(0x00);
            return SPI1BUF;
        #endif
    #endif
}

#if defined(SUPPORT_TWO_SPI)
    /*********************************************************************
    * Function:         void SPIPut2(BYTE v)
    *
    * PreCondition:     SPI has been configured 
    *
    * Input:		    v - is the byte that needs to be transfered
    *
    * Output:		    none
    *
    * Side Effects:	    SPI transmits the byte
    *
    * Overview:		    This function will send a byte over the SPI
    *
    * Note:			    None
    ********************************************************************/
    void SPIPut2(BYTE v)
    {
        BYTE i;
        
        #if !defined(HARDWARE_SPI)
            
            SPI_SDO2 = 0;
            SPI_SCK2 = 0;
            
            for(i = 0; i < 8; i++)
            {
                SPI_SDO2 = (v >> (7-i));      
                SPI_SCK2 = 1;
                SPI_SCK2 = 0;  
            }  
            SPI_SDO2 = 0; 
        #else
        
            #if defined(__PIC32MX__)||defined(__PIC32MZ__)
                putcSPI2(v);
                i = (BYTE)getcSPI2();
            #else
                IFS2bits.SPI2IF = 0;
                i = SPI2BUF;
                SPI2BUF = v;
                while(IFS2bits.SPI2IF == 0){}
            #endif
        #endif
    }
    
    
    /*********************************************************************
    * Function:         BYTE SPIGet2(void)
    *
    * PreCondition:     SPI has been configured 
    *
    * Input:		    none
    *
    * Output:		    BYTE - the byte that was last received by the SPI
    *
    * Side Effects:	    none
    *
    * Overview:		    This function will read a byte over the SPI
    *
    * Note:			    None
    ********************************************************************/
    BYTE SPIGet2(void)
    {
        #if !defined(HARDWARE_SPI)
            BYTE i;
            BYTE spidata = 0;
    
            SPI_SDO2 = 0;
            SPI_SCK2 = 0;
            
            for(i = 0; i < 8; i++)
            {
                spidata = (spidata << 1) | SPI_SDI2;  
                SPI_SCK2 = 1;
                SPI_SCK2 = 0; 
            }
            
            return spidata;
        #else 
            #if defined(__PIC32MX__)
                BYTE dummy;
    
                putcSPI2(0x00);
                dummy = (BYTE)getcSPI2();
                return(dummy);
            #else
                SPIPut2(0x00);
                return SPI2BUF;
            #endif
        #endif
    }
#endif    
    

#elif defined(__18CXX) || defined(__XC8)
    extern void LCDDisplay(char *text, BYTE value, WORD delay);
/************************ FUNCTIONS ********************************/
 
/*********************************************************************
* Function:         void SPIPut(BYTE v)
*
* PreCondition:     SPI has been configured 
*
* Input:		    v - is the byte that needs to be transfered
*
* Output:		    none
*
* Side Effects:	    SPI transmits the byte
*
* Overview:		    This function will send a byte over the SPI
*
* Note:			    None
********************************************************************/
 void SPIPut(BYTE v)
{
    BYTE i;
    
    #if !defined(HARDWARE_SPI)
        
        SPI_SDO = 0;
        SPI_SCK = 0;
        
        for(i = 0; i < 8; i++)
        {
            SPI_SDO = (v >> (7-i));  
            SPI_SCK = 1;
            SPI_SCK = 0;  
        }  
        SPI_SDO = 0; 
    #else

        PIR1bits.SSPIF = 0;
        i = SSPBUF;
        do
        {
            SSPCON1bits.WCOL = 0;
            SSPBUF = v;
        } while( SSPCON1bits.WCOL );
    
        while( PIR1bits.SSPIF == 0 );
        
    #endif
}

/*********************************************************************
* Function:         BYTE SPIGet(void)
*
* PreCondition:     SPI has been configured 
*
* Input:		    none
*
* Output:		    BYTE - the byte that was last received by the SPI
*
* Side Effects:	    none
*
* Overview:		    This function will read a byte over the SPI
*
* Note:			    None
********************************************************************/
BYTE SPIGet(void)
{
    #if !defined(HARDWARE_SPI)
        BYTE i;
        BYTE spidata = 0;

        
        SPI_SDO = 0;
        SPI_SCK = 0;
        
        for(i = 0; i < 8; i++)
        {
            spidata = (spidata << 1) | SPI_SDI;  
            SPI_SCK = 1;
            SPI_SCK = 0;     
        }
        
        return spidata;
    #else 
   
        SPIPut(0x00);
        return SSPBUF;
    #endif
}


    #if defined(SUPPORT_TWO_SPI)
        /*********************************************************************
        * Function:         void SPIPut2(BYTE v)
        *
        * PreCondition:     SPI has been configured 
        *
        * Input:		    v - is the byte that needs to be transfered
        *
        * Output:		    none
        *
        * Side Effects:	    SPI transmits the byte
        *
        * Overview:		    This function will send a byte over the SPI
        *
        * Note:			    None
        ********************************************************************/
         void SPIPut2(BYTE v)
        {
             int timeout;
            BYTE i;
            
            #if !defined(HARDWARE_SPI)
                
                SPI_SDO2 = 0;
                SPI_SCK2 = 0;
                
                for(i = 0; i < 8; i++)
                {
                    SPI_SDO2 = (v >> (7-i));  
                    SPI_SCK2 = 1;
                    SPI_SCK2 = 0;  
                }  
                SPI_SDO2 = 0; 
            #else

                //Reset the Global interrupt pin
                //SPI2SSPIF = 0;
                PIR3bits.SSP2IF = 0;
                do
                {
                    //SPI2WCOL = 0;
                    SSP2CON1bits.WCOL = 0;
            		//Reset write collision bit
                    //SPI2SSPBUF = v;
                    SSP2BUF = v;
            		//load the buffer
                //} while( SPI2WCOL );
                } while( SSP2CON1bits.WCOL );
            	
            	//perform write again if write collision occurs
                //while( SPI2SSPIF == 0 );
//                while( PIR3bits.SSP2IF == 0 );//original
                timeout = 10000;
                while(PIR3bits.SSP2IF == 0 && --timeout);
                if(timeout == 0)
                {
                    // SPI2 failed to transfer. Reset and notify.
                    SSP2CON1bits.SSPEN = 0;  // Disable SPI2
                    SSP2CON1bits.SSPEN = 1;  // Re-enable SPI2
                    // Optionally display error or increment error count
                     LCDDisplay((char*)"SPI2 Timeout", 0, 500);
                    // ++spi2_error_counter;
                    return; // Exit early on error!
                }
                
            	//Wait until interrupt is received from the MSSP module
            	//SPI2SSPIF = 0;
            	PIR3bits.SSP2IF = 0;
            	//Reset the interrupt
            	
            #endif
        }
        
        /*********************************************************************
        * Function:         BYTE SPIGet2(void)
        *
        * PreCondition:     SPI has been configured 
        *
        * Input:		    none
        *
        * Output:		    BYTE - the byte that was last received by the SPI
        *
        * Side Effects:	    none
        *
        * Overview:		    This function will read a byte over the SPI
        *
        * Note:			    None
        ********************************************************************/
        BYTE SPIGet2(void)
        {
            #if !defined(HARDWARE_SPI)
                BYTE i;
                BYTE spidata = 0;
        
                
                SPI_SDO2 = 0;
                SPI_SCK2 = 0;
                
                for(i = 0; i < 8; i++)
                {
                    spidata = (spidata << 1) | SPI_SDI2;  
                    SPI_SCK2 = 1;
                    SPI_SCK2 = 0;     
                }
                
                return spidata;
            #else 
           
                SPIPut2(0x00);
                return SSP2BUF;
            #endif
        }
    #endif

#else
    #error Unknown processor.  See Compiler.h
#endif





