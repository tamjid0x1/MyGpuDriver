CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -O2 -g -fPIC -MMD -MP
CXXFLAGS += -I include -I hw -I /usr/include/libdrm -I /usr/include/drm
CXXFLAGS += -I imported/addrlib/inc -I imported/addrlib/src -I imported/addrlib/src/core -I imported/addrlib/src/chip/gfx9 -I imported/addrlib/src/chip/gfx10 -I imported/addrlib/src/chip/gfx11
CXXFLAGS += -I imported/addrlib/src/r800 -I imported/addrlib/src/chip/r800
LDFLAGS  := -ldrm -ldrm_amdgpu -ldl

SRC_DIR     := src
OBJ_DIR     := build
BIN_DIR     := bin
DRIVER_DIR  := $(BIN_DIR)/drivers
TARGET      := $(BIN_DIR)/trvxinfo
LOADER_SO   := $(BIN_DIR)/libtrvx.so
AMD_DRIVER_SO := $(DRIVER_DIR)/libtrvx_amd.so
INTEL_DRIVER_SO := $(DRIVER_DIR)/libtrvx_intel.so
NVIDIA_DRIVER_SO := $(DRIVER_DIR)/libtrvx_nvidia.so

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

# The legacy static AmdDriver.cpp (GPU::Driver table) is superseded by the
# dynamically loaded driver interface, so it is excluded from the .so.
AMD_CORE_SRCS   := $(filter-out $(SRC_DIR)/AMD/AmdDriver.cpp,$(shell find $(SRC_DIR)/AMD -name '*.cpp'))
AMD_DRIVER_SRCS := $(SRC_DIR)/drivers/amd/TrvxAmdDriver.cpp $(AMD_CORE_SRCS)
INTEL_DRIVER_SRCS := $(SRC_DIR)/drivers/intel/TrvxIntelDriver.cpp
NVIDIA_DRIVER_SRCS := $(SRC_DIR)/drivers/nvidia/TrvxNvidiaDriver.cpp
LOADER_SRCS     := $(SRC_DIR)/loader/TrvxLoader.cpp
CLI_SRCS        := $(SRC_DIR)/main.cpp

AMD_DRIVER_OBJS := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(AMD_DRIVER_SRCS))
INTEL_DRIVER_OBJS := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(INTEL_DRIVER_SRCS))
NVIDIA_DRIVER_OBJS := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(NVIDIA_DRIVER_SRCS))
LOADER_OBJS     := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(LOADER_SRCS))
CLI_OBJS        := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(CLI_SRCS))
ADDRLIB_OBJS    := $(patsubst $(ADDRLIB_DIR)/%.cpp,$(OBJ_DIR)/addrlib/%.o,$(ADDRLIB_SRCS))

DEPS := $(AMD_DRIVER_OBJS:.o=.d) $(INTEL_DRIVER_OBJS:.o=.d) $(NVIDIA_DRIVER_OBJS:.o=.d) \
        $(LOADER_OBJS:.o=.d) $(CLI_OBJS:.o=.d) $(ADDRLIB_OBJS:.o=.d)

.PHONY: all clean

all: $(LOADER_SO) $(AMD_DRIVER_SO) $(INTEL_DRIVER_SO) $(NVIDIA_DRIVER_SO) $(TARGET) \
     $(DRIVER_DIR)/trvx_amd.json $(DRIVER_DIR)/trvx_intel.json $(DRIVER_DIR)/trvx_nvidia.json

$(LOADER_SO): $(LOADER_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -shared -o $@ $^ -ldl

$(AMD_DRIVER_SO): $(AMD_DRIVER_OBJS) $(ADDRLIB_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -shared -o $@ $^ $(LDFLAGS)

$(INTEL_DRIVER_SO): $(INTEL_DRIVER_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -shared -o $@ $^ -ldrm

$(NVIDIA_DRIVER_SO): $(NVIDIA_DRIVER_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -shared -o $@ $^ -ldrm

$(TARGET): $(CLI_OBJS) $(LOADER_SO)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $(CLI_OBJS) -L$(BIN_DIR) -ltrvx -Wl,-rpath,'$$ORIGIN' $(LDFLAGS)

$(DRIVER_DIR)/trvx_amd.json: drivers/trvx_amd.json
	@mkdir -p $(dir $@)
	cp $< $@

$(DRIVER_DIR)/trvx_intel.json: drivers/trvx_intel.json
	@mkdir -p $(dir $@)
	cp $< $@

$(DRIVER_DIR)/trvx_nvidia.json: drivers/trvx_nvidia.json
	@mkdir -p $(dir $@)
	cp $< $@

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OBJ_DIR)/addrlib/%.o: $(ADDRLIB_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(AMD_GPU_BUILD_DEFS) $(ADDRLIB_FLAGS) -c -o $@ $<

$(ADDRLIB_OBJS): include/AMD/AmdGpuAddrlibConfig.hpp

-include $(DEPS)

clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)
