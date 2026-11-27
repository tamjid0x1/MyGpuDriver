CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -O2 -g -MMD -MP
CXXFLAGS += -I include -I hw -I /usr/include/libdrm -I /usr/include/drm
LDFLAGS  := -ldrm -ldrm_amdgpu

SRCDIR   := src
OBJDIR   := build
TARGET   := bin/mygpudriver

SRCS     := $(shell find $(SRCDIR) -name '*.cpp')
OBJS     := $(patsubst $(SRCDIR)/%.cpp,$(OBJDIR)/%.o,$(SRCS))
DEPS     := $(OBJS:.o=.d)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS) $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

-include $(DEPS)

clean:
	rm -rf $(OBJDIR)
