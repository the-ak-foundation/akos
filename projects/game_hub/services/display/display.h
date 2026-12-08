/**
 ******************************************************************************
 * @file    display.h
 * @brief   Display
 *
 * @module  Game Hub - Display
 ******************************************************************************
 */

#ifndef DISPLAY_H
#define DISPLAY_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                       FUNCTION PROTOTYPES
==================================================================================================*/
bool display_init(void);
bool display_present(void);
bool display_set_power(bool on);
bool display_set_invert(bool invert);
bool display_set_contrast(uint8_t level);

#ifdef __cplusplus
}
#endif

#endif
