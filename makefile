CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -O2 -g -MMD -MP
CXXFLAGS += -I include -I hw -I /usr/include/libdrm -I /usr/include/drm
CXXFLAGS += -I imported/addrlib/inc -I imported/addrlib/src -I imported/addrlib/src/core -I imported/addrlib/src/chip/gfx9 -I imported/addrlib/src/chip/gfx10 -I imported/addrlib/src/chip/gfx11
CXXFLAGS += -I imported/addrlib/src/r800 -I imported/addrlib/src/chip/r800
LDFLAGS  := -ldrm -ldrm_amdgpu

# Feature switches for the Addrlib sources compiled by this Makefile.
AMD_GPU_BUILD_DEFS := -DAMD_GPU_BUILD_SI=1 -DAMD_GPU_BUILD_CI=1 \
               -DAMD_GPU_BUILD_GFX9=1 -DAMD_GPU_BUILD_RAVEN1=1 -DAMD_GPU_BUILD_RAVEN2=1 \
               -DAMD_GPU_BUILD_RENOIR=1 -DAMD_GPU_BUILD_VEGA12=1 -DAMD_GPU_BUILD_VEGA20=1 \
               -DAMD_GPU_BUILD_GFX10=1 -DAMD_GPU_BUILD_NAVI12=1 -DAMD_GPU_BUILD_NAVI14=1 \
               -DAMD_GPU_BUILD_NAVI21=1 -DAMD_GPU_BUILD_NAVI22=1 -DAMD_GPU_BUILD_NAVI23=1 \
               -DAMD_GPU_BUILD_NAVI24=1 -DAMD_GPU_BUILD_REMBRANDT=1 -DAMD_GPU_BUILD_RAPHAEL=1 \
               -DAMD_GPU_BUILD_MENDOCINO=1 -DAMD_GPU_BUILD_GFX11=1 -DAMD_GPU_BUILD_NAVI31=1 \
               -DAMD_GPU_BUILD_NAVI32=1 -DAMD_GPU_BUILD_NAVI33=1 -DAMD_GPU_BUILD_PHOENIX=1 \
               -DAMD_GPU_BUILD_PHOENIX1=1

ADDRLIB_DIR   := imported/addrlib
ADDRLIB_FLAGS := -DLITTLEENDIAN_CPU=1 -include include/AMD/AmdGpuAddrlibConfig.hpp \
                 -Wno-unused-parameter -Wno-type-limits -Wno-missing-field-initializers \
                 -Wno-implicit-fallthrough -Wno-sign-compare -Wno-unused-but-set-variable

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
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OBJDIR)/addrlib/%.o: $(ADDRLIB_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(AMD_GPU_BUILD_DEFS) $(ADDRLIB_FLAGS) -c -o $@ $<

$(ADDRLIB_OBJS): include/AMD/AmdGpuAddrlibConfig.hpp

-include $(DEPS)

clean:
	rm -rf $(OBJDIR)
