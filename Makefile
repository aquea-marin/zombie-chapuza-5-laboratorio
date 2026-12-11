CXX      ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic
LIBS     := $(shell pkg-config --libs raylib)
INCLUDES := $(shell pkg-config --cflags raylib)
TARGET   := zombie-chapuza-5-laboratorio
SRC      := src/main.cpp
BUILD    := build
.PHONY: all run demo test clean
all: $(BUILD)/$(TARGET)
$(BUILD)/$(TARGET): $(SRC)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SRC) -o $@ $(LIBS)
run: all
	./$(BUILD)/$(TARGET)
demo: all
	./$(BUILD)/$(TARGET) --demo --demo-seconds 10
test: all
	./tests/smoke.sh
clean:
	rm -rf $(BUILD)
