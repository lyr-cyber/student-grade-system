CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Isrc
LDFLAGS  ?= -static -static-libgcc -static-libstdc++
TARGET    = StudentGradeSystem.exe
SOURCES   = src/main.cpp src/utils.cpp src/storage.cpp src/logger.cpp \
            src/statistics.cpp src/GradeSystem.cpp src/Report.cpp \
            src/ConsoleUI.cpp

all: $(TARGET)

$(TARGET): $(SOURCES)
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $@ $(LDFLAGS)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)

distclean: clean
	rm -rf data exports reports import _testdata

.PHONY: all run clean distclean
