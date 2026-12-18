@echo off
set STVP="C:\Program Files (x86)\STMicroelectronics\st_toolset\stvp\STVP_CmdLine.exe"
%STVP% -BoardName=ST-LINK -Port=USB -ProgMode=SWIM -Device=STM8S003K3 -verbose -no_loop -verif -no_progData -no_progOption -FileProg=firmware\piston_400mm.hex
