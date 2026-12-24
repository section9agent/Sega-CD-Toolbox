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

## Music discs
Plays VGM and VGZ files made for the Genesis sound chips (YM2612 + SN76489). The FM and PSG parts play on the real chips. The drum channel plays through the Sega CD's own sample chip, which leaves the CPU free for visuals.

**Sound sets**: choose a few VGM files from another game and the app collects its instruments and drums. Each note in a song is then given the closest-behaving instrument from that game. Up and Down on the controller switch between sets while the song plays.

## Compiler
- **Genesis assembly** (asm68k style): moved from cartridge to word RAM, with interrupts and DMA adjusted. The log lists every line changed.
- **Sega CD assembly**: one main-CPU file and one sub-CPU file.
- **C**: needs SGDK's compiler or m68k-elf-gcc on your computer. Use the included `scd.h`.

Limits: programs must fit in 256 KB. Finished ROM files and projects using SGDK's own library cannot be converted.

## Folders
`core/` disc building, `ui/` the window, `engine-src/` the code that runs on the console (needs `gcc-m68k-linux-gnu`; `make install`), `native/` picture encoder and preview emulator (`build.sh`, needs `pip install ziglang`).

License: AGPL-3.0-or-later. See CREDITS.md.
