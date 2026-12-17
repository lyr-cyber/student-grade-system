cmake_minimum_required(VERSION 3.16)
project(StudentGradeSystem VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(StudentGradeSystem
    src/main.cpp
    src/utils.cpp
    src/storage.cpp
    src/logger.cpp
    src/statistics.cpp
    src/GradeSystem.cpp
    src/GradeSystemAuth.cpp
    src/GradeSystemQueries.cpp
    src/GradeSystemStudents.cpp
    src/GradeSystemGrades.cpp
    src/GradeSystemBackup.cpp
    src/Report.cpp
    src/ConsoleUI.cpp
    src/ConsoleUIStudent.cpp
    src/ConsoleUITeacher.cpp
    src/ConsoleUIAdmin.cpp
    src/parse.cpp
    src/sha256.cpp
)

target_include_directories(StudentGradeSystem PRIVATE src)

if(MSVC)
    target_compile_options(StudentGradeSystem PRIVATE /utf-8 /W4)
    message(WARNING "本项目使用 <dirent.h>，请使用 MinGW-w64 g++ 编译（不支持 MSVC）。")
else()
    target_compile_options(StudentGradeSystem PRIVATE -Wall -Wextra)
endif()

if(MINGW)
    target_link_options(StudentGradeSystem PRIVATE
        -static -static-libgcc -static-libstdc++)
endif()

# 单元测试（零第三方依赖，ctest 直接运行）
enable_testing()

add_executable(sgs_tests
    tests/test_main.cpp
    tests/test_utils.cpp
    tests/test_statistics.cpp
    tests/test_storage.cpp
    tests/test_parse.cpp
    tests/test_import.cpp
    tests/test_sha256.cpp
    tests/test_legacy_password.cpp
    tests/test_change_student_no.cpp
    tests/test_change_teacher_no.cpp
    tests/test_csv_export.cpp
    tests/test_batch_account.cpp
    src/utils.cpp
    src/statistics.cpp
    src/storage.cpp
    src/parse.cpp
    src/logger.cpp
    src/GradeSystem.cpp
    src/GradeSystemAuth.cpp
    src/GradeSystemQueries.cpp
    src/GradeSystemStudents.cpp
    src/GradeSystemGrades.cpp
    src/GradeSystemBackup.cpp
    src/sha256.cpp
    src/Report.cpp
)

target_include_directories(sgs_tests PRIVATE src tests)

if(MSVC)
    target_compile_options(sgs_tests PRIVATE /utf-8 /W4)
else()
    target_compile_options(sgs_tests PRIVATE -Wall -Wextra)
endif()

add_test(NAME sgs_tests COMMAND sgs_tests)
