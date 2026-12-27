TARGET ?= huzzah32
PORT ?= /dev/ttyUSB0
DEFINES = -DDEBUG -DTOSTRING_FIX
LIBRARIES =$(shell pwd)/libraries
FQBN = ${shell cat fqbn/$(TARGET)}
WARNINGS = all --build-properties "compiler.warning_flags.all=-Wall -Wextra"
CLI = arduino-cli
COMPILER = $(CLI) compile --warnings $(WARNINGS) --fqbn $(FQBN) --libraries $(LIBRARIES) --build-properties "build.defines=$(DEFINES)" 

all:
	$(COMPILER)

upload: all
	$(CLI) upload --fqbn $(FQBN) -p $(PORT)

detect:
	avahi-browse -ptr  "_arduino._tcp" | egrep ^= | cut -d\; -f4,8,9

clean:
	rm *.bin *.elf
