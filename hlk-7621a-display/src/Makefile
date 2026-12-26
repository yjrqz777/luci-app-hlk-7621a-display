# Target
TARGET := hlk-display

# Project directories
USER_DIRS := UserApp UserBsp UserDrv UserPort

# Project source files
USER_SOURCES := $(foreach dir,$(USER_DIRS),$(wildcard $(dir)/*.c))

# LVGL source files
# LVGL_SOURCES := $(sort $(shell find lvgl/src -type f -name '*.c'))
# LVGL configuration
LVGL_DIR := .
LVGL_DIR_NAME := lvgl

# Include LVGL build configuration
include $(LVGL_DIR)/$(LVGL_DIR_NAME)/lvgl.mk

# Exclude demos and examples
LVGL_SOURCES := $(filter-out ./lvgl/demos/% ./lvgl/examples/%,$(CSRCS))
# LVGL source files
# LVGL_SOURCES := $(CSRCS)



# All source files
SOURCES := $(USER_SOURCES) $(LVGL_SOURCES)

# Include directories
INCLUDES := -I. -Ilvgl $(addprefix -I,$(USER_DIRS))

# Object files
OBJECTS := $(patsubst %.c,.build/%.o,$(SOURCES))

# Dependency files
DEPS := $(OBJECTS:.o=.d)

$(info USER_SOURCES = $(USER_SOURCES))
$(info LVGL_COUNT   = $(words $(LVGL_SOURCES)))
$(info TOTAL_COUNT  = $(words $(SOURCES)))
$(info OBJECT_COUNT = $(words $(OBJECTS)))
$(info INCLUDES     = $(INCLUDES))

.PHONY: all clean
all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

.build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) \
		-std=gnu11 -Wall -Wextra -MMD -MP \
		-c $< -o $@

clean:
	$(RM) -r .build
	$(RM) $(TARGET)

-include $(DEPS)