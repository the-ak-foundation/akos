/**
 ******************************************************************************
 * @file    cat_dog_bitmap.h
 * @brief   Cat vs Dog Fight bitmaps
 *
 * @module  Game Hub - Games
 ******************************************************************************
 */

#ifndef __CAT_DOG_BITMAP_H__
#define __CAT_DOG_BITMAP_H__

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                       GLOBAL VARIABLES
==================================================================================================*/

/* Row-major, MSB-first bitmaps (draw with gfx_draw_bitmap_rows). */
extern const uint8_t cat_dog_cat[54];
extern const uint8_t cat_dog_dog[51];
extern const uint8_t cat_dog_fish[5];
extern const uint8_t cat_dog_bone[8];
extern const uint8_t cat_dog_star[7];
extern const uint8_t cat_dog_dust_i[5];
extern const uint8_t cat_dog_dust_ii[5];

#ifdef __cplusplus
}
#endif

#endif /* __CAT_DOG_BITMAP_H__ */
