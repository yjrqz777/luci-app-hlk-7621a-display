TARGET := hlk-display
SOURCES := UserApp/user_display.c UserBsp/bsp_st7789v.c UserDrv/drv_lcd.c
HEADERS := $(wildcard UserApp/*.h UserBsp/*.h UserDrv/*.h)
INCLUDES := -IUserApp -IUserBsp -IUserDrv

.PHONY: all clean
all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS) Makefile
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) -std=gnu11 -Wall -Wextra $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	$(RM) $(TARGET)
