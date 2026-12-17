/* Foreground EEPROM SPI1 transaction API for PIC32MX Wireless Eval Board.
 * Keep this header independent of legacy _SPI_H_ and board include order.
 * The implementation is only built for the shared-SPI1 target configuration.
 * Both devices must be deselected on entry. Do not nest or call from ISR. */
#ifndef MIWI_CUSTOM_MSPI_EEPROM_H
#define MIWI_CUSTOM_MSPI_EEPROM_H

#include "GenericTypeDefs.h"

typedef struct
{
    BYTE savedRFIE;
    BYTE failed;
    DWORD startTick;
} MSPI_EEPROM_TRANSACTION;

extern volatile DWORD mspiEepromTransactions;
extern volatile DWORD mspiEepromMaskMaxTicks;
extern volatile DWORD mspiEepromPendingIrqs;
extern volatile DWORD mspiEepromSpiTimeouts, mspiEepromSpiOverflows;
BOOL MSPI_EepromTransfer(MSPI_EEPROM_TRANSACTION *transaction, BYTE tx, BYTE *rx);
void MSPI_EepromBegin(MSPI_EEPROM_TRANSACTION *transaction);
void MSPI_EepromEnd(const MSPI_EEPROM_TRANSACTION *transaction);

#endif /* MIWI_CUSTOM_MSPI_EEPROM_H */
