DINO CRISIS - Modern Edition v1.08.1

Dino Crisis (PS1) for Windows: over-the-shoulder camera, widescreen,
modern graphics.


DISC

Your own Dino Crisis disc image (not included), one of:

  Dino Crisis (USA) v1.1               SLUS-00922
  Dino Crisis (USA) v1.0               SLUS-00922
  Dino Crisis (Europe) PAL, English    SLES-02207   + .sbi
  Dino Crisis (France) PAL             SLES-02208   + .sbi
  Dino Crisis (Germany) PAL            SLES-02209   + .sbi
  Dino Crisis (Italy) PAL              SLES-02210   + .sbi
  Dino Crisis (Spain) PAL              SLES-02211   + .sbi
  Dino Crisis (Japan)                  SLPS-02180
  Dino Crisis, Russian translations    SLUS-00922   the USA disc translated:
    VIT / Akella (also v2 and ViT v3), Vector, Golden Leon, Enterity,
    RGR Studio, Paradox, Paradox / Akella
  Dino Crisis, Russian voice-over      SLPS-02180   the Japanese disc, by SRU
  Dino Crisis, Arabic translation      SLPS-02180   by abodora
  Dino Crisis, Brazilian Portuguese    SLUS-00922   the USA disc patched with
    the fan translation v1.3 by Lion-Man, Master_Luc and ajkmetiuk
  Dino Crisis, Polish                  SLUS-00922   the USA disc patched with
    the fan translation 0.9.0-beta.1 by RetroFajne.pl

.sbi: the LibCrypt file of your PAL disc dump, next to the image (the same
file DuckStation uses); the game says if it is the file of another disc.
Setup checks the image and says if it is not supported.


INSTALL

  1. Download DinoCrisisME_Setup.exe and run it.
  2. Choose your disc image (Track 1 .bin or .cue).
  3. Choose the folder where to install and press Install.

  Without the setup window: download DinoCrisisME_unpacked.zip from
  Releases (the same files Setup carries), unpack it and run from that
  folder:

  mod\tools\python\python.exe -I installer\dcme_install.py -DiscPath "D:\Dino Crisis (USA) (v1.1) (Track 1).bin" -InstallPath "C:\Games\DinoCrisisME"

  Windows 10 or 11, 64-bit, a graphics card with Vulkan.


KNOWN ISSUES

  Integrated graphics. At the first start the game turns its graphics
  down once: Shadows off, Ambient Occlusion Low, Anti-Aliasing SMAA,
  and Render Resolution 720p if it is still slow.
  You can change them in Modern Options > Graphics.

  Windows 11 Smart App Control. If setup stops at "Recompiling the game
  to C", this Windows feature is probably on. It only lets through apps
  it already knows, and the game is built from your disc right on your
  PC, so to Windows it is a brand-new app. To install and play, set
  Smart App Control to Off (Windows Security > App & browser control >
  Smart App Control settings) and run setup again.


PROBLEMS

  Send the log to the developer (Discord link in the main menu, or
  github.com/Rotmill/Dino-Crisis-Modern-Edition/issues):
  DinoCrisisME_log.txt next to DinoCrisisME.exe, or install-log.txt in
  the install folder if setup stopped.
  Motion that jerks: put DinoCrisisME_diag.bat (Releases) next to
  DinoCrisisME.exe, start the game with it, play 10-20 seconds there and
  send the log it wrote.

  The game runs slow: press F1 in the game, play the slow part, press F1
  again and send DinoCrisisME_perf.txt (next to DinoCrisisME.exe) too.


Quicksave: F10 save, F7 or Del load, PageUp / PageDown slot (100 slots,
data\quicksaves). To change the keys: MODERN OPTIONS > CONTROLS.
Hard Mode: MODERN OPTIONS > GAME > Hard Mode, or HARD on the difficulty
screen of a new game (below). Regina takes more damage
and bleeds faster, the dinosaurs need more hits, Med Paks heal less, and
there are no quicksaves - only the save rooms of the game. How much, in
data\dc_user.cfg (1 - that rule off): hard.taken (1.5), hard.bleed (2),
hard.dinohp (1.6 times the hits), hard.heal (0.7 of a Med Pak),
hard.haste (4 - a raptor stamping before a strike decides 4x faster).
What the dinosaurs and the game do, for a report: put
DinoCrisisME_aitrace.bat (Releases) next to DinoCrisisME.exe, fight a
few raptors, pick up some rounds, let a raptor chase Regina through a
door, and send the log (what to do is written in the bat).
For a mode of chance (random creatures, rounds and Med Paks) that is
being prepared: DinoCrisisME_randtrace.bat (Releases) next to
DinoCrisisME.exe, walk through some rooms, pick up a few things, use a
Med Pak, and send the log (what to do is written in the bat).
One more raptor, the first step of that mode: DC_EXTRA_RAPTOR=1 (in
Steam's launch options: DC_EXTRA_RAPTOR=1 %command%) - one more raptor
comes into the first room with raptors after a load (a save, a new
game, a quicksave, Continue); all - into every room with raptors;
ST30C,ST112 - into those rooms. A room counts when a raptor of it is
alive or its script brings raptors that hunt; one whose raptor is only
there for a scene or to stand (the first rooms of the game) waits a
while, then the raptor of a load goes on to the next room. It is the
room's own raptor, made by the game; the log says where it came or why
not (extraraptor:).
The items of chance: DC_RAND_ITEMS=1 (in Steam's launch options:
DC_RAND_ITEMS=1 %command%) - the rounds and the medicines the rooms
give are drawn anew from a seed: the same seed - the same items in the
same places, every visit; another number (or a word) - another set.
Keys, weapons, files, the .40 S&W, the grenades and the items with a
model of their own stay; a taken item stays taken. DC_RAND_EMPTY=1 (a
try) - half of the empty places of the scripts get an item too. The
log says what was drawn where and what she took (randitems:).
HARD and the randomizer on the difficulty screen of a new game (the
one after NEW GAME): HARD after EASY (the game's NORMAL with Hard
Mode) and under them RANDOMIZER ON / OFF (the items of chance). Right
on EASY - HARD; Down - the randomizer's row: Left, Right or Cross turn
it over, Up - back, Start - the game at once. The mouse chooses too.
The choice is applied when the game begins and kept in
data\dc_user.cfg: rand.items (1 - on), rand.seed (a new seed for
every new game; LOAD GAME plays with the last choice). DC_RAND_ITEMS
in the launch options wins over it; DC_NEWGAME=0 - the screen as the
game has it. The log says what was chosen (newgame:).
More chance with the randomizer on: each raptor and pteranodon takes
its own share of her hits (one in six a fifth more or fewer, the
toughest about 1.5 times; in Hard on top of Hard's own, up to 1.9),
and one more raptor comes by chance into a room with raptors (15% of
the visits, 35% in Hard). Hard with the randomizer draws harder: each
raptor its own haste before a strike, each blow she takes its own
weight (never lighter than the game's), and leaner items - fewer
medicines, smaller packs of rounds (9mm 6-12, shells 2-4, darts
1-3). In data\dc_user.cfg (0 - that part off): rand.tough (0.2),
rand.tough.hard (0.3), rand.raptor (0.15), rand.raptor.hard (0.35),
rand.haste (0.35), rand.bite (0.25). DC_EXTRA_RAPTOR=0 - no extra
raptor at all. The log says what each creature drew (randfoes:).
Aim assist (gamepad): while the crosshair is on an enemy the stick turns
the aim slower. Strength: cam.aimassist in data\dc_user.cfg (0.5 - half
speed, 0 - off, at most 0.9).
Vibration (gamepad): on or off in the OPTION screen of the game itself
(KEY CONFIG); strength: inp.rumble in data\dc_user.cfg (1 - full, 0 -
off). Test: turn Heartbeat Vibration (Graphics > Experimental) off and
on - the pad buzzes once; the log lines rumble: and pad: say what the
pad and the game did.
No early shot: Fire pressed while Regina raises the weapon fires as
soon as the weapon is up.
Shot kick: with each shot the camera jumps up a little, by the weapon;
cam.recoil in data\dc_user.cfg (1 - default, 2 - double, 0 - off).
Textures: the game's texels are smoothed, without seams between the
pictures of a texture page. That, sharpening, smooth 2D screens and
videos, light without bands and the other picture settings of the mod
are in Modern Options > Graphics > Experimental (a page in plain text;
the values are kept in data\dc_user.cfg).
Relief: bumps and seams of the textures catch the light of the lamps and
the shots (Surface Relief there). An HD pack may put name_n.png (its
normal map) and name_e.png (what glows) beside a picture. The relief is
as strong with Shadows on as with them off.
Light and colour (there too): a soft halo around lamps, screens, fire
and flashes (Halo Around Bright Lights, 0% - off), the colour of the
3D picture as the game has it or as a film (Colour Preset: Cinematic,
Cold Horror, Warm Film, Bleach Bypass), Film Grain and Vignette. The
interface and text stay as they are.
Cracks: where two polygons meet, a crack of a pixel or two showed the
empty background, and the haze and the mist made dark specks of it
along the edges (most round a lamp's halo). Such a crack now takes the
colour and the depth of the polygons beside it (DC_SEAL=0 - off, for
tests). The haze round the lamps is finer: a distant lamp's no longer
breaks into blotches and squares.
Terminals: the briefing's terminal, where Regina reads the message,
and the other terminals of the game lay a copy of the last picture at
half its brightness under each new page. A frame now and then lost its
page under that copy and flashed dim. The copy is drawn flat, under the
page; a frame due between the copy and its page shows the other buffer
or keeps the previous picture (DC_COPY_2D=0, DC_COPY_TAIL=0 - off, for
tests).
Lens (there too): Lens Distortion - the 3D picture bends a little, as
through a camera lens; Chromatic Aberration - towards the edges its
colours part, red outwards and blue inwards (0% - off). The interface
and text stay straight.
VHS Filter (there too): the whole picture as a videotape on an old TV -
colour that bleeds, tape noise, lines that waver in irregular waves
(0% - off). At random moments: tracking bands, jumps and rolls of the
picture, snow, a clogged head, a crease, a turn of the hue, a dip of the
brightness. VHS Chaos - how often and how wildly (0% - never); VHS Tape -
Fresh Tape, Rental Copy, Worn Tape, Copy of a Copy.
Low Health (there too): as Regina weakens, the edges of the picture
darken and a red mask at the edges beats with her heart - faster as she
nears death; a blow flashes red. Low Health Effect (100%, 0% - off),
Low Health Style - Remake (veins, colour draining away, the edges
smearing on each beat) or Classic (the darkness and the red pulse);
Heartbeat Vibration - in danger the pad beats with her heart. The
interface and text stay as they are; nothing in scenes and menus.
Upscaling (there too): when the screen is bigger than the picture the
game renders (Render Resolution), AMD FSR 1.0 enlarges it instead of a
smooth stretch - crisp edges, fine detail, each pixel on a pixel of the
screen. Upscaling Filter - FSR 1.0 or Bilinear; FSR Sharpness (80%,
0% - none) takes the place of Sharpening. On a docked Steam Deck a
lower Render Resolution with FSR gives more frames for little loss.
Close up (there too): Smooth Outlines - slanted lines, letters and
outlines of the textures and screens become slopes, not steps;
Close-Up Detail - a fine grain of the material on surfaces near the
camera hides their blur (0% - off).
Characters and depth (there too): Contact Shadows under the feet of
Regina and the creatures (also without the lamps' shadows), Rim Light
along their edges in dark rooms, Depth Haze - far surfaces fade a
little into the room's own light.
Mist and smoke (there too): Room Mist - a mist low over the floor in
the room's own light, barely there indoors, a night ground mist under
the open sky; Gun Smoke - a puff at the muzzle after each shot (the
shotgun a thicker one), a cloud after a grenade that settles and
melts away (0% - off). Lamp Haze works with Materials off too.
Combat (there too): Ammo Counter - while Regina aims, the rounds in
her weapon beside the crosshair (the shotgun's load too), amber when
few, red when empty; Health Ring - after a blow or healing, her health
in the bottom right corner for a moment; Critical Shots (off unless
chosen) - now and then a handgun round strikes three times as hard (in
Modern only with the crosshair settled): a gold flash, a short buzz;
Blood Mist - in Modern a dark red mist where a round goes into a
creature, the shotgun's and the grenade's thicker (0% - off).
Shell Casings (Combat, there too, off unless chosen): the handgun's
spent brass and the shotgun's shells (as she works the pump) fly out
to Regina's right, ring off the floor and lie there: at 100% till she
leaves the room, below that they fade sooner (half a minute at 50%);
the last forty lie, and as a new one comes the oldest of the rest
fades. Darts and grenades leave none. casings.pump in
data\dc_user.cfg (0.35) - the seconds from the shot to the pump. The
game's own small casings still fly beside them for now; the lines
casings probe: of the log tell how they are made.
Camera Shake (Combat, there too): in Modern the camera shakes when
Regina takes a blow and trembles while the game shakes the pad (its
own Vibration on); it comes back where it was (100%, up to 200%,
0% - off). Noise Draws Raptors (there too, off unless chosen): the
raptors hear her shots - the more she fires, the likelier one more
raptor comes into a room that has raptors (never into one without);
the noise fades in a minute or two. noise.max in data\dc_user.cfg
(0.5) - the most a visit gets. DC_EXTRA_RAPTOR=0 - none at all.
Steam Deck: Faster on Steam Deck (there too) lowers the heavy settings
in one press - Render Resolution 720p, FXAA, Ambient Occlusion Low;
Shadows, Lamp Haze, Materials, Smooth Outlines, Surface Relief and
Close-Up Detail off. Each can be turned back by hand.
Install again into the same folder (an update): the saves, the settings
and your buttons stay (data\dc_user.cfg); input.ini is this version's,
the old one kept as input.ini.bak.
Remove the game: Uninstall.exe in its folder (the saves and mods there go too).
Portable: the game folder can be moved with the disc image in it.
Mods: the mods folder next to DinoCrisisME.exe, made with Dino Crisis ME
Studio (separate download). A downloaded mod: its folder into mods.
Characters and weapons from mods move between the game's ticks as
smoothly as its own models (DC_MESH_WARP=0 - the pose of the tick).
Textures without Studio: Modern Options > Graphics > Experimental >
Export Game Textures, and play. The game writes each texture it draws
to texdump\textures next to DinoCrisisME.exe, with its line of
index.txt. Copy that textures folder into mods (or into mods\<pack>\
with a mod.json) and draw over the PNGs, keeping their names, 2 or 4
times bigger.
HD texture packs: unpack the pack into a folder in
mods\Third-Party Texture Packs and start the game.

Dino Crisis belongs to Capcom. This is a fan mod, not made or endorsed by
Capcom. Mod: MIT (LICENSE.txt). Recompiler framework: PolyForm
Noncommercial, noncommercial use only. Other parts: THIRD-PARTY.txt.
The installed game holds code recompiled from your disc: for your own use,
do not share or sell it.
