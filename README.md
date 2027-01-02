# DSFast - DraStic for OnionOS, faster (libdsfast)

This fork adds **libdsfast**, a small library loaded by the DraStic launcher on OnionOS / RedOnion
(Miyoo Mini, Mini Plus, Mini v4, Mini Flip). DraStic r2.5.0.4 itself is **not changed**: the library replaces the
frame limiter, the page flip and a few timing and drawing details, and places the threads on the two CPU cores.
Since Beta 5.1 the zip also ships an updated build of steward-fu's SDL2 layer (by ksielick) and of the ALSA layer.

Result: full speed with **every frame drawn** in normal scenes and smooth frame pacing.

## Status: 1.1.1

It was developed and measured on a **Miyoo Mini Plus**; the **Mini v4** has been tested by a player
(Outrageous-Chef-8029, who also helped find the RC1 fix); the **Mini v2/v3 and Mini Flip are untested**.

Please open an issue with your device, OnionOS/RedOnion version, the games you played and for how long, and
anything wrong: crashes, freezes, the device turning off, audio problems, slowdowns or stutters. Please attach
`Emu/NDS/dsfast.log` (written when you leave a game: screen mode, flip mode, measured refresh rate, frames per second,
device model, real CPU clock, emulation time per frame and frames skipped).

## Install

1. Download the zip of the latest release (`DraStic-dsfast-OnionOS-RedOnion-<version>.zip`) from the Releases page.
2. Unzip it to the root of the SD card, replacing files when asked. It contains only:
   - `Emu/NDS/launch.sh` (the Onion launcher with the changes below)
   - `Emu/NDS/libs/libdsfast.so`
   - `Emu/NDS/libs/libasound.so.2` (sound library with ksielick's fixes: no pop when a game opens or closes)
   - `Emu/NDS/libs/libSDL2-2.0.so.0` (DraStic's SDL2 layer with ksielick's changes: no screen copy per frame,
     high resolution with swapped screens fixed; and the new menu, see below)
   - `Emu/NDS/libs/dsfast_update.sh` and `cacert.pem` (the menu's "Check for updates")
   - `Emu/NDS/resources/lang/` (the texts of the menu in the languages it knows)
3. Play. Saves, save states, layouts and settings are kept.

**After updating OnionOS or RedOnion, unzip this package again.** A system update puts back the original DraStic
launcher, sound library and settings, and libdsfast stops being used (DraStic runs as before, slower). Reinstalling
brings it back, and the launcher sets DraStic's 3D thread and frameskip again when it finds the system's settings.

To go back, reinstall the Onion package (it puts back the original `launch.sh`, `libSDL2-2.0.so.0` and
`libasound.so.2`) and delete `Emu/NDS/libs/libdsfast.so`.

## The menu (new look in 1.0, same functions)

DraStic used to have two menus: its own (MENU+SELECT) and the one of the SDL2 layer (MENU+START). They are now **one menu,
which opens with either shortcut**, with six pages: Game, Screen, 3D, Speed, Controls and System. The change is only in how it looks
and is organised: **everything that was in the two menus is still there**, with a line that explains each option.
Move with the D-pad, change pages with L and R, choose with A, go back with B.

New functions (1.0), in the System page but for the stylus:
- **Check for updates**, only on the devices with Wi-Fi (Mini Plus, Flip): asks GitHub for the last release, shows what is new,
  and with A downloads and installs it. The connection is checked with Mozilla's list of certificates and the zip with the SHA-256
  that GitHub gives; if anything fails, the version there stays. The new one is used from the next time a game opens. Once
  each time the console is on, opening the menu looks by itself and only tells. Pre-releases are not offered.
- **Save by itself** (off unless turned on): every 5, 10, 15 or 30 minutes of play the automatic state is written again. The
  game waits 14-17 ms, and a heavy one may slow down for a moment while the card is written.
- **Stylus** (Controls page): speed (a top speed, in real time; the original counted the processor time of DraStic, so it changed
  from game to game) and **acceleration**, 1 to 10 or off. A short press moves one pixel; R is the slow speed, a percentage of the normal one (5 to 90%), always even: no acceleration.
- **Cheats** (Game page) now also work with **translated or changed ROMs**: DraStic only knew the untouched ones. The codes of the same game and region are listed, all turned off, and the menu says so. A code also takes effect at once; many needed the game to be started again.
  They come from `Emu/NDS/usrcheat.dat` (the R4 format; a newer one can be put in its place, a system update may put its own back).
  Your own go in the folder `Emu/NDS/cheats`, a text file for each game with the exact name of the ROM and `.cht`
  (`Mario Kart DS.nds`: `Mario Kart DS.cht`), and come first in the list. Action Replay codes, a `+` after the name if it starts turned on:

  ```
  [Infinite Lives]+
  020973EC 00000063
  [Infinite Coins]
  02097454 00000064
  ```
- **Second screen in high resolution** (3D page, off unless you turn it on): the other screen in a corner, see-through, over the high-resolution one. It takes 1 to 4 ms per frame: for the lighter games. **Small screen size** (Screen page): 170x128 to 256x192, also for the "Small on big" layout.
- **Buttons** (Controls page, 1.1): every button but MENU can be changed, L2 and R2 included, and the stylus and the swap of the
  screens can go on any button, or on none. The menu also opens with the stylus in use.
- **Overlay**: drawn once per frame instead of twice, less than half the cost in low resolution.
- **All options as they came**: every option and the buttons go back; saves, menu language and DS user stay.

`launch.sh` works both in `Emu/NDS` and, as RedOnion's optional package has it, in `Emu/NDS/dsfast` with its `libs` beside it;
an update goes to the folder it was started from.

The menu is in English, Portuguese (Brazil), Spanish, French, Italian and German (System > Menu language).

## Measured

The DraStic that comes with RedOnion against 1.0 on a Mini Plus: same scenes, same clock, each with the options it comes with, both
measured from outside in the same way (DraStic's own frame counter and the new pictures, 45 s; one sent twice counts once).

| 1600 MHz | Standard DraStic | 1.0 |
|---|---|---|
| **Low resolution** | | |
| Mario Kart DS (race) | 100% speed, 35 pictures/s | **100%, 58** |
| Zelda: Spirit Tracks (title) | 98%, 15 | **100%, 30** |
| GTA: Chinatown Wars | 92%, 19 | **100%, 30** |
| **High resolution** | | |
| Mario Kart DS (race) | 98%, 19 | **100%, 59** |
| Zelda: Spirit Tracks (title) | 75%, 8 | **100%, 29** |
| GTA: Chinatown Wars | 67%, 13 | **100%, 30** |

These are the new pictures of the big screen. GTA and that Zelda scene are 30 fps games: 30 there means that none is missing. At 1800 MHz the speed of the standard one is 100%, 99% and 95% in low resolution and 100%, 82% and 72% in high resolution; 1.0 stays at 100%.

The standard launcher runs at 1500 MHz.

With the first versions, in low resolution at 1800 MHz, the recorded Mario Kart DS race had 99.8-99.9% of the refreshes of the
screen showing exactly the next frame (also at 1600 MHz, the clock of the Mini and the Flip).

Other games measured: Zelda Phantom Hourglass and Spirit Tracks, Super Mario 64 DS, GTA Chinatown Wars, Metroid Prime
Pinball. Heavy scenes with 3D on both screens (e.g. Spirit Tracks' title screen) are still below full speed; there
the 3D split (item 11) raised exact frames from 84% to 93% on the Mini Plus.

## What it does

All details, with the measurements behind each one, are in the comments at the top of [`onion/dsfast.c`](onion/dsfast.c).

1. **Frame limiter** rewritten without the 10 ms kernel tick: the Miyoo's kernel wakes sleeping threads only
   every 10 ms, so DraStic's waits were too long. Waits now sleep only the safe part and spin for the rest.
2. **Page flip without blocking** (3 framebuffer pages; the flip waits for the vsync in its own thread), on the
   640x480 screens and, since Beta 3, on the 752x560 screen of the Mini v4 and Flip.
3. **Video thread woken as soon as a frame is ready** (instead of polling every 10 ms).
4. **Limiter follows the screen**: the panel refreshes at ~59.67 Hz, not 60.
5. **Sound stretched by the same 0.55%** so the sound chip never runs dry (no clicks).
6. **Threads placed on the two cores**: emulation, 2D and flip on core 0; 3D, audio and video on core 1.
7. **SDL video thread at a higher priority** than the 3D thread on core 1.
8. **Hidden screen not drawn** in single-screen layouts (and its 3D not rendered when nothing reads it back).
9. **DraStic menus with less lag**.
11. **3D split over both cores** only while the emulation keeps waiting for the 3D (3D on both screens).
12. **Frameskip only for real peaks**: a frame is skipped only when the emulation is more than 22 ms late
    (DraStic: 3 ms; 6 ms until RC1). In high resolution, 6 -> 22 ms: GTA Chinatown Wars at 1800 MHz 58 -> 15 frames
    skipped in a minute, Spirit Tracks' opening at 1600 MHz 2128 -> 1876, at the same game speed.
13. **A clock that never jumps back**: DraStic's own clock jumped back ~71 minutes every ~71.6 minutes of play
    and whenever the system time changed, which froze the game (fixed in Beta 2, reported and fixed by
    Kmieciu4ever).
14. **Blur remembered**: the Blur/Pixel choice of the screen (MENU+B) is kept between sessions (Beta 3).
15. **Menu settings remembered**: the CPU clock chosen in the menu (MENU+START) and the screen the stylus is on
    are kept between sessions (Beta 4).
16. **Screen copy off the emulation**: the copy of each finished frame for the video thread runs on the second
    core, so the emulation goes on at once: fewer stutters (Beta 4).
17. **Faster high-resolution 3D** (`hires_3d = 1`, Beta 5): the 4x polygon drawing and the vertex lighting
    redone in NEON (bit-exact), the hidden Engine B skipped, the 3D shared between both cores and thread
    priorities that apply only in high resolution (ksielick's PRs 6 and 7). GTA Chinatown Wars, recorded drive:
    2315 -> 3359 frames on screen in 75 s. A delay over 100 ms is dropped instead of being made up by running
    fast, and the sound resyncs after an 80 ms gap (ksielick's PR 5).
18. **No screen copy at all** (Beta 5.1, ksielick): the SDL2 layer hands each finished frame straight to the 2D
    accelerator (MI_GFX) from two alternating buffers, in low and high resolution. High resolution with swapped
    screens (`screen_swap = 1`) showed a frozen picture with the old layer; now it is drawn, full screen.
    Mario Kart DS in high resolution, same recorded race: frames on screen 4368 -> 4557 in 80 s, frames shown
    for two refreshes or more halved; GTA Chinatown Wars in high resolution 3613 -> 3785; low resolution the same
    or slightly lighter (9.2 -> 8.0 ms per frame in Mario Kart DS).
19. **Steady 30 fps pacing** (Beta 5.2, ksielick's PR 4 adapted): when a game alternates a light and a heavy
    frame (30-fps games, or manual frameskip 1 in high resolution), the light frame lends its wait to the heavy
    one, so each picture stays two refreshes on screen more evenly. `DSFAST_NO_PAIR30=1` turns it off. No effect
    on 60-fps games (Mario Kart DS at 640x480: no frame affected).
20. **Screen layout kept after high resolution** (Beta 5.3, reported by Successful-Engine-11): closing a game
    while in high resolution used to save the default layout (display 8) in `settings.json`, so the next game in
    low resolution lost the layout chosen in the menu. The SDL2 layer now saves the low-resolution layout that was
    in use before high resolution.
21. **Video thread woken at the frame hand-off** (Beta 5.4, ksielick's PR 9): with the SDL2 layer of Beta 5.1 the
    thread that puts each frame on screen used to wait for the end of the emulated frame before starting; it now
    starts as soon as the frame is handed over, when the frame before was drawn too (so manual frameskip 1 and the
    30-fps pacing are unchanged). `DSFAST_NO_EARLYWAKE=1` turns it off. GTA Chinatown Wars in high resolution,
    frameskip 0, same recorded drive (2 rounds of 80 s): 4541 / 4525 -> 4572 / 4575 frames on screen; frameskip 1
    and Mario Kart DS at 640x480 unchanged.
22. **Transparent small screen drawn by the 2D accelerator** (Beta 5.5, SDL2 layer): with the small screen of layouts
    0 and 1 made transparent in the menu (alpha), the SDL2 layer mixed it with the picture under it pixel by pixel
    on the CPU; the 2D accelerator now does it. GTA Chinatown Wars, minimap as the small screen, alpha 5: CPU time
    of the video thread 2330 -> 480 ms per 20 s (~1.5 ms less per frame). `MIYOO_SW_ALPHA=1` brings back the old
    CPU blend.
23. **Mirror instead of rotate** (Beta 5.5, SDL2 layer): the panel is mounted upside down, so each picture was
    rotated 180 degrees by the 2D accelerator. Mirroring it on both axes gives exactly the same picture and is
    lighter for the accelerator: big screen 2-3 -> 1-1.5 ms, frame ready -> page flip asked 2.85 -> 1.85 ms.
    `MIYOO_ROTATE180=1` brings back the rotation.
24. **Early page flip** (Beta 5.5, SDL2 layer): the flip is asked for as soon as the last picture is handed to the
    2D accelerator, without waiting for it to finish, when that picture starts at line 80 of the page or lower
    (the panel reaches it ~2.5 ms after the refresh, the accelerator finishes ~1.3 ms after the request): frame
    ready -> flip asked 1.85 -> 0.63 ms. With 23, each frame reaches the screen ~2.2 ms sooner, same picture.
    `MIYOO_EARLYFLIP=0` turns it off.
25. **ROM reads that do not stop the emulation** (Beta 5.5): big games (GTA Chinatown Wars, 128 MB) do not fit in
    the RAM, and every game card read that reached a part not yet in memory stopped the whole emulation until
    the SD card answered, several times in a row while the game streams the city. Now the card transfer is held
    (the card stays busy, as on a real DS) while a thread on core 1 reads the data, and the emulation goes on.
    GTA Chinatown Wars, recorded drive, 96 s: emulation stops waiting for the SD card 503 -> 8, worst frame
    178 -> 130 ms (high resolution: 502 -> 5, 176 -> 129 ms). Games that do not use this transfer are not
    affected. `DSFAST_ASYNCROM=0` turns it off.
26. **Game card reads by the CPU that do not stop the emulation** (Beta 5.6): some games (Pokemon Black and White,
    256 MB) read the card word by word instead of by DMA, waiting for the card's "data ready" bit. DraStic set that
    bit at once, so a read that reached a part of the ROM not yet in memory stopped the whole emulation until the SD
    card answered. Now the bit is held clear while a thread on core 1 reads the data, the game's own wait loop keeps
    running (as on a real DS) and the emulation goes on. Pokemon Black, recorded walk in and out of houses, 93 s:
    worst frame 66 -> 36 ms, frames over 33 ms 5 -> 1, the ~240 ms freeze when entering a house is gone.
    `DSFAST_ASYNCCPU=0` turns this part off (`DSFAST_ASYNCROM=0` turns off both).
27. **Squashed picture on the Mini v4 and Flip fixed** (RC1, reported by Outrageous-Chef-8029): on Onion, a game
    opened from the main menu came out squashed vertically (from the Game Switcher it was fine). The programs that
    DraStic starts inherit `LD_PRELOAD` and loaded libdsfast too; the SDL2 layer runs `fbset` at start to choose its
    screen layout, and `fbset` stopped at once (`undefined symbol: dlsym`), so the layer took the 640x480 layout on
    the 752x560 screen. From the Game Switcher (and always on RedOnion) `LD_PRELOAD` also held a library that
    covered the missing symbol, which hid the bug. libdsfast now takes itself out of `LD_PRELOAD` as soon as it is
    loaded in DraStic (other entries stay), so the programs DraStic starts run without it.

28. **Low-resolution 3D drawing redone too** (1.0): the drawing of 17 now covers both resolutions and every kind of
    polygon but a few (toon, highlight, shadows, without texture, one depth, and the games that use Z for the depth).
29. **Covered polygons left out** (1.0, idea by Régis): each piece of the 3D picture is drawn from the nearest
    polygon to the farthest, and what ends up wholly behind what is already drawn is not drawn at all (40% of the
    polygons of Spirit Tracks' opening). Ties are kept in DraStic's order, so the picture is the same; it is timed
    while the game runs and used only where it is faster.
30. **Geometry on the second core** (1.0): the commands that build the 3D scene are worked on by core 1 while the
    emulation goes on. `DSFAST_GEO=0` turns it off.
31. **3D on both screens with only one in sight** (1.0): the pictures of the hidden screen are not drawn.
32. **High-resolution lines put together once** (1.0) instead of four times, and the 2D over the 3D kept while it does not
    change.
33. **Frames no longer thrown away on the way to the screen** (1.0): the emulation waits for room when that is what is
    missing, pictures of 30-fps games stay two refreshes each, and a picture that did not change is not sent again.
34. **Automatic frameskip by the load** (1.0): a frame is left out only when the game would really fall behind (22 ms
    late, 60 ms while the load is light), so that the speed of the game stays even.
35. **Sound** (1.0): small blocks at a steady distance, stretched without changing the pitch when the game runs slow.
36. **Upright polygons** (1.0): the sprites and backgrounds of 2D games made of polygons (New Super Mario Bros, Mario & Luigi,
    Castlevania) have a drawing of their own, in one pass, with the same picture.
37. **Lines with blending switched on** (1.0): many games leave it on all the time though it changes nothing (LEGO Batman,
    Pokemon Black, Mario & Luigi, New Super Mario Bros); in high resolution those lines go the fast way too.
38. **Savestates faster and safer** (1.0): written over the older one instead of asking a full card for new space
    (stops of up to 44 s on a 97% full card), with the older one kept until the new one is whole; the automatic state
    is read ahead while DraStic starts. Opening a game up to its state 2.1 -> 1.6 s, closing 1.4 -> 0.7 s.
39. **Fog and full light** (1.0): fog is put on in one pass over each line instead of two, and lines without fog are only
    copied; polygons in full white light skip the colour multiplication, which would change nothing.
40. **See-through 3D and blending on the high-resolution lines** (1.0): lines with see-through 3D, or with a blending that does
    change the picture, take the fast way too (item 32). Emulation work per frame at 1600 MHz: Phoenix Wright 7.2 -> 5.7 ms,
    Splinter Cell 9.0 -> 7.8 ms. `DSFAST_L2T=0` and `DSFAST_L2F=0` turn them off.
41. **Parts of the 3D that did not change** (1.0): each strip of the high-resolution 3D whose polygons, textures and
    registers are the same as in an earlier picture is kept or copied instead of drawn. 3 in 1 (cards) 16.0 -> 8 ms per
    frame, Contra 4 8.5 -> 4.5 ms, Mario & Luigi 12.9 -> 11.4 ms; no difference in games where everything moves. Where nothing
    repeats it looks less and less often. `DSFAST_SAME=0` turns it off.

42. **Refresh of the panel measured in 30 and 20 fps games too** (1.0): it was only measured between pictures one refresh apart,
    which a steady 30-fps game or a fixed frameskip never has, so the game went at 60 Hz on a panel of 59.67 and a picture
    stayed 1 or 3 refreshes now and then. Changes of rhythm in 26 s with frameskip fixed at 1: Castlevania 344 -> 54, Ultimate
    Spider-Man 150 -> 42, Mario Kart DS 156 -> 43; Spirit Tracks with the automatic one 80 -> 41.

43. **Shadows in functions of their own** (1.1): they are many and tiny, and the general drawing spent more time getting ready
    for textures and lights they do not have than on their pixels. Same picture (`DSFAST_SHD=0` turns it off).
44. **Covered ends of the rows left out** (1.1): 28 already left out whole polygons and rows; now each row that is left is drawn only
    from where it can be seen to where it can (`DSFAST_CUT=0`).
45. **Outlines** (edge marking, 1.1): 32 pixels without one are answered with a single question, and painted without looking for it again.
46. **Upright polygons** (1.1): the depth is asked for 32 pixels ahead, and in full light the colour of the texture goes as it is
    (`DSFAST_WHITE=0`).
47. **Waits that sleep** (1.1): with the menu open DraStic kept a whole core busy, now it sleeps; and the wait for the next frame sleeps
    until the last tick before it instead of looking at the clock (`DSFAST_TICK=0`).
48. **The two DS Zeldas at an even rhythm** (1.1): Phantom Hourglass and Spirit Tracks made a 3D picture after 2, 2, 2, 2 and 3 frames,
    over and over. With the emulated ARM9 slower they make one every 2 frames, and each frame costs less. Only in these two
    games, and only while they go like that: scenes at 60 and late pictures get all of it (`onion/arm9.h`, `DSFAST_ARM9=0`).
49. **Small polygons** (1.1): those up to a few pixels wide have a function of their own, without the work of the wide ones (`DSFAST_TINY=0`).
50. **Memory asked for ahead** (1.1): the depth and the colour that is already there, a few pixels ahead, and the start of the row after the next.
51. **Edges of the polygons in one pass** (1.1): DraStic went over each edge five times, writing and reading back in between (`DSFAST_EDGES=0`).
    A million random polygons against DraStic's own functions: none different (`onion/bench/edges_test.c`).
52. **The refresh to spare stays** (1.1): in games of 30 pictures a second, once one came late there is a refresh to spare, so that the
    next ones do not show; it was lost again whenever only the 2D changed (a map, a text). GTA Chinatown Wars, 45 s: pictures whose time on
    the screen was not the game's 51 -> 7. They get to the screen 9 ms later there on average, 5 in Spirit Tracks (`DSFAST_HOLD=1`: as before).
53. **The 3D starts earlier** (1.1): the polygons of a picture are ready at line 192 of the DS and DraStic started on them at 215, with the second
    core idle in between: 2 to 10 ms of each frame. Now it starts at once, and at 215 it is checked that the game has not changed a
    texture or a register of the 3D meanwhile (then it is done again, as before). Same pictures, none later (`DSFAST_EARLY=0`; `3`: each one
    drawn both ways and compared).
54. **The rows of the polygons by hand** (1.1): in assembly (`onion/f3d_rows.S`), and put in the order in which the Cortex-A7 waits least by
    `tools/sched_a7.py`, from what each instruction was measured to take on the device. The rows take 30 to 40% less time, the
    pictures are the same (`DSFAST_HAND=0`: as before; `2`: each polygon drawn both ways and compared).
55. **Fog in one pass** (1.1): the weights and the colours together, and where there is none to be seen the pixels are only copied.
56. **Blended captures** (1.1): a picture mixed with the one before it (the opening of Pokemon White), 16 pixels at once (`DSFAST_CAP=0`).
57. **Closing from the system** (1.1.1): keymon presses MENU+L1 once (`sendkeys`) and waits up to 30 s. That press is now kept until DraStic
    closes: with the menu open, or with the shortcuts on SELECT, it was lost and DraStic stayed open.

43 to 46 were checked with tens of thousands of random drawings against the earlier functions (`onion/bench`), none different.

39 to 41 give the same picture as before: `DSFAST_L2X=2`, `DSFAST_K2D=2`, `DSFAST_HID=2` and `DSFAST_SAME=2` do both ways and count
the differences in `dsfast.log` (none in the 19 to 21 games checked, but for the known one-level difference in the captured
picture of Spirit Tracks' title).

The launcher (`launch.sh`) also:
- sets the CPU clock by model: 1800 MHz on the Mini Plus, 1600 MHz on the Mini v2/v3/v4 and Flip, and puts it back
  to Onion's default (1200 MHz) and the previous CPU governor on exit, so the menu and other apps don't keep running
  at the high clock (Beta 3.1); if Onion's `cpuclock` is not on the PATH yet, it is called by its full path
  (Beta 5.6), and the clock asked for is written in `dsfast.log`;
- reads the SD card 32 KB at a time and brings back one page per swap fault while DraStic runs (fewer stalls in
  big games such as GTA Chinatown Wars), restoring the system values on exit;
- on the first start, sets in `config/drastic.cfg`: DraStic's 3D thread on (`threaded_3d = 1`) and automatic
  frameskip with at most 1 frame skipped in a row (`frameskip_type = 2`, `frameskip_value = 1`): every frame is
  drawn in normal scenes, and the heaviest moments skip a frame instead of slowing down. This is done once; later
  changes in DraStic's menu are kept;
- keeps the screen layout per game (Beta 5.5, suggested by Successful-Engine-11): a game with its own DraStic settings
  (`config/<game>.cfg`, saved from DraStic's menu as game-specific settings) remembers the layout chosen in the
  menu in `config/<game>.layout`, so switching games no longer means changing it again. Games without their own
  settings keep using the general layout in `settings.json`, exactly as before.

The library acts only inside the `drastic` executable and only if it is the exact DraStic r2.5.0.4 build
(it checks the code at the patched addresses); otherwise it does nothing. Programs that DraStic starts do not load
it (RC1).

## Build

The drawing of the 3D is compiled with GCC 8.3 (the Miyoo Mini toolchain below; its code is faster there), the rest with
clang (no libc headers needed):

```
cd onion
A="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard"
arm-linux-gnueabihf-gcc $A -c -o rows0.o f3d_rows.S
python3 ../tools/sched_a7.py arm-linux-gnueabihf-objdump rows0.o rows.o          # the order for the Cortex-A7
arm-linux-gnueabihf-gcc $A -marm -ffreestanding -O3 -fno-strict-aliasing -fno-stack-protector -fPIC -c -o f3d.o f3d_draw.c
clang --target=armv7a-linux-gnueabihf $A -ffreestanding -O2 -fPIC -shared -nostdlib -fuse-ld=lld \
      -o libdsfast.so dsfast.c dsfast_neon.S rows.o f3d.o <toolchain>/arm-linux-gnueabihf/libc/lib/libdl.so.2
```

The SDL2 layer (`sdl2/`) is built with the Miyoo Mini GCC 8.3 toolchain
([shauninman v0.0.3](https://github.com/shauninman/miyoomini-toolchain-buildroot/releases/tag/v0.0.3)):
`make -C detour MOD=mmiyoo`, then in `sdl2/` `./autogen.sh`, `MOD=mmiyoo ./configure --host=arm-linux`
with the video, audio and input backends other than mmiyoo disabled, and `make`. libdsfast finds the layer's data
through the `mmiyoo_get_nds`, `mmiyoo_get_dis_mode` and `mmiyoo_get_down_scale` exports (with the stock v1.8 layer
it falls back to fixed offsets).

## MinUI (experimental)

`onion/minui/launch.sh` is the `NDS.pak` of MinUI for the Miyoo Mini, Mini Plus and Flip (`Emus/miyoomini/NDS.pak`, with DraStic's folder in
`drastic/`). DraStic itself is not in the pak: the file goes in `Bios/NDS`. With `DSFAST_MINUI=1` a click on MENU opens the menu, and the volume
is left to MinUI's keymon.

## Credits

- DraStic by Exophase.
- Miyoo port of DraStic (SDL2 and ALSA layer) by [steward-fu](https://github.com/steward-fu/nds). This repository is
  a fork of it; the original README (all devices, building the SDL2 layer) is in
  [README_steward-fu.md](README_steward-fu.md).
- Onion integration by Sichroteph and schmurtzm ([OnionUI/Onion](https://github.com/OnionUI/Onion)).
- libdsfast by Régis ([cacuracaptors](https://github.com/cacuracaptors)), with Claude.
- Long-session freeze fix (Beta 2) by Kmieciu4ever.
- Layout kept after a power cut and a stricter check of the DraStic build (1.0) by Amiga500, author of RedOnion.
- Reports and ideas by Successful-Engine-11 and Outrageous-Chef-8029.
- The font of the menu is [Nunito](https://github.com/googlefonts/nunito) (SIL Open Font License 1.1).
- CPU clock restored on exit (Beta 3.1) by [ksielick](https://github.com/ksielick).
- Sound fixes, NEON kernels, high-resolution thread priorities and work-stealing (Beta 5), and the zero-copy SDL2
  layer (Beta 5.1) by [ksielick](https://github.com/ksielick).

## License

GPL-3.0, like the rest of this repository.

## AI-Assisted

Claude Opus 5.5 was used to write most of the code and to speed up debugging and optimization. Even though I'm no software engineer, I have a background in the modding community, so I understand how basic rendering tricks work. I don't write complex code myself (that's why I use Claude) but I understand how its logic works and what's going on most of the time, so I can control what Claude is doing more tightly.
