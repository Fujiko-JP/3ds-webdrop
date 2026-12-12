.RECIPEPREFIX := >
TARGET := 3DS_WebDrop
SOURCES := source

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -g -Wall -O2 -mword-relocations -fomit-frame-pointer -ffunction-sections $(ARCH) -D__3DS__ -I$(DEVKITPRO)/libctru/include
LDFLAGS := -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(TARGET).map -L$(DEVKITPRO)/libctru/lib
LIBS := -lctru -lm

CC := arm-none-eabi-gcc
LD := arm-none-eabi-gcc

CFILES := $(wildcard $(SOURCES)/*.c)
OFILES := $(notdir $(CFILES:.c=.o))

.PHONY: all cia clean

all: $(TARGET).3dsx

cia: $(TARGET).elf
> makerom -f cia -o $(TARGET).cia -elf $(TARGET).elf -rsf app.rsf -target t

$(TARGET).3dsx: $(TARGET).elf
> 3dsxtool $< $@

$(TARGET).elf: $(OFILES)
> $(LD) $(LDFLAGS) $(OFILES) $(LIBS) -o $@

%.o: $(SOURCES)/%.c
> $(CC) $(CFLAGS) -c $< -o $@

clean:
> rm -f *.o *.elf *.3dsx *.cia *.map
