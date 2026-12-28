CLI = arduino-cli
DATA ?= $(HOME)/.arduino15
ESPOTA = $(lastword $(sort $(wildcard $(DATA)/packages/$(1)/hardware/$(1)/*/tools/espota.py)))
OTA_PWD = $$(sed -n 's/^ *\#define *OTA_PWD *"\(.*\)".*/\1/p' src/keys.h)
NODES = $(filter-out plug,$(notdir $(patsubst %/,%,$(wildcard examples/*/))))
PLUGS = s60a s60b

all: $(NODES) $(PLUGS)

$(NODES):
	$(CLI) compile --library . --output-dir build/$@ examples/$@

$(PLUGS):
	$(CLI) compile --library . --build-property 'build.defines=-DUNIT_NAME="$@"' --output-dir build/$@ examples/plug

$(NODES:%=upload-%): upload-%: %
	python3 $(call ESPOTA,esp8266) -r -i $*.local -p 8266 -a "$(OTA_PWD)" -f build/$*/$*.ino.bin

$(PLUGS:%=upload-%): upload-%: %
	python3 $(call ESPOTA,esp32) -r -i $*.local -p 3232 -a "$(OTA_PWD)" -f build/$*/plug.ino.bin

detect:
	avahi-browse -ptr "_arduino._tcp" | egrep ^= | cut -d\; -f4,8,9

clean:
	rm -rf build

.PHONY: all detect clean $(NODES) $(PLUGS) $(NODES:%=upload-%) $(PLUGS:%=upload-%)
