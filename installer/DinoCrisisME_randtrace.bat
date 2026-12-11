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
rem Second form (09.12.2026): the log also watches the block where the game keeps Regina's items and the
rem emergency boxes, and writes each creature that appears whole. So this time, if you can:
rem  - reach a room with the blue raptors and stay there until they show themselves;
rem  - after each pickup open the items screen and say in your word the name the game gives the thing,
rem    in the order you picked them up (the names tell which kind is a Med Pak and which is rounds);
rem  - put one thing into an emergency box and take it out again.
rem One more raptor (09.12.2026): take "rem " away from the line "rem set DC_EXTRA_RAPTOR=1" below, and one more
rem raptor comes into the first room with raptors after a load (all - every room with raptors; ST30C,ST112 - those
rem rooms); the lines "extraraptor:" of the log say where it came or why not.
rem The items of chance (09.12.2026): take "rem " away from the line "rem set DC_RAND_ITEMS=1" below, and the rounds
rem and the medicines the rooms give are drawn anew (another number - another set; keys and weapons stay); pick up
rem a few of them and open the items screen after each; the lines "randitems:" say what was drawn where, when it
rem was laid and what she took.
cd /d "%~dp0"
set DC_LOG_DIAG=1
set DC_RAND_TRACE=1
rem set DC_EXTRA_RAPTOR=1
rem set DC_RAND_ITEMS=1
start "" "%~dp0DinoCrisisME.exe"
