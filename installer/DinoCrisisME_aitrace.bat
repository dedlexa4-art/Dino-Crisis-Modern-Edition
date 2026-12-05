@echo off
rem Dino Crisis ME - a run that writes what the creatures and the game do, for the next rules of Hard Mode.
rem DinoCrisisME_log.txt gets a line for every change of a creature's state, for every room she enters (with the
rem creatures alive behind her) and for every byte of the game's globals that stood still and then changed.
rem Put this file next to DinoCrisisME.exe, run it and, in any order:
rem  - pick up two or three boxes of rounds (open the items screen before and after each, to see the count),
rem  - let a raptor chase her through a door and wait 20-30 s behind it; again two or three times,
rem  - meet the blue raptors, if a save of yours is near them,
rem then quit the game and send DinoCrisisME_log.txt with a word on what was done.
cd /d "%~dp0"
set DC_LOG_DIAG=1
set DC_AI_TRACE=1
set DC_RAM_TRACE=1
start "" "%~dp0DinoCrisisME.exe"
