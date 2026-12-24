# Credits

Coded by Claude & Emmanuel Hoachlander

| Part | Author | License |
|---|---|---|
| ClownMDEmu core (disc preview, modified: see native/) | Clownacy | AGPL-3.0 |
| ClownAssembler (bundled `asm68k`) | Clownacy | AGPL-3.0, source: github.com/Clownacy/clownassembler |
| SGDK library, headers and converters (`sgdk/`, changed files in `sgdk/changed`) | Stephane Dallongeville and contributors | MIT, source: github.com/Stephane-D/SGDK |
| GCC 13.2 and GNU binutils for m68k (Windows version, as shipped with SGDK) | Free Software Foundation | GPL-3.0 with runtime exception, source: gcc.gnu.org and sourceware.org/binutils |
| Eclipse Temurin Java 21 runtime (Windows version) | Eclipse Adoptium, Oracle | GPL-2.0 with Classpath Exception, source: github.com/adoptium/jdk21u |
| Sjasm (Windows version) | Sjoerd Mastijn | see github.com/Konamiman/Sjasm |
| Megadev (boot blocks, disc layout reference) | Damian Rogers | MIT |
| font8x8 | Daniel Hepper | Public domain |
| Press Start 2P | CodeMan38 | OFL 1.1 |
| VT323 | Peter Hull | OFL 1.1 |
| FFmpeg via ffmpeg-static | FFmpeg team, Eugene Ware | GPL-3.0 |
| Electron, electron-builder, electron-updater | OpenJS Foundation and contributors | MIT |

The boot blocks contain the region check code that every Sega CD requires on a bootable disc. That code belongs to Sega.
Sega CD, Mega-CD and Genesis are trademarks of Sega. This project is not made or endorsed by Sega.

GNU Unifont (Japanese, Chinese and Korean text, `core/cjk.bin.gz` and `ui/fonts/unifont*.woff2`) is by Roman Czyborra, Paul Hardy and contributors, licensed GPL-2.0-or-later with the GNU font embedding exception. Discs you make may contain its letter shapes freely.

The 32X player, its movie format and the preview's 32X emulation (`native/mars.c`) were written for this app. PicoDrive was used during development to double-check them and is not included. SH-2 code uses GCC's runtime library (GPL-3.0 with runtime exception).
