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
    src/Report.cpp
    src/ConsoleUI.cpp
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
