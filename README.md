# Sega CD Toolbox

Make three kinds of disc for a real Sega CD: video discs, chip-music discs and homebrew program discs.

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

**Albums from folders**: drop a folder of VGM or VGZ songs on the window. It becomes an album with the folder's name, a picture in the folder becomes the cover, 32X songs are detected, and a sound set is made from the same songs. Folders inside folders become separate albums. Drop a picture on an album to change its cover.

**What music works** (on real hardware):

| Songs from | Plays? |
|---|---|
| Genesis / Mega Drive | Yes |
| 32X | Yes, on a + 32X disc |
| Master System, Game Gear, SG-1000 | Yes (Game Gear stereo becomes mono) |
| Master System FM add-on songs | Partly, the YM2413 parts are silent |
| Sega CD games | Partly, the sample chip parts are silent |
| Neo Geo, arcade, PC-88/98, NES, SNES, others | No, these are skipped |

**Sound sets**: choose a few VGM files from another game and the app collects its instruments and drums. Each note in a song is then given the closest-behaving instrument from that game. Up and Down on the controller switch between sets while the song plays.

## 32X discs

Click **+ 32X** at the top of the window to make discs for a Sega CD with a 32X attached. The app changes with it, and the previews run the real 32X program.

- **Movies** use 32,768 colors at up to 320x200, with their own 22 kHz stereo sound through the 32X.
- **Menus** are 50 scenes drawn live by the 32X: 3D roads, tunnels, landscapes, solid shapes and more, behind darkened text panels.
- **Music** can mix Genesis and 32X game VGMs. The 32X's extra sound (PWM) plays on the 32X itself. Sound sets work as before, and there are 24 live visuals, two of them made from the album cover.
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
