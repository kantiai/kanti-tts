# Kanti Tiny on an ESP32-C3

Send a sentence over USB. The chip makes the speech and sends it back, or plays it through a small speaker.

You need an ESP32-C3 board with 4 MB of flash and a USB cable that carries data. No extra memory chip.

What it can do, what it needs and what was measured: [docs/ESP32-C3.md](../../docs/ESP32-C3.md).

## Build

Install ESP-IDF, the maker's own tools. This program was built with v6.1.1:

```sh
git clone -b v6.1.1 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32c3
. ./export.sh
```

Then, in this folder:

```sh
idf.py build
```

Keep the whole project together. The program uses the word rules in [`engine/`](../../engine).

## Put it on the board

Plug the board in. This replaces the program that is on it.

```sh
idf.py flash
```

`idf.py` finds the port by itself. To choose one, use `idf.py -p PORT flash`. If the board is not found, hold BOOT, tap RESET, let go of BOOT and try again.

To write the finished build without `idf.py`, use Espressif's esptool, version 5 (`python3 -m pip install esptool`):

```sh
cd build
python3 -m esptool --chip esp32c3 write-flash @flash_args
```

## Hear it on your computer

```sh
python3 listen.py "Your coffee is ready."
```

This writes `kanti.wav` and plays it. It needs Python 3.9 or newer and `pyserial`, which comes with `esptool` and ESP-IDF (outside an ESP-IDF shell, install with `python3 -m pip install pyserial`). Add `--port PORT` if you have more than one board plugged in.

The chip needs about 6 seconds of work for each second of speech, measured by us on a real board.

## Hear it through a speaker

**This wiring has not been tried on hardware yet.** We checked the build in an emulator, which has no sound output. Our speaker test on a real board used another program and an LM386 amplifier.

You need an I2S amplifier board with a MAX98357A and a speaker of 4 or 8 ohms. Unplug the USB cable while you connect them:

```text
  ESP32-C3 board            MAX98357A board
  5V      ----------------  VIN
  GND     ----------------  GND
  GPIO 4  ----------------  BCLK
  GPIO 5  ----------------  LRC
  GPIO 6  ----------------  DIN
                            +  --------  speaker
                            -  --------  speaker
```

- Join power to power and ground to ground.
- GPIO 4, 5 and 6 carry the clock, the left-right signal and the sound.
- The speaker goes only to the two outputs of the amplifier. Do not connect either speaker wire to ground.
- Leave SD and GAIN open.

Switch the speaker on, then build and flash again:

```sh
idf.py menuconfig      # Kanti, then "Play through a speaker"
idf.py build flash
```

The board says "Hello, I am Kanti." each time it starts. After that it plays every sentence you send with `listen.py`. You can change the three pins in the same menu.

**Why you wait:** the chip works slower than it speaks, so it finishes the sentence before it plays it. The finished sentence waits in flash.

## Check it

These tests compare every sample with the desktop build. Run them in [`test/`](test).

| Command | What runs | What you need |
|---|---|---|
| `make` | the C3 voice on your computer, 50 sentences | a C compiler |
| `make checks` | the same with array and arithmetic checks, and the number format | Clang |
| `make chip` | the C3's own machine code on an emulated processor, 50 sentences | ESP-IDF, QEMU |
| `make emulator N=50` | the whole program on an emulated ESP32-C3, after `idf.py build` | ESP-IDF, QEMU |
| `python3 ../listen.py --test 50` | a real board, about 13 minutes | the board |

QEMU is Espressif's version. Get it with `python $IDF_PATH/tools/idf_tools.py install qemu-riscv32` and run `. ./export.sh` in the ESP-IDF folder again.

## What is in here

| Folder or file | |
|---|---|
| `voice/` | the voice for a chip without floating point hardware, with its tables |
| `main/` | the program: text in, sound out |
| `listen.py` | the computer's side |
| `test/` | the tests above |

To use the voice in your own program, add the four sources named in [`main/CMakeLists.txt`](main/CMakeLists.txt) with their options, give `kt_say()` a sink, and write a `kt_tick()` that lets other tasks run. `kt_speed(1.25f)` before `kt_say()` makes it speak 1.25 times as fast; the shorter speech is also made sooner.

Licences: [LICENCES.md](LICENCES.md).
