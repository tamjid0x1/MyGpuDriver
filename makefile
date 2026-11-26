CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -O2 -g
CXXFLAGS += -I include -I hw -I /usr/include/libdrm -I /usr/include/drm
LDFLAGS  := -ldrm -ldrm_amdgpu

SRCDIR   := src
OBJDIR   := build
TARGET   := bin/mygpudriver

SRCS     := $(shell find $(SRCDIR) -name '*.cpp')
OBJS     := $(patsubst $(SRCDIR)/%.cpp,$(OBJDIR)/%.o,$(SRCS))

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS) $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

clean:
	rm -rf $(OBJDIR)
