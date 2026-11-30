@echo off
rem Dino Crisis ME - a diagnostic run. DinoCrisisME_log.txt also gets what the frames between the game's ticks
rem do: the camera, Regina's bones, the enemies, door pieces. Put this file next to DinoCrisisME.exe, run it,
rem play 10-20 seconds where the motion jerks, quit the game and send DinoCrisisME_log.txt.
cd /d "%~dp0"
set DC_LOG_DIAG=1
set DC_WARP_DBG=1
set DC_ARMWARP_DBG=1
set DC_PAIR_DBG=1
start "" "%~dp0DinoCrisisME.exe"
