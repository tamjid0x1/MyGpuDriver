CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -O2 -g -MMD -MP
CXXFLAGS += -I include -I hw -I /usr/include/libdrm -I /usr/include/drm
CXXFLAGS += -I imported/addrlib/inc -I imported/addrlib/src -I imported/addrlib/src/core -I imported/addrlib/src/chip/gfx9 -I imported/addrlib/src/chip/gfx10 -I imported/addrlib/src/chip/gfx11
CXXFLAGS += -I imported/addrlib/src/r800 -I imported/addrlib/src/chip/r800
LDFLAGS  := -ldrm -ldrm_amdgpu

# addrlib configuration for GFX9 (Vega/Raven/Renoir), GFX10 (Navi1x/Navi2x), and GFX11 (Navi3x/Phoenix)
ADDRLIB_DIR   := imported/addrlib
ADDRLIB_DEFS  := -DLITTLEENDIAN_CPU=1 \
                 -DADDR_SI_BUILD=1 -DADDR_CI_BUILD=1 \
                 -DADDR_GFX9_BUILD=1 -DADDR_RAVEN1_BUILD=1 -DADDR_RAVEN2_BUILD=1 -DADDR_RENOIR_BUILD=1 -DADDR_VEGA12_BUILD=1 -DADDR_VEGA20_BUILD=1 \
                 -DADDR_GFX10_BUILD=1 -DADDR_NAVI12_BUILD=1 -DADDR_NAVI14_BUILD=1 -DADDR_NAVI21_BUILD=1 -DADDR_NAVI22_BUILD=1 -DADDR_NAVI23_BUILD=1 -DADDR_NAVI24_BUILD=1 -DADDR_REMBRANDT_BUILD=1 -DADDR_RAPHAEL_BUILD=1 -DADDR_MENDOCINO_BUILD=1 \
                 -DADDR_GFX11_BUILD=1 -DADDR_NAVI31_BUILD=1 -DADDR_NAVI32_BUILD=1 -DADDR_NAVI33_BUILD=1 -DADDR_PHOENIX_BUILD=1
ADDRLIB_FLAGS := $(ADDRLIB_DEFS) -Wno-unused-parameter -Wno-type-limits -Wno-missing-field-initializers -Wno-implicit-fallthrough -Wno-sign-compare -Wno-unused-but-set-variable

ADDRLIB_SRCS := $(ADDRLIB_DIR)/src/addrinterface.cpp \
                $(ADDRLIB_DIR)/src/core/addrobject.cpp \
                $(ADDRLIB_DIR)/src/core/addrelemlib.cpp \
                $(ADDRLIB_DIR)/src/core/addrlib.cpp \
                $(ADDRLIB_DIR)/src/core/addrlib1.cpp \
                $(ADDRLIB_DIR)/src/core/addrlib2.cpp \
                $(ADDRLIB_DIR)/src/core/coord.cpp \
                $(ADDRLIB_DIR)/src/r800/egbaddrlib.cpp \
                $(ADDRLIB_DIR)/src/r800/siaddrlib.cpp \
                $(ADDRLIB_DIR)/src/r800/ciaddrlib.cpp \
                $(ADDRLIB_DIR)/src/gfx9/gfx9addrlib.cpp \
                $(ADDRLIB_DIR)/src/gfx10/gfx10addrlib.cpp \
                $(ADDRLIB_DIR)/src/gfx11/gfx11addrlib.cpp

SRCDIR   := src
OBJDIR   := build
TARGET   := bin/mygpudriver

SRCS     := $(shell find $(SRCDIR) -name '*.cpp')
OBJS     := $(patsubst $(SRCDIR)/%.cpp,$(OBJDIR)/%.o,$(SRCS))
ADDRLIB_OBJS := $(patsubst $(ADDRLIB_DIR)/%.cpp,$(OBJDIR)/addrlib/%.o,$(ADDRLIB_SRCS))
ALL_OBJS := $(OBJS) $(ADDRLIB_OBJS)
DEPS     := $(ALL_OBJS:.o=.d)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(ALL_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $(ALL_OBJS) $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(ADDRLIB_DEFS) -c -o $@ $<

$(OBJDIR)/addrlib/%.o: $(ADDRLIB_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(ADDRLIB_FLAGS) -c -o $@ $<

-include $(DEPS)

clean:
	rm -rf $(OBJDIR)
