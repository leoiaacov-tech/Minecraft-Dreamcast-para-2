TARGET = minicraft.elf
OBJS = main.o

# Codigo de arranque de KallistiOS (startup.o).
# DEBE ir PRIMERO en la linea de enlace: asi queda en el byte 0 del 1ST_READ.BIN.
STARTUP := $(strip $(KOS_START))
ifeq ($(STARTUP),)
STARTUP := $(wildcard $(KOS_BASE)/kernel/arch/dreamcast/kernel/startup.o)
endif
$(info Arranque usado: $(STARTUP))

all: rm-elf $(TARGET)

include $(KOS_BASE)/Makefile.rules

clean: rm-elf
	-rm -f $(OBJS)

rm-elf:
	-rm -f $(TARGET)

$(TARGET): $(OBJS)
	kos-cc -o $(TARGET) $(STARTUP) $(OBJS) -lm
