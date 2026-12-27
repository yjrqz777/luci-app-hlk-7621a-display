/**
 * @file bsp_st7789v.h
 * @brief Controls the ST7789V panel session and window pixel transfers.
 */
#ifndef __BSP_ST7789V_H__
#define __BSP_ST7789V_H__

#include "User_global.h"

void BspSt7789vStop(int32_t s32Signal);
int32_t BspSt7789vRun(uint8_t u8UseCs, uint8_t u8Full);
int32_t BspSt7789vOpen(uint8_t u8UseCs);
int32_t BspSt7789vSetWindow(uint16_t u16X0, uint16_t u16Y0,
                            uint16_t u16Width, uint16_t u16Height);
int32_t BspSt7789vWritePixels(const uint16_t * pu16Pixels, uint32_t u32Count);
int32_t BspSt7789vClose(void);

#endif /* __BSP_ST7789V_H__ */
