/**
 ******************************************************************************
 * @file    eeprom.h
 * @brief   STM32L151 internal data EEPROM driver
 *
 * @module  Game Hub - EEPROM
 ******************************************************************************
 */

#ifndef __EEPROM_H__
#define __EEPROM_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                        DEFINES AND MACROS
==================================================================================================*/

/* STM32L151xB has 4 KB of data EEPROM at 0x08080000. Offsets below are relative to it. */
#define EEPROM_SIZE (4096u)

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
bool eeprom_read(uint16_t offset, void *data, size_t size);
bool eeprom_write(uint16_t offset, const void *data, size_t size);

#ifdef __cplusplus
}
#endif

#endif /* __EEPROM_H__ */
