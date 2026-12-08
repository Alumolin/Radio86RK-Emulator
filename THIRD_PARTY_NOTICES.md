# Historical media, technical references and runtime notices

## Original programs and firmware

The MIT license in this project covers its emulator code and original utilities. The Monitor, character-generator ROM, games and historical diagnostics are separate works. Preserve their original authorship and applicable terms when reusing them. The release distributes the emulator, a small original assembly example and a manifest with archive URLs. Users import their own media or run the optional, user-initiated retrieval script. The game illustration in the guides is a frame from the running original program.

| Material | Source |
|---|---|
| 32 KiB Monitor, original binary and annotated assembly | [begoon/rk86-monitor](https://github.com/begoon/rk86-monitor), [Monitor documentation](https://rk86.ru/monitor/) |
| 16 KiB Monitor, Xonix, Piton, Stakan, Diversant and recorded reference screens | [rk86-js archive](https://github.com/begoon/rk86-js) |
| Character generator, Tetris variant, schematics and scanned 1986 articles from Radio magazine | [Sergey Kiselev's Radio-86RK project](https://github.com/skiselev/radio-86rk) |
| Klad 1.4, Э. И. Пуйсис-Пуйше, Riga, 1987 | [Restored tape and annotated listing](https://github.com/begoon/klad) |
| Diversant, Юрий Михайловский, Kharkiv, 1989. The startup screen includes the city and year. | [RK software catalog](https://rk86.ru/catalog/), [historical identification](https://ru.wikipedia.org/wiki/Диверсант_(игра)) |
| 8080PRE, TST8080, CPUTEST and 8080EXM for a CP/M test environment | [Altair Clone CPU diagnostics](https://altairclone.com/downloads/cpu_tests/), [binary archive](https://github.com/superzazu/8080/tree/master/cpu_tests) |

The manifest records the commit and SHA-256 of each optional external file. A repository license for annotations or host code does not establish a redistribution grant for every historical binary it contains. The supplied character-generator file is 2048 bytes. Its active 1024-byte portion is also accepted from the previous release.

## Technical references

- The original article series, text and circuit drawings. [Radio magazine, 1986 scans](https://github.com/skiselev/radio-86rk/tree/master/Documentation/Radio_Magazine-Radio-86RK)
- Intel 8080 programming and system manuals, and Intel component data books for 8255, 8257 and 8275. [Intel manuals at Bitsavers](https://bitsavers.org/components/intel/), [Intel 8080 documentation](https://bitsavers.org/components/intel/MCS80/)
- Independent references for the RK wiring, display, timing, keyboard and programs. [MAME Radio-86RK driver](https://github.com/mamedev/mame/blob/master/src/mame/ussr/radio86.cpp), [Emu80](https://emu80.org/), [Emu80 source and archived software](https://github.com/vpyk/emu80v4), [RK catalog](https://rk86.ru/catalog/)
- A title from a related machine referenced in the compatibility notes. [Apogey TGAMES archive](https://github.com/vpyk/emu80v4/tree/master/dist/apogey/sdcard/TGAMES)

- Keyboard circuit and board layout, figures 4 and 5. [Radio 6/1986, keyboard article](https://emuverse.ru/wiki/Радио-86РК/Радио_04-07-86/Клавиатура)
- Historical input modes. [Alexander Demin, emulator documentation](https://demin.ws/projects/radio86/emulator/dos/dox.html)
- Independent RK contact allocation. [Emu80 keyboard matrix at the revision consulted](https://github.com/vpyk/emu80v4/blob/cfe7cfbe65717c6f8949c1d955ef3b7ba1e9aefa/src/RkKeyboard.h)

## Windows build

The downloadable PE binaries were compiled with MinGW-w64 and GCC, including the statically linked C++ runtime. The package notices below include the GCC Runtime Library Exception and component-specific copyright notices. The Visual Studio build uses the toolchain installed on the builder's computer.

[GCC runtime notices](docs/licenses/GCC-runtime.txt) · [GPL version 3](docs/licenses/GPL-3.txt) · [MinGW-w64 notices](docs/licenses/mingw-w64.txt)
