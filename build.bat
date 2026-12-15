@echo off
setlocal
cd /d "%~dp0"

echo ============================================================
echo   Student Grade Management System - Build Script
echo ============================================================
echo.

set "CXX="
where g++ >nul 2>nul
if not errorlevel 1 set "CXX=g++"

if not defined CXX if exist "C:\Program Files\Dev-Cpp\MinGW64\bin\g++.exe" set "CXX=C:\Program Files\Dev-Cpp\MinGW64\bin\g++.exe"
if not defined CXX if exist "C:\Program Files (x86)\Dev-Cpp\MinGW64\bin\g++.exe" set "CXX=C:\Program Files (x86)\Dev-Cpp\MinGW64\bin\g++.exe"
if not defined CXX if exist "C:\Program Files\Dev-Cpp\TDM-GCC-64\bin\g++.exe" set "CXX=C:\Program Files\Dev-Cpp\TDM-GCC-64\bin\g++.exe"
if not defined CXX if exist "C:\Program Files (x86)\Dev-Cpp\TDM-GCC-64\bin\g++.exe" set "CXX=C:\Program Files (x86)\Dev-Cpp\TDM-GCC-64\bin\g++.exe"
if not defined CXX if exist "C:\msys64\mingw64\bin\g++.exe" set "CXX=C:\msys64\mingw64\bin\g++.exe"
if not defined CXX if exist "C:\MinGW\bin\g++.exe" set "CXX=C:\MinGW\bin\g++.exe"
if not defined CXX if exist "D:\Dev-Cpp\MinGW64\bin\g++.exe" set "CXX=D:\Dev-Cpp\MinGW64\bin\g++.exe"
if not defined CXX if exist "D:\softdownload\soft\Dev-Cpp\TDM-GCC-64\bin\g++.exe" set "CXX=D:\softdownload\soft\Dev-Cpp\TDM-GCC-64\bin\g++.exe"

if not defined CXX (
    echo [ERROR] g++ was not found.
    echo         Install MinGW-w64 / Dev-C++ or add g++.exe to PATH.
    pause
    exit /b 1
)

echo Using compiler: %CXX%
echo Building...
echo.

"%CXX%" -std=c++17 -O2 -Wall -Wextra -static -static-libgcc -static-libstdc++ -Isrc src\main.cpp src\utils.cpp src\storage.cpp src\logger.cpp src\statistics.cpp src\GradeSystem.cpp src\Report.cpp src\ConsoleUI.cpp -o StudentGradeSystem.exe

if errorlevel 1 (
    echo.
    echo [ERROR] Build failed. Please check the messages above.
    pause
    exit /b 1
)

echo.
echo [OK] StudentGradeSystem.exe created successfully.
echo      Run it to start. Data folders are created automatically on first run.
pause
