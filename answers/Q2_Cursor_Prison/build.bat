@echo off
REM Compile using MinGW-w64 (gcc) on Windows:
gcc -Wall -O2 cursor_prison.c -o cursor_prison.exe -luser32

REM If using Visual Studio Developer Command Prompt (cl.exe), use:
REM cl cursor_prison.c user32.lib
