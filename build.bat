@echo off
set PATH=C:\Program Files\SDCC\bin;%PATH%
if not exist build mkdir build
if not exist firmware mkdir firmware
sdcc -mstm8 --opt-code-size src\main.c -o build\main.ihx
if errorlevel 1 exit /b 1
packihx build\main.ihx > firmware\piston_400mm.hex
echo Build OK: firmware\piston_400mm.hex
