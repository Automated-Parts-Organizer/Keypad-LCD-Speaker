# Keypad LCD Speaker

Firmware for the user interface of an automated parts organizer. An Infineon XMC4700 Relax Kit reads a 4×4 keypad, drives a 16×2 character LCD, exchanges single-byte status messages with another controller over UART, and plays WAV prompts from a microSD card through the DAC.

## Project layout

The ModusToolbox application is in [`Keypad-LCD-Speaker/`](Keypad-LCD-Speaker/). The main files are:

| File | Purpose |
| --- | --- |
| `main.c` | Initializes the board, keypad, LCD, audio, and UART; starts the stage loop. |
| `KeypadToLCD.c` | Keypad scanning, LCD driver, and bin selection flow. |
| `uart_com.c` | UART link to the other controller. |
| `sound.c`, `audio.c`, `sd_spi.c` | FatFs file access, WAV playback, DAC output, and software SPI for the SD card. |

`main_deng.c` is an alternate source file excluded from the ModusToolbox build by `.cyignore`. The application folder also contains the board support files, [`PINOUT_NOTES.md`](Keypad-LCD-Speaker/PINOUT_NOTES.md), and the [original Infineon template README](Keypad-LCD-Speaker/INFINEON_TEMPLATE_README.md).

## Hardware

The application targets `APP_KIT_XMC47_RELAX_V1` with an external 8-bit parallel LCD, 4×4 matrix keypad, microSD breakout, and speaker amplifier. The pin assignments in the source are:

| Device | XMC4700 pins |
| --- | --- |
| LCD data `D0`–`D7` | `P0.0`–`P0.7` |
| LCD enable `E`, register select `RS` | `P3.1`, `P3.2` |
| Keypad rows | `P3.3`, `P0.8`, `P6.0`, `P6.2` |
| Keypad columns | `P6.4`, `P6.6`, `P5.0`, `P5.2` |
| SD card `CS`, `CLK`, `MOSI`, `MISO` | `P3.0`, `P3.4`, `P0.11`, `P0.9` |
| DAC output to amplifier | `P14.8` (`DAC0`) |
| UART `TX`, `RX` | `P2.14`, `P2.15` |

The SD driver defaults to the external breakout. To use the Relax Kit's onboard microSD slot, change `SD_USE_ONBOARD_SLOT` in `sd_spi.c` to `1`; that option uses a different pin map. UART is initialized at 115200 baud. Connect a common ground between controllers and check voltage compatibility before wiring them together.

## Build and run

1. Install Infineon ModusToolbox 3.x and the GNU Arm toolchain. A board programmer/debugger is needed to flash the XMC4700.
2. From the application directory, fetch the ModusToolbox dependencies and build:

   ```sh
   cd Keypad-LCD-Speaker
   make getlibs
   make build
   ```

3. Program the connected board using ModusToolbox (`make program`) or its IDE.
4. Put the audio files listed below in the root of a FAT-formatted microSD card and insert it before starting the board. The current FatFs configuration does not support exFAT or long filenames.

The audio files are **not included** in this repository. The firmware looks for `TEST.WAV` at startup, plus `STAGE1.WAV` through `STAGE5.WAV` and `BUZZ.WAV` during the interface flow. WAV files must be uncompressed PCM, mono, 8- or 16-bit, with a sample rate from 4 to 48 kHz. Playback buffers at most 32,000 samples per file, so longer clips are cut off.

## Current interaction

1. Select a bin with keypad `1`–`6`.
2. On the confirmation screen, use `7` and `9` to move the cursor to `n` or `y`, then press `A`. Choosing `n` returns to bin selection.
3. Choosing `y` sends the bin digit over UART and waits for `F`. The LCD shows **Fetching** until the other controller sends `D`.
4. A received UART character at the bin selection screen opens the return screen. Pressing `A` sends `A`, waits for `S`, then shows **Returning** until `R` is received.

The inventory/load-cell display described in the source comments is still a placeholder. UART waits currently have no timeout, so the interface can remain on a stage if the other controller does not respond.
