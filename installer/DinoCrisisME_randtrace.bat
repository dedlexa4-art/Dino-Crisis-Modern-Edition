@echo off
rem Dino Crisis ME - a run that writes what a mode of chance (random creatures, rounds and Med Paks) needs to know.
rem DinoCrisisME_log.txt gets, for every room Regina enters: the items its script creates (kind, flag of "taken",
rem place, all their bytes) and the walk of the script; the kinds of creature its stage has code for; every creature
rem that appears, with the command of the script that puts it there; and for every pickup and every visit to the
rem items screen, the bytes of the game that changed (where the counts are kept and how much a thing gives).
rem Put this file next to DinoCrisisME.exe, run it, keep the mod's own view (not the original one, O), and:
rem  - walk through 10-15 rooms, with dinosaurs and without, of more than one stage if your saves allow it;
rem  - pick up 5-6 different things, one at a time: each kind of rounds you meet, a Med Pak, a Hemostat;
rem    after each, stand still 3-4 s; open the items screen before and after the pickup;
rem  - in the items screen use one Med Pak and load a weapon once (each on its own visit);
rem  - go back into a room where you took something; without Hard Mode, save and load a quicksave once;
rem  - if a save of yours is near other kinds of dinosaurs (the blue raptors, pteranodons), enter a room with them;
rem then quit the game and send DinoCrisisME_log.txt with a word on what you picked up where.
cd /d "%~dp0"
set DC_LOG_DIAG=1
set DC_RAND_TRACE=1
start "" "%~dp0DinoCrisisME.exe"
