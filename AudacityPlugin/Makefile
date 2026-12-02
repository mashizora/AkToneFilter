# Builds the Tone Filter LV2 bundle for Audacity.
#
#   make            -> build/ToneFilter.lv2/
#   make install    -> copies the bundle to the per-user LV2 folder
#   make test       -> checks the plugin against a reference of the Wwise algorithm
#
# Needs a C++17 compiler and the LV2 headers (pkg-config "lv2").

BUNDLE_NAME := ToneFilter.lv2
BUILD_DIR   := build
BUNDLE      := $(BUILD_DIR)/$(BUNDLE_NAME)

CXX      ?= c++
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -fPIC -fvisibility=hidden -Wall -Wextra
LV2_CFLAGS := $(shell pkg-config --cflags lv2 2>/dev/null)

ifeq ($(OS),Windows_NT)
  LIB_EXT     := .dll
  LDFLAGS     += -shared -static-libgcc -static-libstdc++
  INSTALL_DIR ?= $(APPDATA)/LV2
else
  UNAME := $(shell uname -s)
  ifeq ($(UNAME),Darwin)
    LIB_EXT     := .dylib
    LDFLAGS     += -dynamiclib
    INSTALL_DIR ?= $(HOME)/Library/Audio/Plug-Ins/LV2
  else
    LIB_EXT     := .so
    LDFLAGS     += -shared -Wl,--no-undefined
    INSTALL_DIR ?= $(HOME)/.lv2
  endif
endif

LIB := $(BUNDLE)/tonefilter$(LIB_EXT)

.PHONY: all install uninstall test clean

all: $(LIB) $(BUNDLE)/manifest.ttl $(BUNDLE)/tonefilter.ttl

$(LIB): src/ToneFilterLV2.cpp src/ToneFilterDSP.hpp | $(BUNDLE)
	$(CXX) $(CXXFLAGS) $(LV2_CFLAGS) $< -o $@ $(LDFLAGS)

$(BUNDLE)/manifest.ttl: ttl/manifest.ttl.in | $(BUNDLE)
	sed 's/@LIB_EXT@/$(LIB_EXT)/' $< > $@

$(BUNDLE)/tonefilter.ttl: ttl/tonefilter.ttl | $(BUNDLE)
	cp $< $@

$(BUNDLE):
	mkdir -p $@

install: all
	mkdir -p "$(INSTALL_DIR)"
	rm -rf "$(INSTALL_DIR)/$(BUNDLE_NAME)"
	cp -r $(BUNDLE) "$(INSTALL_DIR)/"

uninstall:
	rm -rf "$(INSTALL_DIR)/$(BUNDLE_NAME)"

$(BUILD_DIR)/test_host: test/test_host.cpp | $(BUNDLE)
	$(CXX) -std=c++17 -O2 -Wall -Wextra $(LV2_CFLAGS) $< -o $@ -ldl

test: all $(BUILD_DIR)/test_host
	python3 test/check.py $(BUILD_DIR)/test_host $(LIB)

clean:
	rm -rf $(BUILD_DIR)
