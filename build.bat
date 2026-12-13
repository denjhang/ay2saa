@echo off
setlocal
cd /d "%~dp0"
if exist D:\msys64\ucrt64\bin\gcc.exe set "PATH=D:\msys64\ucrt64\bin;%PATH%"
gcc -std=c11 -Wall -Wextra -O2 -static -s ay2saa.c -o ay2saa.exe -lz -lm
