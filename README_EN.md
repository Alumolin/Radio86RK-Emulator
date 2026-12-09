# Radio86RK Emulator 0.9.1

A portable C++20 hardware emulator of the Soviet Radio-86RK computer for Windows 11 x64. Its 8080-compatible CPU executes the original monitor ROM and game binaries. The CPU, address decoder, 8255, 8257, 8275, keyboard and cassette signal are independent of Win32.

[Русский](README.md) · [Руководство пользователя](README_RU.md) · [Architecture](docs/Architecture.md) · [Build, verification and limitations](docs/Testing.md) · [Milestones](docs/Roadmap.md)

## Emulator recordings

The GIFs use the same 32 KB machine, character ROM and video renderer as the Windows application.

- [Monitor memory commands](docs/previews/monitor-memory.gif) — fill four bytes with `2A` and display them using `D`.
- [Entering a machine-code program](docs/previews/monitor-program.gif) — type the eight bytes of `PRINT-A` with `M`, check them with `D` and execute them with `G1000`.
- [Klad gameplay](docs/previews/klad-gameplay.gif) — start the original game, cross the lower platform and climb two ladders.

## Upgrading from 0.9.0 or 0.8.0

Close the previous instance and put the versioned 0.9.1 EXE beside it. Both releases can use the prepared `rom` and `games` folders. To keep separate settings, extract the new ZIP into its own folder and copy those folders and any existing `settings.ini` and `keyboard.profiles` across. Explicit 0.8 key assignments are migrated into a separate keyboard profile.

## Run on Windows

1. Extract the portable ZIP to a new writable directory. Keep your previous release in its own directory.
2. Double-click `Prepare-Media.cmd` as a user with write access to the extracted directory to obtain verified monitor ROMs, the character generator and six original games from their archives. File sizes, pinned URLs and SHA-256 hashes are in [the media manifest](scripts/media.json).
3. Start `Radio86RK.exe`. The 32 KiB Monitor boots to its `-->` prompt. The interface starts in Russian. **Настройки → Language: English** switches the menus to English. Choose **Games → Diversant** to play the Kharkiv game from 1989.

The executable operates offline. For an offline first start choose **Файл → Импорт ПЗУ или прежнего EXE…** and select `Radio86RK.exe` from the previous 32 KiB release. This imports its monitor, font, Klad, Xonix and Tetris. You can also select individual monitor and character ROMs or copy already prepared `rom` and `games` directories beside the executable.

![Diversant running on the emulated Radio-86RK](docs/diversant.png)

## Using the computer

- **Monitor.** Select the **QWERTY / ЙЦУКЕН** or **Phonetic** layout and check that the RK indicator reads LAT. Enter `M1000`, press Enter, then enter `0E 41 CD 09 F8 C3 6C F8` one byte at a time, pressing Enter after each. Press the period key at address `1008`. `D1000,1007` displays the bytes. `G1000` prints A and returns to the prompt on the 32 KiB machine. This example also ships as `examples/PRINT-A.asm` and `examples/PRINT-A.RK`.
- **Games.** The catalog supports Klad, Xonix, Stakan, Piton, Diversant and Tetris. Place extra `.rk`, `.rkr` or compatible `.gam` files in `games` and select **Games → Rescan local folder**. F9 loads an image into a freshly booted machine and types the Monitor's G command. Save the active state first if you want to return to it.
- **Keyboard.** Scroll Lock opens the floating RK keyboard. Use the **Keyboard** menu for bindings, tooltips, profiles, reference search, Markdown export and live 8255 diagnostics. The original-position profile maps physical E to Russian У / Latin U. Phonetic uses physical U. Choose QWERTY / ЙЦУКЕН for typing commands. The RK alphabet is selected with Caps Lock. The mouse and physical keyboard can hold the same switch independently. The supplied Klad profile maps WASD and the arrows to the game's cursor controls. [Keyboard manual and factory key tables in Russian](docs/Keyboard-RU.md)
- **Execution shortcuts.** Pause toggles execution, F7 steps, F8 steps over a call, F10 opens the debugger, F11 toggles fullscreen and F12 resets the RK.
- **Display.** Choose green, amber, monochrome or digital output. Scanlines, glow (20% by default), brightness, contrast and scale are adjustable. The window paints a completed CRT frame in one copy. Original cursor and character blink are preserved.
- **Files.** For a raw `.bin` or `.rom` use **File → Load raw binary** and specify the load address and optionally the entry point. Save a RAM range as binary or save and restore the whole machine as `.rks`.
- **Cassette.** Mount an RK or PCM WAV, type `I` in the Monitor, press Enter, then F6 to play. To record the sample, select **New recording**, enter `O1000,1007`, then save as WAV or RK when the prompt returns.
- **Debugger and assembler.** Inspect registers, flags, stack, RAM and device state, set execution breakpoints or CPU memory watches, and single-step code. The two-pass assembler accepts Intel mnemonics, labels, `ORG`, `DB`, `DW` and `END`. **Load to RAM** selects the entry address and pauses execution. Save UTF-8 source, raw bytes or an RK block.

## Building and testing

The source archive contains the CMake project, full emulator code and tests. Install the Visual Studio 2022 C++ desktop workload, Windows SDK and CMake 3.21 or later. Run `scripts\Build-x64.cmd` from the extracted source directory. The resulting application is `build\Release\Radio86RK.exe`. Place the `rom` and `games` directories alongside it or run `Prepare-Media.cmd -Destination "%CD%\build\Release"` in cmd.exe. Run `Test-Chips.cmd` in the **portable** release for 11 independent tests without a compiler or ROMs.

The suite covers direct guest keyboard polling, the two original Monitor ROMs, Klad movement, Diversant difficulty selection and Xonix’s start prompt. The Windows desktop tests exercise Caps Lock and compare the drawn alphabet indicators at two points in the ROM scan. They also resize the keyboard window and check the visible keys and tooltip positions without pressing a key. Run them from the portable ZIP with `Test-Keyboard.cmd`. [Test report](docs/Testing.md) · [Change log](CHANGELOG.md) · [Technical references](THIRD_PARTY_NOTICES.md)
