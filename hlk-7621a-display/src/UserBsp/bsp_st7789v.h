/**
 * @file bsp_st7789v.h
 * @brief Controls a single ST7789V test pattern session.
 */
#ifndef __BSP_ST7789V_H__
#define __BSP_ST7789V_H__

#include "User_global.h"

void BspSt7789vStop(int32_t s32Signal);
int32_t BspSt7789vRun(uint8_t u8UseCs, uint8_t u8Full);

#endif /* __BSP_ST7789V_H__ */
