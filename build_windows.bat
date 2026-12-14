@echo off
setlocal
if not exist C:\msys64\ucrt64\bin\g++.exe (
  echo Install MSYS2 UCRT64 GCC first. See README.md.
  pause
  exit /b 2
)
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
cd /d "%~dp0"
g++ -std=c++17 -O2 -Wall -Wextra -I. main.cpp compiler.cpp generated\parser.cpp generated\lexer.cpp -o py2cpp.exe
if errorlevel 1 exit /b 1
py2cpp.exe input.txt output.txt
if errorlevel 1 exit /b 1
g++ -std=c++17 -x c++ output.txt -o result.exe
if errorlevel 1 exit /b 1
result.exe
pause
