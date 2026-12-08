/**
 ******************************************************************************
 * @file    eeprom.c
 * @brief   STM32L151 internal data EEPROM driver
 *
 * @module  Game Hub - EEPROM
 ******************************************************************************
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "eeprom.h"

#include "stm32l1xx.h"

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/
#define EEPROM_PEKEY1          (0x89ABCDEFu)
#define EEPROM_PEKEY2          (0x02030405u)
#define EEPROM_TIMEOUT_LOOPS   (200000u)
#define EEPROM_ERROR_FLAGS     (FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_SIZERR)
/* OPTVERR can stay set after reset on STM32L1; clear it but never treat it as a write error. */
#define EEPROM_CLEAR_FLAGS     (EEPROM_ERROR_FLAGS | FLASH_SR_OPTVERR)

/*==================================================================================================
*                                        PRIVATE FUNCTIONS
==================================================================================================*/
static bool eeprom_range_valid(uint16_t offset, size_t size) {
    return (size <= EEPROM_SIZE) && ((uint32_t)offset + size <= EEPROM_SIZE);
}

static bool eeprom_wait_ready(void) {
    for (uint32_t loop = 0u; loop < EEPROM_TIMEOUT_LOOPS; loop++) {
        if ((FLASH->SR & FLASH_SR_BSY) == 0u) {
            return (FLASH->SR & EEPROM_ERROR_FLAGS) == 0u;
        }
    }
    return false;
}

static void eeprom_unlock(void) {
    if ((FLASH->PECR & FLASH_PECR_PELOCK) != 0u) {
        FLASH->PEKEYR = EEPROM_PEKEY1;
        FLASH->PEKEYR = EEPROM_PEKEY2;
    }
}

static void eeprom_lock(void) {
    FLASH->PECR |= FLASH_PECR_PELOCK;
}

/*==================================================================================================
*                                         GLOBAL FUNCTIONS
==================================================================================================*/
bool eeprom_read(uint16_t offset, void *data, size_t size) {
    const volatile uint8_t *source = (const volatile uint8_t *)(FLASH_EEPROM_BASE + offset);
    uint8_t *destination = (uint8_t *)data;

    if ((data == NULL) || !eeprom_range_valid(offset, size)) {
        return false;
    }
    for (size_t index = 0u; index < size; index++) {
        destination[index] = source[index];
    }
    return true;
}

bool eeprom_write(uint16_t offset, const void *data, size_t size) {
    volatile uint8_t *target = (volatile uint8_t *)(FLASH_EEPROM_BASE + offset);
    const uint8_t *source = (const uint8_t *)data;
    bool ok = true;

    if ((data == NULL) || !eeprom_range_valid(offset, size)) {
        return false;
    }
    (void)eeprom_wait_ready();
    FLASH->SR = EEPROM_CLEAR_FLAGS;
    eeprom_unlock();
    for (size_t index = 0u; index < size; index++) {
        /* Skip unchanged bytes: saves EEPROM wear and about 3 ms per byte. */
        if (target[index] == source[index]) {
            continue;
        }
        /* With FTDW cleared, a byte write erases and programs the cell in one step. */
        target[index] = source[index];
        if (!eeprom_wait_ready()) {
            FLASH->SR = EEPROM_CLEAR_FLAGS;
            ok = false;
            break;
        }
    }
    eeprom_lock();
    return ok;
}
