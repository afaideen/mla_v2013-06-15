/* Cooperative network-freezer persistence for the PIC32MX MiWi PRO PAN.
 * Include after SystemProfile/ConfigApp so board macros are established.
 * Foreground only; no API may be called from an ISR. */
#ifndef MIWI_CUSTOM_NVM_ASYNC_H
#define MIWI_CUSTOM_NVM_ASYNC_H

#include "GenericTypeDefs.h"

#if defined(__PIC32MX__) && defined(WIRELESS_EVAL_BOARD) && defined(HARDWARE_SPI) && defined(MRF24J40) && defined(EEPROM_SHARE_SPI) && defined(ENABLE_NVM) && defined(USE_EXTERNAL_EEPROM) && defined(PROTOCOL_MIWI_PRO) && defined(NWK_ROLE_COORDINATOR) && !defined(USE_EXTERNAL_SPIFLASH)
#define NVM_ASYNC_ENABLED 1
#define NVM_JOURNAL_HOME_SIZE 112

/* A successful enqueue owns a snapshot; it does not assert durability.
 * Completion includes durable journal commit, home replay and journal clear.
 * Retry later when busy. The synchronous API is an ordering barrier. */
BOOL NVMAsyncSchedule(const BYTE *source, WORD addr, WORD count);
BOOL NVMAsyncBusy(void);
void NVMAsyncTask(void);
void NVMAsyncFlush(void);
BOOL NVMJournalFactoryReset(void);
extern volatile DWORD nvmJournalRecovered, nvmJournalFormats;
extern volatile DWORD nvmAsyncAccepted;
extern volatile DWORD nvmAsyncCompleted;
extern volatile DWORD nvmAsyncFailed;
extern volatile DWORD nvmAsyncRejected;
extern volatile DWORD nvmAsyncBusyPolls;
extern volatile DWORD nvmAsyncPages;
extern volatile DWORD nvmAsyncFlushes;
#endif

#endif
