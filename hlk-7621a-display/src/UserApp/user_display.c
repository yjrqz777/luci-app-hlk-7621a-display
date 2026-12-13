/**
 * @file user_display.c
 * @brief Runs the HLK-7621A display application in the foreground for procd.
 */
#include "User_global.h"
#include "bsp_st7789v.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static uint8_t UsrDisplayBoardMatches(void)
{
    char BoardName[64] = {0};
    int32_t Fd = open("/tmp/sysinfo/board_name", O_RDONLY | O_CLOEXEC);
    if (Fd < 0)
    {
        return 0;
    }
    ssize_t Length = read(Fd, BoardName, sizeof(BoardName) - 1u);
    close(Fd);
    if (Length <= 0)
    {
        return 0;
    }
    BoardName[strcspn(BoardName, "\r\n")] = '\0';
    return strcmp(BoardName, LCD_BOARD_NAME) == 0;
}

/**
 * @brief Rejects unknown boards and ambiguous wiring before accessing any GPIO.
 * @param[in] s32ArgCount Number of command-line arguments.
 * @param[in] ps8Args Program name, CS wiring mode and optional full-screen flag.
 * @retval EXIT_SUCCESS The application stopped normally.
 * @retval EXIT_FAILURE Invalid options, incompatible board or hardware error.
 */
int main(int s32ArgCount, char * ps8Args[])
{
    if ((s32ArgCount != 2 && s32ArgCount != 3) ||
        (strcmp(ps8Args[1], "--cs") != 0 && strcmp(ps8Args[1], "--no-cs") != 0) ||
        (s32ArgCount == 3 && strcmp(ps8Args[2], "--full") != 0))
    {
        fprintf(stderr, "Usage: hlk-display (--cs | --no-cs) [--full]\n");
        return EXIT_FAILURE;
    }
    if (!UsrDisplayBoardMatches())
    {
        fprintf(stderr, "Expected OpenWrt board " LCD_BOARD_NAME ". No GPIO requested.\n");
        return EXIT_FAILURE;
    }

    struct sigaction tAction = {.sa_handler = BspSt7789vStop};
    sigemptyset(&tAction.sa_mask);
    if (sigaction(SIGINT, &tAction, NULL) < 0 || sigaction(SIGTERM, &tAction, NULL) < 0)
    {
        perror("sigaction");
        return EXIT_FAILURE;
    }
    uint8_t UseCs = strcmp(ps8Args[1], "--cs") == 0;
    return BspSt7789vRun(UseCs, s32ArgCount == 3) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
