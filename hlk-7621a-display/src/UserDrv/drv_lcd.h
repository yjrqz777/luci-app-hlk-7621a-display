/**
 * @file drv_lcd.h
 * @brief Provides exclusive access to the panel GPIO lines and software SPI bus.
 */
#ifndef __DRV_LCD_H__
#define __DRV_LCD_H__

#include "User_global.h"

int32_t DrvLcdOpen(uint8_t u8UseCs);
int32_t DrvLcdSet(uint64_t u64Mask, uint64_t u64Bits);
int32_t DrvLcdWriteByte(uint8_t u8Value);
void DrvLcdClose(void);

#endif /* __DRV_LCD_H__ */
