/* PIC32MX MRF24J40 INT2 coordination, independent of legacy SPI guards.
 * Restore only after SPI is idle with both chip selects high.
 * A saved zero or latched radio SPI fault must keep INT2 disabled. */
#ifndef MIWI_CUSTOM_MRF24J40_IRQ_H
#define MIWI_CUSTOM_MRF24J40_IRQ_H
#include "GenericTypeDefs.h"

BOOL MRF24J40_SpiFaultActive(void);
void MRF24J40_NotifySharedSpiFault(void);
void MRF24J40_RestoreInterrupt(BYTE saved);
extern volatile DWORD radioIrqRestoreKicks;
extern volatile DWORD radioIrqTailKicks;
extern volatile DWORD radioIrqDeferred;
extern volatile DWORD radioIrqEmptySnapshots;
extern volatile DWORD radioIrqStuckFaults;
#endif
