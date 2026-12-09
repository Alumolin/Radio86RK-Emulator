# Change log

## 0.9.1 · Индикация алфавита и размер окна клавиатуры

- Строка состояния и виртуальная клавиатура показывают выбранный алфавит во время сканирования матрицы штатным «МОНИТОРом». В диагностике можно наблюдать отдельные импульсы PC3.
- Клавиши и области всплывающих подсказок следуют за размером окна. При отпускании границы виден готовый кадр.
- Добавлены проверки индикаторов на оригинальных ПЗУ 16 и 32 Кбайт и изменения ширины и высоты окна Win32 без ввода с клавиатуры.

## 0.9.0 · RK keyboard and input profiles

- Implemented a modeless keyboard using the 1986 front-panel layout, including the auxiliary key block and parallel space switches. Added current PC bindings, tooltips, optional afterglow, one-click modifier latches and an independent guarded reset control.
- Replaced VK-based dispatch with foreground hardware scan positions, including extended keys, keypad and left/right modifiers. Physical, mouse and profile inputs operate the same contacts sampled by the onboard 8255. The alphabet indicator reads the driven PC3 output.
- Added four layout modes, per-game profiles, conflict-aware remapping, alternative keys, chords and .rkp import/export. Added searchable and sortable key reference, Markdown export, a live pin/matrix inspector and passive reporting of the original Monitor's GETC result.
- Replayed original ROMs and games. The full portable suite passed 36 tests. The supplied Win32 desktop test was cross-compiled and awaits execution on Windows. [Results](docs/Testing.md)
- The previous tagged release `v0.8.0-media1` and snapshot format version 1 remain available. The new source bundle includes both release tags and the keyboard feature branch.

## 0.8.0 media setup fix

- The media installer now locates the emulator folder after PowerShell binds the parameters. Double-clicking the launcher uses the folder next to the executable even when started from a different working directory.
- Added an offline regression test for default and explicit destinations. A separate first run downloaded and verified the three firmware images and six games with PowerShell 7.4.19.

## 0.8.0

- Separate C++20 models for the 8080 CPU, bus and reset mapping, both 8255 PPIs, display DMA, CRT controller, matrix keyboard and cassette signal. Support both 16 and 32 KiB configurations.
- Run the original Monitor and six verified game images. Added Diversant, Piton and Stakan to the earlier Klad, Xonix and Tetris catalog. Archive sources and file hashes are recorded. The previous portable executable can provide its own ROMs and three games.
- Execute the original ROM cassette input and output routines. Mount a virtual tape, record a standard RK block or save the waveform as WAV.
- Show a complete raster in a persistent off-screen buffer and present the window with one pixel copy. Added four display choices, scanlines, glow, brightness, contrast and fullscreen.
- Added machine snapshots, memory export, stepping and step-over, CPU memory watches, separate debugger and two-pass assembler. Added an eight-byte Monitor example and chip-by-chip test tools.
- Four existing external 8080 diagnostics and 21 component/integration tests passed. Native Windows display and audio acceptance, and finer-grained DMA timing, remain open. Details are in the [test report](docs/Testing.md).
