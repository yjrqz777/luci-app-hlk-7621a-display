/**
 * @file bsp_st7789v.c
 * @brief Initializes the ST7789V and transfers RGB565 color bars or window pixels.
 */
#include "bsp_st7789v.h"
#include "drv_lcd.h"
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

typedef struct tSt7789vCommandDef
{
    uint8_t u8Command;
    uint8_t u8Length;
    uint8_t u8Data[14];
} tSt7789vCommandDef;

/* Match the DEVICE_IC == 0 branch of the working F407 driver. */
static const tSt7789vCommandDef tPanelInit[] =
{
    {0x36, 1, {LCD_MADCTL}},
    {0x3A, 1, {0x05}},
    {0xB2, 5, {0x0C, 0x0C, 0x00, 0x33, 0x33}},
    {0xB7, 1, {0x35}},
    {0xBB, 1, {0x19}},
    {0xC0, 1, {0x2C}},
    {0xC2, 1, {0x01}},
    {0xC3, 1, {0x12}},
    {0xC4, 1, {0x20}},
    {0xC6, 1, {0x0F}},
    {0xD0, 2, {0xA4, 0xA1}},
    {0xE0, 14, {0xD0, 0x04, 0x0D, 0x11, 0x13, 0x2B, 0x3F,
                0x54, 0x4C, 0x18, 0x0D, 0x0B, 0x1F, 0x23}},
    {0xE1, 14, {0xD0, 0x04, 0x0C, 0x11, 0x13, 0x2C, 0x3F,
                0x44, 0x51, 0x2F, 0x1F, 0x1F, 0x20, 0x23}},
    {0x20, 0, {0}},
    {0x29, 0, {0}}
};

static volatile sig_atomic_t s32Stop;
static uint64_t u64CsMask;

/**
 * @brief Requests shutdown without performing I/O in a signal handler.
 * @param[in] s32Signal Termination signal delivered to the process.
 */
void BspSt7789vStop(int32_t s32Signal)
{
    (void)s32Signal;
    s32Stop = 1;
}

static int32_t BspSt7789vDelay(uint32_t u32Ms)
{
    struct timespec tDelay = {.tv_sec = u32Ms / 1000u, .tv_nsec = (u32Ms % 1000u) * 1000000L};
    return s32Stop ? -1 : nanosleep(&tDelay, NULL);
}

static int32_t BspSt7789vCommand(uint8_t u8Command, const uint8_t * pu8Data, uint8_t u8Length)
{
    if (DrvLcdSet(LCD_DC | u64CsMask, 0) < 0 || DrvLcdWriteByte(u8Command) < 0 ||
        DrvLcdSet(LCD_DC, LCD_DC) < 0)
    {
        return -1;
    }
    for (uint8_t i = 0; i < u8Length; ++i)
    {
        if (DrvLcdWriteByte(pu8Data[i]) < 0)
        {
            return -1;
        }
    }
    return u64CsMask ? DrvLcdSet(u64CsMask, u64CsMask) : 0;
}

static int32_t BspSt7789vInit(void)
{
    puts("BLK low for one second, then high.");
    if (BspSt7789vDelay(1000) < 0 || DrvLcdSet(LCD_BLK, LCD_BLK) < 0 ||
        BspSt7789vDelay(20) < 0 || DrvLcdSet(LCD_RESET, 0) < 0 ||
        BspSt7789vDelay(120) < 0 || DrvLcdSet(LCD_RESET, LCD_RESET) < 0 ||
        BspSt7789vDelay(120) < 0 || BspSt7789vCommand(0x11, NULL, 0) < 0 ||
        BspSt7789vDelay(150) < 0)
    {
        return -1;
    }
    for (uint32_t i = 0; i < sizeof(tPanelInit) / sizeof(tPanelInit[0]); ++i)
    {
        if (BspSt7789vCommand(tPanelInit[i].u8Command, tPanelInit[i].u8Data,
                             tPanelInit[i].u8Length) < 0)
        {
            return -1;
        }
    }
    return 0;
}

static int32_t BspSt7789vRange(uint8_t u8Command, uint16_t u16First, uint16_t u16Length)
{
    uint16_t Last = u16First + u16Length - 1u;
    const uint8_t Range[] = {u16First >> 8, u16First & 0xFFu, Last >> 8, Last & 0xFFu};
    return BspSt7789vCommand(u8Command, Range, sizeof(Range));
}

static int32_t BspSt7789vDraw(uint16_t u16Width, uint16_t u16Height)
{
    const uint16_t Colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
    printf("Writing %u x %u RGB565 bars...\n", (unsigned)u16Width, (unsigned)u16Height);
    if (BspSt7789vRange(0x2A, (LCD_WIDTH - u16Width) / 2u, u16Width) < 0 ||
        BspSt7789vRange(0x2B, (LCD_HEIGHT - u16Height) / 2u, u16Height) < 0 ||
        BspSt7789vCommand(0x2C, NULL, 0) < 0 || DrvLcdSet(LCD_DC | u64CsMask, LCD_DC) < 0)
    {
        return -1;
    }
    for (uint16_t Row = 0; Row < u16Height; ++Row)
    {
        for (uint16_t Column = 0; Column < u16Width; ++Column)
        {
            uint16_t Pixel = Colors[Column * 4u / u16Width];
            if (s32Stop || DrvLcdWriteByte(Pixel >> 8) < 0 || DrvLcdWriteByte(Pixel & 0xFFu) < 0)
            {
                return -1;
            }
        }
    }
    return DrvLcdSet(LCD_DC | u64CsMask, LCD_DC | u64CsMask);
}

/**
 * @brief Holds the selected pattern until interrupted, then restores idle levels.
 * @param[in] u8UseCs Nonzero to drive the panel chip select on JP3-12.
 * @param[in] u8Full Nonzero to fill the screen instead of the center region.
 * @retval 0 The session stopped normally.
 * @retval -1 Acquiring, writing or restoring the GPIO lines failed.
 * @warning Never drive JP3-12 when it is connected to ground.
 */
int32_t BspSt7789vRun(uint8_t u8UseCs, uint8_t u8Full)
{
    if (DrvLcdOpen(u8UseCs) < 0)
    {
        perror("Request JP3 lines on " LCD_CHIP_PATH);
        return -1;
    }

    u64CsMask = u8UseCs ? LCD_CS : 0u;
    int32_t Status = 0;
    if (BspSt7789vInit() < 0 || BspSt7789vDraw(u8Full ? LCD_WIDTH : 160u, u8Full ? LCD_HEIGHT : 64u) < 0)
    {
        if (!s32Stop)
        {
            perror("ST7789V transfer");
            Status = -1;
        }
    }
    else
    {
        puts("Pattern sent. Press Ctrl+C to stop.");
        while (!s32Stop)
        {
            sleep(1);
        }
    }

    if (DrvLcdSet(LCD_BLK | LCD_RESET | LCD_SCK | LCD_MOSI | LCD_DC | u64CsMask,
                  LCD_RESET | u64CsMask) < 0)
    {
        perror("Restore idle levels");
        Status = -1;
    }
    DrvLcdClose();
    return Status;
}

/**
 * @brief Requests the JP3 lines and initializes the panel for pixel transfers.
 * @param[in] u8UseCs Nonzero to drive the panel chip select on JP3-12.
 * @retval 0 The panel is initialized and the GPIO lines remain requested.
 * @retval -1 Requesting the GPIO lines or the panel initialization failed.
 * @warning Never drive JP3-12 when it is connected to ground.
 */
int32_t BspSt7789vOpen(uint8_t u8UseCs)
{
    if (DrvLcdOpen(u8UseCs) < 0)
    {
        return -1;
    }

    u64CsMask = u8UseCs ? LCD_CS : 0u;
    if (BspSt7789vInit() < 0)
    {
        if (DrvLcdSet(LCD_BLK | LCD_RESET | LCD_SCK | LCD_MOSI | LCD_DC | u64CsMask,
                      LCD_RESET | u64CsMask) < 0)
        {
            perror("Restore idle levels");
        }
        DrvLcdClose();
        return -1;
    }
    return 0;
}

/**
 * @brief Sets the panel update window and prepares it to receive RGB565 pixels.
 * @param[in] u16X0 Left column of the window.
 * @param[in] u16Y0 Top row of the window.
 * @param[in] u16Width Window width in pixels.
 * @param[in] u16Height Window height in pixels.
 * @retval 0 The window was accepted and pixel data can follow.
 * @retval -1 A command transfer or GPIO update failed.
 * @note The transfer must be finished with BspSt7789vWritePixels().
 */
int32_t BspSt7789vSetWindow(uint16_t u16X0, uint16_t u16Y0,
                            uint16_t u16Width, uint16_t u16Height)
{
    if (BspSt7789vRange(0x2A, u16X0, u16Width) < 0 ||
        BspSt7789vRange(0x2B, u16Y0, u16Height) < 0 ||
        BspSt7789vCommand(0x2C, NULL, 0) < 0 ||
        DrvLcdSet(LCD_DC | u64CsMask, LCD_DC) < 0)
    {
        return -1;
    }
    return 0;
}

/**
 * @brief Streams RGB565 pixels into the window opened by BspSt7789vSetWindow().
 * @param[in] pu16Pixels Host-order RGB565 pixels.
 * @param[in] u32Count Number of pixels to transmit.
 * @retval 0 All pixels were sent and the chip select was released.
 * @retval -1 A GPIO update failed before the transfer completed.
 * @note Each pixel is transmitted most significant byte first.
 */
int32_t BspSt7789vWritePixels(const uint16_t * pu16Pixels, uint32_t u32Count)
{
    for (uint32_t i = 0; i < u32Count; ++i)
    {
        uint16_t Pixel = pu16Pixels[i];
        if (DrvLcdWriteByte((uint8_t)(Pixel >> 8)) < 0 ||
            DrvLcdWriteByte((uint8_t)(Pixel & 0xFFu)) < 0)
        {
            return -1;
        }
    }
    return DrvLcdSet(LCD_DC | u64CsMask, LCD_DC | u64CsMask);
}

/**
 * @brief Restores idle pin levels and releases the requested GPIO lines.
 * @retval 0 The idle levels were restored and the lines were released.
 * @retval -1 Restoring the idle levels failed; the lines are still released.
 * @note The GPIO lines are released even when restoring idle levels fails.
 */
int32_t BspSt7789vClose(void)
{
    int32_t Status = 0;
    if (DrvLcdSet(LCD_BLK | LCD_RESET | LCD_SCK | LCD_MOSI | LCD_DC | u64CsMask,
                  LCD_RESET | u64CsMask) < 0)
    {
        Status = -1;
    }
    DrvLcdClose();
    return Status;
}
