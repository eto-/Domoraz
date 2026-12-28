CLI = arduino-cli
PORT ?= /dev/ttyUSB0
NODES = $(filter-out plug,$(notdir $(patsubst %/,%,$(wildcard examples/*/))))
PLUGS = s60a s60b

all: $(NODES) $(PLUGS)

$(NODES):
	$(CLI) compile --library . --output-dir build/$@ examples/$@

$(PLUGS):
	$(CLI) compile --library . --build-property 'build.defines=-DUNIT_NAME="$@"' --output-dir build/$@ examples/plug

upload-%: %
	$(CLI) upload -p $(PORT) --input-dir build/$* examples/$*

detect:
	avahi-browse -ptr "_arduino._tcp" | egrep ^= | cut -d\; -f4,8,9

clean:
	rm -rf build

.PHONY: all detect clean $(NODES) $(PLUGS)
