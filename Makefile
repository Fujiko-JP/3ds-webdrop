TARGET		:=	3DS_WebDrop
BUILD		:=	build
SOURCES		:=	source
INCLUDES	:=	include

ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS	:=	-g -Wall -O2 -mword-relocations -fomit-frame-pointer -ffunction-sections $(ARCH) -D__3DS__
CXXFLAGS	:=	$(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++11
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS	:= -lctru -lm
LIBDIRS	:= $(CTRULIB)

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
OFILES		:=	$(CFILES:.c=.o)
INCLUDE		:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) -I$(CTRULIB)/include
LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

PREFIX		:=	arm-none-eabi-
CC			:=	$(PREFIX)gcc
CXX			:=	$(PREFIX)g++
LD			:=	$(PREFIX)gcc

.PHONY: all clean cia

all: $(OUTPUT).3dsx

cia: $(OUTPUT).elf
	makerom -f cia -o $(OUTPUT).cia -elf $(OUTPUT).elf -rsf app.rsf -target t

$(OUTPUT).3dsx: $(OUTPUT).elf
	3dsxtool $< $@

$(OUTPUT).elf: $(OFILES)
	$(LD) $(LDFLAGS) $(OFILES) $(LIBPATHS) $(LIBS) -o $@

%.o: $(SOURCES)/%.c
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

clean:
	rm -f *.o *.elf *.3dsx *.cia *.map
