/**
 * @file drv_lcd.c
 * @brief Drives the HLK-7621A JP3 panel signals through GPIO character device v2.
 */
#include "drv_lcd.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int32_t s32LineFd = -1;

/**
 * @brief Reserves the verified bank and initializes the outputs in one request.
 * @param[in] u8UseCs Nonzero only if JP3-12 is wired to the panel CS input.
 * @return Zero on success or -1 with errno set on failure.
 */
int32_t DrvLcdOpen(uint8_t u8UseCs)
{
    struct gpiochip_info tInfo = {0};
    struct gpio_v2_line_request tRequest =
    {
        .consumer = "hlk-display",
        .offsets = {LCD_BLK_GPIO - LCD_BANK_BASE, LCD_RESET_GPIO - LCD_BANK_BASE,
                    LCD_SCK_GPIO - LCD_BANK_BASE, LCD_MOSI_GPIO - LCD_BANK_BASE,
                    LCD_DC_GPIO - LCD_BANK_BASE, LCD_CS_GPIO - LCD_BANK_BASE},
        .num_lines = u8UseCs ? 6u : 5u
    };
    int32_t ChipFd = open(LCD_CHIP_PATH, O_RDONLY | O_CLOEXEC);
    if (ChipFd < 0)
    {
        return -1;
    }

    int32_t Result = ioctl(ChipFd, GPIO_GET_CHIPINFO_IOCTL, &tInfo);
    if (Result == 0 && strcmp(tInfo.label, LCD_CHIP_LABEL) != 0)
    {
        fprintf(stderr, "Expected %s, found %s. No lines requested.\n", LCD_CHIP_LABEL, tInfo.label);
        errno = ENODEV;
        Result = -1;
    }
    if (Result == 0)
    {
        /* Keep CS last so a grounded or absent CS never claims GPIO48. */
        tRequest.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
        tRequest.config.num_attrs = 1;
        tRequest.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
        tRequest.config.attrs[0].attr.values = LCD_RESET | (u8UseCs ? LCD_CS : 0u);
        tRequest.config.attrs[0].mask = (1ULL << tRequest.num_lines) - 1u;
        Result = ioctl(ChipFd, GPIO_V2_GET_LINE_IOCTL, &tRequest);
    }
    int32_t SavedError = errno;
    close(ChipFd);
    if (Result < 0)
    {
        errno = SavedError;
        return -1;
    }
    s32LineFd = tRequest.fd;
    return 0;
}

/**
 * @brief Updates selected outputs without changing other lines in the request.
 * @param[in] u64Mask Selection bits indexed by request order.
 * @param[in] u64Bits Logical output values for the selected lines.
 * @return Zero on success or -1 with errno set on failure.
 */
int32_t DrvLcdSet(uint64_t u64Mask, uint64_t u64Bits)
{
    struct gpio_v2_line_values tValues = {.bits = u64Bits, .mask = u64Mask};
    return ioctl(s32LineFd, GPIO_V2_LINE_SET_VALUES_IOCTL, &tValues);
}

/**
 * @brief Transmits a byte with the clock initially low and the panel selected.
 * @param[in] u8Value Byte to transmit most significant bit first.
 * @return Zero on success or -1 on a GPIO error.
 */
int32_t DrvLcdWriteByte(uint8_t u8Value)
{
    /* Mode 0: establish MOSI while SCK is low, then clock the MSB first. */
    for (uint8_t Bit = 0x80u; Bit != 0; Bit >>= 1)
    {
        if (DrvLcdSet(LCD_MOSI, (u8Value & Bit) ? LCD_MOSI : 0u) < 0 ||
            DrvLcdSet(LCD_SCK, LCD_SCK) < 0 || DrvLcdSet(LCD_SCK, 0) < 0)
        {
            return -1;
        }
    }
    return 0;
}

/**
 * @brief Releases the requested lines after the caller restores idle levels.
 */
void DrvLcdClose(void)
{
    if (s32LineFd >= 0)
    {
        close(s32LineFd);
        s32LineFd = -1;
    }
}
