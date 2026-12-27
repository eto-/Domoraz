CLI = arduino-cli
PORT ?= /dev/ttyUSB0
NODES = $(notdir $(patsubst %/,%,$(wildcard examples/*/)))

all: $(NODES)

$(NODES):
	$(CLI) compile --library . --output-dir build/$@ examples/$@

upload-%: %
	$(CLI) upload -p $(PORT) --input-dir build/$* examples/$*

detect:
	avahi-browse -ptr "_arduino._tcp" | egrep ^= | cut -d\; -f4,8,9

clean:
	rm -rf build

.PHONY: all detect clean $(NODES)
