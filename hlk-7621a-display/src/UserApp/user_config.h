/**
 * @file user_config.h
 * @brief Maps the HLK-7621A V2.5 JP3 header to the F407 panel configuration.
 */
#ifndef __USER_CONFIG_H__
#define __USER_CONFIG_H__

#define LCD_BOARD_NAME     "hilink,hlk-7621a-evb"
#define LCD_CHIP_PATH      "/dev/gpiochip1"
#define LCD_CHIP_LABEL     "1e000600.gpio-bank1"
#define LCD_BANK_BASE      (32u)

#define LCD_BLK_GPIO       (43u) /* JP3-3, active-high enable only. */
#define LCD_RESET_GPIO     (44u) /* JP3-4. */
#define LCD_SCK_GPIO       (45u) /* JP3-7. */
#define LCD_MOSI_GPIO      (46u) /* JP3-10. */
#define LCD_DC_GPIO        (47u) /* JP3-9. */
#define LCD_CS_GPIO        (48u) /* JP3-12, optional active-low select. */

/* GPIO v2 masks index the requested lines, not the chip's pin numbers. */
#define LCD_BLK            (1ULL << 0)
#define LCD_RESET          (1ULL << 1)
#define LCD_SCK            (1ULL << 2)
#define LCD_MOSI           (1ULL << 3)
#define LCD_DC             (1ULL << 4)
#define LCD_CS             (1ULL << 5)

#define LCD_WIDTH          (320u)
#define LCD_HEIGHT         (240u)
#define LCD_MADCTL         (0x70u) /* F407 USE_HORIZONTAL = 2. */

#endif /* __USER_CONFIG_H__ */
