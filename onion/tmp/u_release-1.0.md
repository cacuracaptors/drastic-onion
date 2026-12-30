**The first full release: high-resolution 3D at full speed in most games, no more crackling sound, one menu for everything, and updates over Wi-Fi.**

**About the menu:** DraStic's two menus (MENU+SELECT and MENU+START) are now one, with a new look and six pages (Game, Screen, 3D, Speed, Controls, System). **Nothing was taken away**: every option that was in the two menus is still there, only reorganised, each with a line that explains it. **Both shortcuts open it**, MENU+SELECT and MENU+START, so use the one you are used to.

## Compared with the standard DraStic

Speed of the game and new pictures per second (one sent twice counts once), on a Mini Plus: the DraStic that comes with RedOnion against 1.0, same scenes, same clock, each with the options it comes with.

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

The standard launcher runs at 1500 MHz, so as it comes it should be a little below these figures.

## Gains since RC1

Emulation time per frame and speed of the game, measured on a Mini Plus at **1600 MHz** (the clock of the Mini v2/v3/v4 and Flip) with frameskip **off**, same scenes. A frame has to take less than 16.7 ms on average for full speed.

| High-resolution 3D | RC1 | 1.0 |
|---|---|---|
| Zelda: Spirit Tracks (opening) | 25.8 ms, 64% | **13.8 ms, 97%** |
| Castlevania: Dawn of Sorrow | 23.8 ms, 70% | **15.5 ms, 99%** |
| Pokemon Black | 21.3 ms, 77% | **12.7 ms, 98%** |
| New Super Mario Bros | 20.4 ms, 79% | **15.5 ms, 100%** |
| LEGO Batman 2 | 18.1 ms, 92% | **10.9 ms, 100%** |
| GTA: Chinatown Wars | 16.1 ms, 98% | **10.8 ms, 100%** |
| Mario Kart DS | 15.7 ms, 99% | **12.3 ms, 100%** |
| Mario & Luigi: Bowser's Inside Story | 14.9 ms, 100% | **12.5 ms, 100%** |
| Super Mario 64 DS | 12.0 ms, 100% | **5.6 ms, 100%** |

In low resolution: Spirit Tracks 14.5 -> 12.7 ms, GTA 11.2 -> 9.6 ms, Mario Kart DS 9.1 -> 8.9 ms.

## What is new

**Speed**
- High-resolution 3D: almost every kind of polygon now uses the fast drawing (toon, highlights, shadows, no texture, and the games that use the other depth of the DS, like Castlevania: Dawn of Sorrow).
- Low-resolution 3D has the fast drawing too.
- Games at 30 and 20 fps (GTA Chinatown Wars, Animal Crossing) no longer stop to wait for the 3D: Animal Crossing takes 20% less time per frame, with no delay added.
- Polygons that end up behind others are not drawn.
- 2D games made of polygons (New Super Mario Bros, Mario & Luigi, Castlevania) have a drawing of their own.
- Games that leave colour blending on all the time (LEGO Batman, Pokemon Black, Mario & Luigi, New Super Mario Bros) no longer pay for it when it changes nothing.
- The 3D scene is built on the second core while the game goes on.
- Games with 3D on both screens: with only one screen in sight, the pictures of the hidden one are not drawn.
- The lines of the high-resolution picture are put together once instead of four times, and the 2D that did not change is kept.
- See-through 3D and blending in high resolution use the fast drawing too: the emulation works 21% less per frame in Phoenix Wright and 14% less in Splinter Cell.
- The parts of the 3D picture that did not change are not drawn again: 3 in 1 takes half the time per frame, Contra 4 almost half, Mario & Luigi 12% less.
- Faster fog (TrackMania DS).
- Faster lighting, textures, sound mixing and divisions.

**Smoothness**
- Frames are no longer thrown away on their way to the screen; games that run at 30 fps keep each picture for two refreshes.
- Games at 30 fps, and any game with the frameskip fixed at 1, follow the exact refresh of the screen: about 3 times fewer changes of rhythm (Castlevania 6 times).
- Automatic frameskip leaves a frame out only when the game would really fall behind. The speed of the game stays even.

**Sound**
- No crackling: small blocks at a steady distance, and the pitch does not change when the game slows down.

**Menu**
- One menu, two shortcuts, drawn at once and with no press lost.
- **Check for updates** (System page, only on the devices with Wi-Fi: Mini Plus and Flip): from now on a new version can be installed from the menu, without a computer and without waiting for a system update. It shows what is new first, and nothing is installed before you say so. Once each time the console is turned on, opening the menu also looks for one by itself, and only tells you.
- **Save by itself** (System page, off unless you turn it on): every 5, 10, 15 or 30 minutes of play the automatic state is written again, so if the battery ends little is lost. There may be a small hitch while it saves.
- **Stylus** (Controls page): new **acceleration** option and **slow speed** (while R is held, 5 to 90% of the normal one, with no acceleration), and the speed is now a real top speed, the same in every game. It used to go faster and faster while the D-pad was held, up to about twice as fast in a heavy game as in a light one. A short press moves one pixel, to aim. The values it comes with feel like RC1.
- **Cheats** (Game page) now also work with **translated or changed ROMs**: DraStic only knew the untouched ones. The codes of the same game and region are listed, all turned off, and the menu says so. A code also takes effect at once; many needed the game to be started again. Your own go in `Emu/NDS/cheats`, in a text file with the name of the ROM and `.cht` (see the README for the format), and now they show in the menu.
- **Second screen in high resolution** (3D page, off unless you turn it on): the other screen in a corner, see-through, over the high-resolution one. It takes 1 to 4 ms per frame: for the lighter games. **Small screen size** (Screen page): 170x128 to 256x192, also for the "Small on big" layout.
- **Overlay**: drawn once per frame instead of twice, less than half the cost in low resolution.
- **All options as they came** (System page): puts every option and the buttons back, after asking twice. Saves, the menu language and the DS user stay.
- **Shortcuts** (Game page): a list of everything the buttons do during the game, also with the stylus.
- New languages: Portuguese (Brazil) and French; Spanish, Italian and German rewritten for the new menu.
- The "640 x 480" text in the corner when a game opens is gone (asked for by Successful-Engine-11).
- "Last exit" shows the automatic state, and pictures of the saved states show both screens.

**Saved states**
- Written over the older one instead of asking a full card for new space (it stopped for up to 44 s on a card 97% full). The older one is kept until the new one is whole.
- A game opens straight to where you left it in 1.6 s (was 2.1) and closes in 0.7 s (was 1.4).

## Fixed
- The CPU clock chosen in the menu was not always the one kept for the next time.
- The 3D thread and the frameskip are set again after a system update that puts the old settings back.
- Crash when closing a game while the card was being read, and when the system asked DraStic to close: the automatic state was lost.
- Wrong pictures for a moment in games with 3D on both screens when a frame was left out.
- A black screen when opening a game that stopped the whole console, so that not even the power off worked. The memory for the picture was full and DraStic went on without it. The standard DraStic can fill it: when the system asks it to close, it sometimes dies without giving its part back (5 of 36 times here; 1.0, none of 36). 1.0 now waits for room, and goes back to the menu if there is none.
- A black screen with the game still running, when the screen stopped answering: DraStic now goes on and closes normally (reported by Amiga500).
- A moment of black screen when leaving the game with MENU: the last picture stays (reported by Amiga500).
- A wrong picture for a frame when a game loads textures while the 3D is drawn (GTA Chinatown Wars; the original DraStic does it too).
- The general screen layout came back wrong after a power cut during a game (Amiga500).

## Known issue
- Very rarely (once in 144 starts here, cause not found yet) a game may open to a black screen and not close. Restart the console and open the game again. If it happens to you, please open an issue with the name of the game and what you did before.

### Install / update
Extract `DraStic-dsfast-Onion-1.0.zip` to the root of the SD card and replace the files when asked (`Emu/NDS/launch.sh`, `libdsfast.so`, `libSDL2-2.0.so.0`, `libasound.so.2`, `dsfast_update.sh` and `cacert.pem` in `Emu/NDS/libs`, and the menu texts in `Emu/NDS/resources/lang`). Saves, states and settings are kept (checked by updating from RC1). After updating OnionOS or RedOnion, extract it again.

Tested on a Miyoo Mini Plus. **Mini v4 and Flip (752x560): please report how it looks**, I do not have one.

Bug reports are welcome in the Issues tab. Please attach `Emu/NDS/dsfast.log` to performance reports.

Thanks to ksielick, Amiga500, Successful-Engine-11, Outrageous-Chef-8029 and Kmieciu4ever.
