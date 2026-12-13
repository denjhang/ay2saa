@echo off
setlocal
cd /d "%~dp0"
if exist D:\msys64\ucrt64\bin\gcc.exe set "PATH=D:\msys64\ucrt64\bin;%PATH%"
if not defined LIBVGM set "LIBVGM=E:\working\vscode-projects\Reference_Project\vgm_libs\libvgm-master"
gcc -std=c11 -O2 -static -I "%LIBVGM%" render.c "%LIBVGM%\emu\cores\ay8910.c" "%LIBVGM%\emu\logging.c" -o render.exe -lm
