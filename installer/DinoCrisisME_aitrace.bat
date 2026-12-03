@echo off
rem Dino Crisis ME - a run that writes what the creatures do. DinoCrisisME_log.txt gets a line for every change of a
rem creature's state (how long it lasted, how far it went, how near Regina) and, for the longer ones, which bytes of the
rem creature changed - to find the stamping on the spot before an attack. Put this file next to DinoCrisisME.exe, run it,
rem fight a few raptors (let them come at you and hesitate), quit the game and send DinoCrisisME_log.txt.
cd /d "%~dp0"
set DC_LOG_DIAG=1
set DC_AI_TRACE=1
start "" "%~dp0DinoCrisisME.exe"
