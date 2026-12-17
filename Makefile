CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Isrc
LDFLAGS  ?= -static -static-libgcc -static-libstdc++
TARGET    = StudentGradeSystem.exe
SOURCES   = src/main.cpp src/utils.cpp src/storage.cpp src/logger.cpp \
            src/statistics.cpp src/GradeSystem.cpp src/GradeSystemAuth.cpp \
            src/GradeSystemQueries.cpp src/GradeSystemStudents.cpp \
            src/GradeSystemGrades.cpp src/GradeSystemBackup.cpp \
            src/Report.cpp \
            src/ConsoleUI.cpp src/ConsoleUIStudent.cpp \
            src/ConsoleUITeacher.cpp src/ConsoleUIAdmin.cpp src/parse.cpp \
            src/sha256.cpp
# 单元测试：不依赖交互界面 ConsoleUI，编译更快
TESTS        = tests/test_main.cpp tests/test_utils.cpp \
               tests/test_statistics.cpp tests/test_storage.cpp \
               tests/test_parse.cpp tests/test_import.cpp \
               tests/test_sha256.cpp tests/test_legacy_password.cpp \
               tests/test_change_student_no.cpp tests/test_change_teacher_no.cpp \
               tests/test_csv_export.cpp tests/test_batch_account.cpp
TEST_SOURCES = $(TESTS) src/utils.cpp src/statistics.cpp src/storage.cpp \
               src/parse.cpp src/logger.cpp src/GradeSystem.cpp \
               src/GradeSystemAuth.cpp src/GradeSystemQueries.cpp \
               src/GradeSystemStudents.cpp src/GradeSystemGrades.cpp \
               src/GradeSystemBackup.cpp \
               src/sha256.cpp src/Report.cpp
TEST_TARGET  = sgs_tests.exe

all: $(TARGET)

$(TARGET): $(SOURCES)
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $@ $(LDFLAGS)

$(TEST_TARGET): $(TEST_SOURCES)
	$(CXX) $(CXXFLAGS) -Itests $(TEST_SOURCES) -o $@ $(LDFLAGS)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(TEST_TARGET)

distclean: clean
	rm -rf data exports reports import _testdata

.PHONY: all run test clean distclean
