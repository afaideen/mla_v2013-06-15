/* Phase 16.7: sticky foreground EEPROM fault; reset/service required. */
#ifndef MIWI_CUSTOM_NVM_FAULT_H
#define MIWI_CUSTOM_NVM_FAULT_H
#include "GenericTypeDefs.h"
#if defined(__PIC32MX__) && defined(WIRELESS_EVAL_BOARD) && defined(HARDWARE_SPI) && defined(MRF24J40) && defined(EEPROM_SHARE_SPI) && defined(ENABLE_NVM) && defined(USE_EXTERNAL_EEPROM) && !defined(USE_EXTERNAL_SPIFLASH)
#define NVM_FAULT_ENABLED 1
#endif
enum { NVM_FAULT_NONE, NVM_FAULT_SPI, NVM_FAULT_WIP, NVM_FAULT_WEL, NVM_FAULT_VERIFY, NVM_FAULT_JOURNAL };
extern volatile BYTE nvmFaultCode;
extern volatile DWORD nvmFaults;
BOOL NVMFaultActive(void);
BOOL NVMReadChecked(BYTE *dest, WORD addr, WORD count);
BOOL NVMWriteChecked(const BYTE *source, WORD addr, WORD count);
#endif
