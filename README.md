# Dino Crisis - Modern Edition

A fan mod of Dino Crisis (PS1, 1999): the game is rebuilt from your own disc into a native Windows program, made to look and play like the Resident Evil remakes.

**Download:** `DinoCrisisME_Setup.exe` on the [Releases](https://github.com/dedlexa4-art/Dino-Crisis-Modern-Edition/releases) page.

## Install

1. Download `DinoCrisisME_Setup.exe` and run it.
2. Choose your disc image (Track 1 `.bin` or `.cue`).
3. Choose the folder where to install and press **Install**.

Update: run the new Setup and install into the same folder - your saves, settings and buttons stay (`data\dc_user.cfg`); `input.ini` is replaced, the old one kept as `input.ini.bak`.

Remove the game: `Uninstall.exe` in its folder.

Without the setup window: download `DinoCrisisME_unpacked.zip` from Releases (the same files Setup carries), unpack it and run from that folder:

```
mod\tools\python\python.exe -I installer\dcme_install.py -DiscPath "D:\Dino Crisis (USA) (v1.1) (Track 1).bin" -InstallPath "C:\Games\DinoCrisisME"
```

## Features

- Over-the-shoulder camera
- Modern controls and movement behaviour
- Graphics improvements: shadows, ambient occlusion, anti-aliasing and more
- Facial animation and lip sync
- Widescreen 16:9, 21:9 and 32:9 without stretching, or the original 4:3
- Render resolution up to 4K, 30 to 1000 FPS
- Many quality-of-life options
- Keyboard and mouse or a gamepad, every button can be remapped
- Smooth changes between standing, walking and running (a cross-fade of her motions; `DC_ANIM_SMOOTH=0` turns it off)
- Hard Mode on top of the game's own NORMAL (Modern Options > Game: Hard Mode, or HARD on the game's difficulty screen of a new game, see below): Regina takes more damage from bites and blows and bleeds faster, the dinosaurs need more hits in both game types, Med Paks heal less, and the mod's quicksaves are off - only the game's own save rooms. How much, in `data\dc_user.cfg` (1 turns that rule off): `hard.taken` (1.5 - half as much again), `hard.bleed` (2 - bleeding takes twice as much), `hard.dinohp` (1.6 - the creatures take 1.6 times the hits), `hard.heal` (0.7 - a Med Pak heals 70% of its amount, in the items screen), `hard.haste` (4 - a raptor stamping on the spot before a strike makes up its mind four times as fast); scripted blows of the scenes, Continue and a new game stay as the game has them. What the creatures and the game do can be written to the log for study: `installer\DinoCrisisME_aitrace.bat` next to `DinoCrisisME.exe` (`DC_AI_TRACE=1`, `DC_RAM_TRACE=1`)
- A mode of chance (random creatures, rounds and Med Paks) is being prepared. What it needs to know is written to the log by `installer\DinoCrisisME_randtrace.bat` next to `DinoCrisisME.exe` (`DC_RAND_TRACE=1`): the items each room's script creates and the walk of the script, the kinds of creature the stage has code for, each creature that appears with the command that places it, and the bytes of the game that change when Regina picks something up or uses it in the items screen. Its second form also watches the block where the game keeps her items and the emergency boxes (USA 0xC0000..0xC4000) and writes each creature that appears whole, to tell the blue raptors from the others. What to do in that run is written in the bat. Its first step can be tried now: `DC_EXTRA_RAPTOR=1` brings one more raptor into the first room with raptors after a load (a save, a new game, a quicksave, or Continue after her fall); `all` - into every room with raptors, every visit; room names (`ST30C,ST112`) - into those rooms. It is the room's own raptor, made by the game's own command that puts a creature into a room, with the model and the animations of a raptor of that room (one that is alive, or the one its script places); it comes where the room puts its raptor, or on her path behind her, and only if the room has a free slot, a free task of its script and memory for one more creature. The lines `extraraptor:` of the log say where it came or why not, and what it does soon after. The items of chance can be tried as well: `DC_RAND_ITEMS=1` - the rounds and the medicines the rooms give (9mm, the shotgun's rounds, darts, Hemostats, Med Paks and the like) are drawn anew from a seed: the same seed - the same items in the same places, on every visit and after every load; another number (or a word) - another set. Keys, weapons, files, the .40 S&W, the grenades and every item with a model of its own stay as they are, and an item already taken stays taken. `DC_RAND_EMPTY=1` (a try) also puts an item into half of the empty places the scripts keep. The lines `randitems:` of the log say what was drawn where, when it was laid, and what she took
- HARD and the randomizer on the game's own difficulty screen, the one after NEW GAME: HARD stands after NORMAL and EASY (the game's NORMAL with Hard Mode), and under them a row RANDOMIZER with ON or OFF (the items of chance above). Right on EASY goes on to HARD; Down - to the randomizer's row, where Left, Right or Cross turn it over, Up goes back and Start begins the game at once; the mouse chooses and clicks as well. The words are drawn in the look and the language of the version's own (Times New Roman of the system, the mod's font without it). The choice is applied when the new game begins and is kept in `data\dc_user.cfg`: Hard Mode as in Modern Options, `rand.items` (1 - on) and `rand.seed` - every new game with the randomizer on gets a new seed, and LOAD GAME plays with the last choice made there. `DC_RAND_ITEMS` in the launch options still wins over the screen; `DC_NEWGAME=0` - the screen as the game has it. The lines `newgame:` of the log say what was chosen and applied
- More chance with the randomizer on: each raptor and pteranodon takes its own share of her hits (one in six a fifth more or fewer, the toughest about 1.5 times as many; in Hard on top of Hard's own, up to 1.9 times), and one more raptor comes by chance into a room with raptors - 15% of the visits, 35% in Hard. Hard with the randomizer draws harder still: each raptor its own haste before a strike (one pounces at once, another circles her a while), each blow she takes its own weight (never lighter than the game's own), and the items of chance come leaner - fewer medicines (38 of 100, the big Med Pak rare) and smaller packs of rounds (9mm 6 to 12, shotgun and slag bullets 2 to 4, darts 1 to 3). How much, in `data\dc_user.cfg` (0 turns that part off): `rand.tough` and `rand.tough.hard` (0.2 and 0.3 - the spread of the hits), `rand.raptor` and `rand.raptor.hard` (0.15 and 0.35), `rand.haste` (0.35), `rand.bite` (0.25). `DC_EXTRA_RAPTOR=0` - no extra raptor at all; 1, all or room names win over the chance. The lines `randfoes:` and `extraraptor:` of the log say what each creature drew
- Aim assist on the gamepad: the stick turns the aim slower while the crosshair is on an enemy (`cam.aimassist` in `data\dc_user.cfg`, 0 - off)
- Vibration of the gamepad, as the game drives the DualShock: on or off in the game's own OPTION screen (KEY CONFIG > Vibration), strength `inp.rumble` in `data\dc_user.cfg`. A test: turn Heartbeat Vibration off and on (Modern Options > Graphics > Experimental > Low Health) - the pad buzzes once, whatever the game's own switch says; the log says what SDL can do with the pad, when the game first turns its motors on and whether SDL took them (`rumble:` and `pad:` lines)
- No shot before the weapon is up: Fire pressed while Regina still raises her weapon waits and fires the moment it is up, so a shot never starts from half-raised arms (`DC_AIM_FIRE_WAIT=0` - as before)
- Shot kick: the camera jumps up a little with each shot, harder for the shotgun and the grenade gun (`cam.recoil` in `data\dc_user.cfg`, 0 - off)
- Smooth textures: the game's texels are filtered without seams between neighbouring textures, distant ones do not crawl as the camera moves, and the picture is sharpened (Modern Options > Graphics > Experimental: Smooth Textures, Texture Crispness, Steady Distant Textures, Sharpening). The price of no seams: where one texture goes on over several polygons, the step between its texels on their shared edge stays sharp
- Smooth 2D screens, pictures and videos (Modern Options > Graphics > Experimental: Smooth Screens and Videos, Screen Crispness)
- Light without bands in dark gradients, flashes that no longer press a surface into one flat colour, and shading of the corners that leaves the added light alone (Modern Options > Graphics > Experimental: Dithering, Soft Highlights, Shade Room Light Only)
- Smooth outlines and close-up detail: close up, slanted lines, letters and outlines of the game's textures and 2D screens become slopes instead of steps (the blend of each cell follows the picture's diagonals), and surfaces near the camera get a fine grain of their material that hides the blur (Modern Options > Graphics > Experimental: Smooth Outlines; Close-Up Detail, 0% - off)
- Characters in their room: a soft contact shadow under the feet of Regina and the creatures (also without the lamps' shadows, so on the Steam Deck too), a thin rim of light along their edges so they do not sink into dark rooms, and a depth haze - far surfaces fade a little into the room's own light (Modern Options > Graphics > Experimental: Contact Shadows, Rim Light, Depth Haze; 0% - off)
- Mist and gun smoke: a mist drifts low over the floor in the room's own light - thick at the floor, thin higher up, its wisps drifting slowly; barely there indoors, a night ground mist in the moon's tint under the open sky. Each shot leaves a puff of smoke at the muzzle, the shotgun a thicker one, and a grenade a cloud that settles and melts away in about three seconds; the smoke takes the light of the flash, the lamps, the glowing panels and the moon. Both are light enough to stay on the Steam Deck: the mist is one pass over the pixels with no steps along the ray (Modern Options > Graphics > Experimental: Room Mist, Gun Smoke; 0% - off; `DC_MIST`, `DC_SMOKE` win, for tests). Lamp Haze no longer needs Materials: the glowing panels have their haze with Materials off too, and near the floor it grows with the mist, so the lamps glow through it
- Combat, as in the remakes: while Regina aims, the rounds in her weapon show beside the crosshair - for the shotgun also what it is loaded with (buckshot, slug, darts S/M/L, poison) - amber when few are left (4 in the handgun, 2 in the shotgun), red when it is empty, fading as she lowers the weapon. After a blow or healing a ring of her health shows for three seconds in the bottom right corner: the part a blow took flashes white and melts away, healing fills it up (both game types). Critical shots, off unless chosen: now and then (10%) a round of her handgun strikes three times as hard - in Modern only a round fired with the crosshair settled, on top of Focus Aim's x1.5 - and the crosshair flashes gold and the pad gives a short buzz (in Original the buzz alone; `crit.chance`, `crit.mult` in `data\dc_user.cfg`). Blood mist, in Modern: where a round goes into a creature a dark red mist bursts out, mostly on along the round's way, hangs a moment and settles within a second; the shotgun's and the grenade's thicker (Modern Options > Graphics > Experimental > Combat: Ammo Counter, Health Ring, Critical Shots, Blood Mist; 0% - off; `DC_HUD_AMMO`, `DC_HUD_HEALTH`, `DC_CRIT`, `DC_BLOODMIST` win, for tests)
- Surface relief: bumps, seams and bricks drawn from each texture catch the light of the room's lamps, flashes, the moon and the glowing panels (Modern Options > Graphics > Experimental: Surface Relief, 0% - flat as before). With Shadows on the lamps only choose where that light comes from: the relief is as strong as with Shadows off, and a lamp at a slant to a wall no longer embosses the texture as you come up to it. An HD pack may put beside a picture its normal map `name_n.png` (tangent space, OpenGL: green up) and its glow map `name_e.png` (Maps from Packs); `mod/tools/texpack_check.py` checks them
- A soft halo around bright lights - lamps, screens, fire and flashes - from the brightest points of the 3D picture, and its colour as the game has it or in the look of a film (Cinematic, Cold Horror, Warm Film, Bleach Bypass), with film grain and a vignette if wanted; the interface and text stay as they are (Modern Options > Graphics > Experimental: Halo Around Bright Lights, 0% - off; Colour Preset; Film Grain; Vignette)
- A VHS filter: the whole picture as a videotape on an old TV - colour that bleeds to the side, tape noise, lines that waver in irregular waves and gusts, the top lines bent to the side, the band of the heads at the bottom (Modern Options > Graphics > Experimental: VHS Filter, 0% - off). Now and then, at random moments and each time different: a tracking error (one or two bands of torn lines that roll down or up, stand and tremble, or slide and stop), the picture jumps or rolls through the frame with the black bar between pictures, snow, a clogged head that drowns the picture in streaks, a crease of the tape, a turn of the hue, a dip of the brightness; the noise breathes stronger and weaker. How often and how wildly: VHS Chaos (50%; 0% - none of it). The steady look: VHS Tape - Fresh Tape, Rental Copy (as the first filter), Worn Tape, Copy of a Copy
- Wounds on the screen, as in the remakes: as Regina weakens, the edges of the 3D picture darken (from 60% of her health), and from 45% a red mask at the edges beats with her heart - lub-dub, faster as she nears death; a blow flashes red from the edges, bleeding keeps a faint red beat. The Remake style adds veins at the edges, colour that drains from the picture and edges that smear on each beat; Classic is the darkness and the red pulse alone. In danger the pad beats with her heart too. The interface and text stay as they are; nothing in scenes and menus, and the game's own fades dim it (Modern Options > Graphics > Experimental > Low Health: Low Health Effect, 100%, 0% - off; Low Health Style; Heartbeat Vibration). For a look without getting hurt: `DC_HURT_TEST=0.1` (her share of health)
- A sharp picture on a big screen: when the window or the monitor is bigger than the picture the game renders (Render Resolution), AMD FidelityFX Super Resolution 1.0 enlarges it instead of a smooth stretch - edges stay crisp and fine detail comes back, and each of its pixels lands on a pixel of the screen, with no second blur on the way. FSR's own sharpening then takes the place of Sharpening (Modern Options > Graphics > Experimental > Upscaling: Upscaling Filter - FSR 1.0 or Bilinear; FSR Sharpness, 80%, 0% - none). On a docked Steam Deck a lower Render Resolution with FSR gives more frames for little loss of detail. `DC_FSR=0` and `DC_FSR_SHARP=0.5` win over the settings, for tests
- More frames on the Steam Deck: the shader of the 3D picture needs far fewer registers (on the Deck's GPU 10 groups of pixels at a time instead of 6, also in frames with a shot's flash), the mod's effects that are off leave the shader altogether, and the halo's blur takes fewer samples. One press lowers the heavy settings: Modern Options > Graphics > Experimental > Faster on Steam Deck - Render Resolution 720p, FXAA, Ambient Occlusion Low; Shadows, Lamp Haze, Materials, Smooth Outlines, Surface Relief and Close-Up Detail off (each can be turned back by hand)
- Anisotropic filtering of the HD textures from mods (Modern Options > Graphics > Experimental: Anisotropic Filtering, after a restart). The settings of that page are kept in `data\dc_user.cfg` (`gfx.texfilter`, `gfx.texsharp`, `gfx.texfar`, `gfx.sharpen`, `gfx.screenfilter`, `gfx.screensharp`, `gfx.dither`, `gfx.lightsoft`, `gfx.aolit`, `gfx.aniso`, `gfx.texedge`, `gfx.relief`, `gfx.detail`, `gfx.contact`, `gfx.rim`, `gfx.depthfog`, `gfx.mist`, `gfx.smoke`, `gfx.bloodmist`, `hud.ammo`, `hud.health`, `game.crit`, `gfx.bloom`, `gfx.grade`, `gfx.grain`, `gfx.vignette`, `gfx.vhs`, `gfx.vhs_chaos`, `gfx.vhs_tape`, `gfx.hurt`, `gfx.hurt_style`, `gfx.hurt_pad`, `hurt.from`, `hurt.red`, `gfx.upscale`, `gfx.fsr_sharp`, `mods.maps`, `mods.texdump`); the `DC_*` variables of the environment win over them, for tests
- Mod support: a mods folder the game picks up while running, and [Dino Crisis ME Studio](https://github.com/Rotmill/Dino-Crisis-Studio) to export and replace characters, rooms, textures, sounds and videos
- Models from mods move as smoothly as the game's own: in the frames between the game's ticks each bone of a character from mods (Regina, a creature, an NPC) and of a weapon from mods in her hand goes its share of the way to the next pose, along the same bones the game's own models follow - a model from mods no longer stands at the pose of the tick and then jumps (`DC_MESH_WARP=0` - as before)
- Textures exported by the game itself, without Studio: Modern Options > Graphics > Experimental > Export Game Textures (or `DC_TEX_DUMP=1`) - each texture the game draws goes to `texdump\textures\<room>\` next to `DinoCrisisME.exe` as a PNG with its line of `index.txt`, ready to draw over and put into `mods`; `mod/tools/texpack_check.py` takes that folder as the originals

## How it works

Nothing of the game is in this repository or in the installer. Setup reads your own disc image, recompiles the game's code to C and builds it on your PC together with the mod (a few minutes). The compiler and everything else it needs come with Setup.

That is also why there is no ready-made game to download: the built game contains code from your disc.

## Requirements

Your own Dino Crisis disc image (Track 1 `.bin` or `.cue`), one of:

| Disc | Code | |
|---|---|---|
| Dino Crisis (USA) v1.1 | SLUS-00922 | |
| Dino Crisis (USA) v1.0 | SLUS-00922 | |
| Dino Crisis (Europe) PAL, English | SLES-02207 | + `.sbi` |
| Dino Crisis (France) PAL | SLES-02208 | + `.sbi` |
| Dino Crisis (Germany) PAL | SLES-02209 | + `.sbi` |
| Dino Crisis (Italy) PAL | SLES-02210 | + `.sbi` |
| Dino Crisis (Spain) PAL | SLES-02211 | + `.sbi` |
| Dino Crisis (Japan) | SLPS-02180 | |
| Dino Crisis, Russian translations | SLUS-00922 | the USA disc translated: VIT / Akella (also v2 and ViT v3), Vector, Golden Leon, Enterity, RGR Studio, Paradox |
| Dino Crisis, Russian voice-over | SLPS-02180 | the Japanese disc, by SRU |
| Dino Crisis, Arabic translation | SLPS-02180 | by abodora |

`.sbi` is the LibCrypt file of a PAL disc, next to the image (the same file DuckStation uses).

Windows 10 or 11, 64-bit, a graphics card with Vulkan.

## Known issues

- Integrated graphics. At the first start the game turns its graphics down once: Shadows off, Ambient Occlusion Low, Anti-Aliasing SMAA. You can change them in Modern Options > Graphics.
- Windows 11 Smart App Control. If setup stops at "Recompiling the game to C", this Windows feature is probably on. It only lets through apps it already knows, and the game is built from your disc right on your PC, so to Windows it is a brand-new app. To install and play, set Smart App Control to Off (Windows Security > App & browser control > Smart App Control settings) and run setup again.

## Reporting a problem

Send the log to the developer: `DinoCrisisME_log.txt` next to `DinoCrisisME.exe`, or `install-log.txt` in the install folder if setup stopped. For motion that jerks, start the game with `DinoCrisisME_diag.bat` from Releases (put it next to `DinoCrisisME.exe`): the log then also tells what the frames between the game's ticks did. Attach it to an [issue](https://github.com/dedlexa4-art/Dino-Crisis-Modern-Edition/issues), or use the Discord link in the game's main menu.

## What is in this repository

- `mod/` - everything Setup uses to build the game:
  - `src/` - the mod's runtime: renderer, camera, controls, menus, BIOS replacement, mods loader
  - `patches/` - the mod's changes to the recompiler framework
  - `generated/`, `versions/` - hooks into the recompiled game code, per disc version
  - `shaders/`, `assets/`, `config/`, `collision/` - shaders, the mod's own images and data, default settings, camera collision
  - `build/`, `project/`, `tools/` - build plans, the game project, the scripts Setup runs
  - `tools/repatch.py` - after an edit of the runtime, makes the framework patch and the 19 version patches anew (`tree`, `make`, `verify`; CI runs `verify`)
  - `tools/texpack_check.py` - a review of an HD texture pack (`mods\<pack>\textures\index.txt`, `screens\index.txt`): lines the game skips, missing PNGs, scale, alpha, colour against the textures exported from the game, duplicates, textures not replaced yet (`python mod/tools/texpack_check.py PACK --originals DIR --csv report.csv`; Pillow makes it faster, not needed)
- `.github/workflows/` - `checks.yml` checks the Python scripts on every push; `release.yml` builds Setup and `DinoCrisisME_unpacked.zip` and, on a `v*` tag (`git tag v1.08 && git push origin v1.08`), publishes them as a release
- `installer/` - the setup window (`Setup.cs`), the install script (`dcme_install.py`), the uninstaller, the README that comes with Setup

Not here: the compiler (llvm-mingw), Python, SDL2, the Vulkan headers and the recompiler framework [psxrecomp](https://github.com/mstan/psxrecomp) at a fixed commit. Setup and `DinoCrisisME_unpacked.zip` carry them: `release.yml` puts them in (a Setup without psxrecomp downloads it). Also not here: the packaging scripts that comments in the code mention (`rebuild.ps1`, `tools/make_version.py`); the files they make (`mod/build/*.plan.json`, `mod/versions/*/version.txt`, `dc_version.h`) are committed, so they are not needed to install.

## Licence

The mod's own files: MIT (`LICENSE`). Recompiler framework and the mod's changes to it: PolyForm Noncommercial 1.0.0. Other parts: `mod/THIRD-PARTY.txt`.

Dino Crisis belongs to Capcom. This is a free fan mod, not made or endorsed by Capcom. The installed game holds code recompiled from your disc: for your own use, do not share or sell it.
