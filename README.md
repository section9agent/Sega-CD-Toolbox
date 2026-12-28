# Sega CD Toolbox

Make four kinds of disc for a real Sega CD: video discs, chip-music discs, homebrew program discs, and Genesis games with MD+ or MSU-MD music on one self-contained disc.

## Get started

    npm install
    npm start

`npm run dist` builds an installer for the system you are on. Pushing to GitHub builds Windows, Linux and Mac and puts them in a draft release.

## Video discs
About 15 pictures a second at up to 256 x 160, with stereo sound. An 80-minute CD holds about 80 minutes. Widescreen video uses 15.9 kHz sound; 4:3 video uses 21.9 kHz and a sharper picture.

| Button | Does |
|---|---|
| Up / Down | Fast forward / rewind (hold) |
| Left / Right | Previous / next chapter, then video |
| A | Play, pause |
| B | Stop |
| C | Chapter menu |
| Start | Help, with Quit to title |

Chapter files it can import: ffmpeg metadata, OGM, Matroska XML, cue sheet, EDL, WebVTT/SRT, Audacity labels, or a plain list like `12:30 The chase`. Chapters already inside the video are picked up by themselves.

### Movies longer than one disc

Discs hold up to about 80 minutes. A longer project is split into a numbered set, near a chapter mark when there is one (change this on the Disc tab). At the end of a disc the player asks for the next one. Swap it and press A, and the movie carries on. Picking a chapter on another disc asks for that disc. If a wrong disc goes in, it says so and asks again.

The player reads the console's BIOS version. On a Model 1 (tray), which has no eject button, it opens the tray for you. On a Model 2 it asks you to open the lid.

## Music discs
Plays VGM and VGZ files made for the Genesis sound chips (YM2612 + SN76489). The FM and PSG parts play on the real chips. The drum channel plays through the Sega CD's own sample chip, which leaves the CPU free for visuals.

**Albums from folders and zips**: drop a folder or a .zip of VGM or VGZ songs on the window. It becomes an album with the folder's name, a picture in the folder becomes the cover, 32X songs are detected, and a sound set is made from the same songs. Folders inside folders become separate albums. Drop a picture on an album to change its cover.

**Covers from the web**: FIND COVER ON THE WEB searches game box scans (libretro thumbnails on GitHub), Wikipedia and Wikimedia Commons by album name. No account or key is needed. You can also drag a picture out of a web browser, paste a picture or link, or pick a file. The Shape menu chooses which part of a tall picture is kept.

**What music works** (on real hardware):

| Songs from | Plays? |
|---|---|
| Genesis / Mega Drive | Yes |
| 32X | Yes, on a + 32X disc |
| Master System, Game Gear, SG-1000 | Yes (Game Gear stereo becomes mono) |
| Sega CD games | Yes, sample chip parts included, in stereo |
| Master System FM add-on songs | Yes. The console has no YM2413, so that part is recorded onto the disc and played by the Sega CD sample chip (or by the 32X) |
| Neo Geo, and arcade boards with a YM2610/YM2610B | Yes. FM and most square waves play live on the Genesis chips, retuned for the different clock. The seven sample channels, plus notes the PSG can't reach, are mixed while the disc is made and played by the Sega CD sample chip (or by the 32X) |
| Other arcade boards, PC-88/98, NES, SNES, others | No, these are skipped |

**Sound sets**: choose a few VGM files from another game and the app collects its instruments and drums. Each note in a song is then given the closest-behaving instrument from that game. Up and Down on the controller switch between sets while the song plays.

## Cartridge to disc
MD+ and MSU-MD patches give a Genesis game a CD soundtrack, but need a flash cartridge plus a second disc. This section puts the game, the patch and the soundtrack on one disc. Give it the original ROM, the .bps or .ips patch, and the soundtrack (.cue with .bin or .wav, or a folder of numbered songs).

How it works:

1. The app plays the cartridge in an emulator that follows every address the program makes, carries and uses.
2. It rewrites those addresses, moves the instructions that do not fit in place, and adds a small runtime. The game then runs from the Sega CD's word RAM. Rarely used data waits in program RAM and is copied over when an instruction first needs it.
   Games bigger than the console's memory keep the rest on the CD in 16 KB pages. When a page is missing, the drive leaves the song, reads it, and goes back to the same place in the song.
3. Music commands go to a program on the Sega CD's own processor. Song 1 of the patch becomes disc track 2, and so on. A song with an intro takes two tracks, so only its second part repeats.
   The sound processor of a Genesis reads effects and recorded voices straight from the cartridge. For sound programs the app knows (`core/voices.js`), the effects data moves into memory and the voices play on the Sega CD's sample chip, at half their original sample rate.
4. The app plays the finished disc many times and reports whether it ever stopped. A notes file next to the disc lists what was changed.

| Game | Works? |
|---|---|
| Up to 256 KB | Yes, the whole game stays in memory |
| Up to about 700 KB | Depends on how much is busy at once. The app finds out |
| Turtles: The Hyperstone Heist (1 MB, MD+) | Yes. The app ships with what it learned about this game, so it only has to write and test the disc |
| Streets of Rage 2 (2 MB, MD+) | Yes, ships with what the app learned too. The cartridge's own songs are left out of memory, since the soundtrack replaces them |
| Other games of 1 MB and more | A long shot. The part that is busy at once has to fit in about 220 KB |
| Battery saves | Not moved to the disc yet |
| 32X cartridges | No |

A part of the game nobody has visited can still fail. PLAY THE CARTRIDGE lets you visit it while the app watches, and LEARN MORE lets the app play longer. What it learned is kept for the next disc. Use games you own.

Code: `core/cart.js` (rewriter), `core/cartproj.js`, `core/watch.js`, `native/watch.c` and `native/watch.h` (watcher), `engine-src/cartrt.S` (runtime), `engine-src/cartsub.c` (loader and music).

## Layouts

The theme tab has ready-made menu layouts for video and music discs: Classic, Mirror, meters on top, a full-width song list and more. On a music disc you can also drag the parts around on the CUSTOMIZE tab.

## What shows when a disc boots

1. **Welcome screen**: a few seconds of the film strip (video discs) or the boombox (music discs), blue for Sega CD and orange for 32X. A or START skips it. You can use the neon sunset, your own picture, or none.
2. **Title screen**: the disc's own title with PRESS START, and title music if you pick a VGM file. Music discs can skip it.
3. **The menu**, or the movie if there is only one.

For your own pictures, 320 x 224 fits exactly and 1280 x 896 shrinks cleanly. Keep words 16 dots (64 at the large size) away from the edges. On a title picture, leave the strip around line 184-208 calm for PRESS START.

## 32X discs

Click **+ 32X** at the top of the window to make discs for a Sega CD with a 32X attached. The app changes with it, and the previews run the real 32X program.

- **Movies** use 32,768 colors at up to 320x200, with their own 22 kHz stereo sound through the 32X. Chapters, help and stop screens appear over a tinted still of the movie.
- **Menus** are 74 scenes drawn live by both 32X processors at 320x224, the most the 32X can show (15 to 60 pictures a second depending on the scene): neon cities, sunsets over water, planets, chrome rings, 3D roads, tunnels, landscapes and more. All text is smooth, proportional lettering drawn by the 32X, with glass panels, a gliding highlight bar, fine level meters and a progress bar.
- **Layouts**: Spotlight, Lower Third and Side Deck are page designs only the 32X has.
- **Music** can mix Genesis and 32X game VGMs. The 32X's extra sound (PWM) plays on the 32X itself. Sound sets work as before, and there are 48 live visuals, five of them made from the album cover.
- Everything else works the same: chapters, Asian text, disc sets, PAL.

On a console without a 32X, the disc shows a message asking for one. Chapters and fast forward land on 2-second marks, so a chapter can start up to 2 seconds early. The Compiler section does not make 32X programs.

## Japanese, Chinese and Korean
Titles, videos, chapters, albums, songs, artists and sound sets can use Japanese, Simplified or Traditional Chinese, and Korean, mixed freely. The disc switches to taller 16-pixel text by itself when a name needs it, so lists show about half as many rows. One disc can hold 976 different characters. Fixed labels such as PRESS START and OPTIONS stay in English.

Chapter files saved as Shift-JIS, EUC-JP, GBK, Big5 or EUC-KR are detected when imported, and can be set by hand if the guess is wrong.

## Compiler
- **Genesis assembly** (asm68k style): moved from cartridge to word RAM, with interrupts and DMA adjusted. The log lists every line changed.
- **Sega CD assembly**: one main-CPU file and one sub-CPU file.
- **SGDK** (`genesis.h`): open the project folder. Pictures, sprites, maps, sounds and XGM music in `.res` files are converted for you.
- **Plain C**: use the included `scd.h`.

The Windows version has SGDK, its C compiler and the Java runtime its converter needs built in. On Linux and Mac, install `m68k-elf-gcc` and Java 11 or newer; projects with `.s80` or `.asm` files, or XGM music, only build on Windows.

Limits: programs must fit in 256 KB. Finished ROM files cannot be converted. SGDK games that save to cartridge memory run, but cannot save.

`sgdk/changed` holds the SGDK files that were altered so its library runs from disc.

## Folders
`core/` disc building, `ui/` the window, `engine-src/` the code that runs on the console (needs `gcc-m68k-linux-gnu`; `make install`), `native/` font packer (`mkfont.py`), picture encoder and preview emulator (`build.sh`, needs `pip install ziglang`).

License: AGPL-3.0-or-later. See CREDITS.md.
