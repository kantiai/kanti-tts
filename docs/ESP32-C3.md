# Kanti Tiny on an ESP32-C3

The same voice as on a desktop, on a chip with one core, no floating point hardware and no extra memory chip. You send a line of English text. The chip makes 24 kHz speech and sends it to your computer, or plays it through an I2S amplifier.

It is slower than speech: about 6 seconds of work for each second of sound. It suits short lines that can wait, not conversation.

**[Build it, flash it and hear it](../firmware/esp32-c3/README.md)**

## Measured on a real board

By us, 28 December 2026: ESP32-C3 revision 0.4, 160 MHz, 4 MB of flash, over the chip's own USB port. Three runs of each sentence:

| Sentence | Sound | Time to make it |
|---|---:|---:|
| Hello, I am Kanti. | 1.65 s | 9.96 s |
| Your timer is done. | 1.49 s | 8.92 s |
| Have a nice day. | 1.31 s | 7.84 s |

- **Same sound:** all 9 runs gave the same samples as the desktop build.
- **Speed:** 6.0 seconds of work for each second of sound.
- **Memory:** 293,580 bytes of RAM (287 KB) at most in use, out of 384 KB.

That board ran our test program, built with ESP-IDF v5.5.2. It has the same voice code and weights as [`firmware/esp32-c3/`](../firmware/esp32-c3). The program around the voice is new: it takes any text and can play through a speaker. The new program has run only in the emulator.

**Through a real speaker:** on 29 December a second test program said all three sentences on the same board, with an LM386 amplifier and a small speaker. The samples it kept were the same as the desktop build. It worked for 27.3 seconds, then played 6.6 seconds of sound. The public program uses an I2S amplifier instead.

[![Play the film with sound: Kanti Tiny on an ESP32-C3](../assets/film.jpg)](https://kantiai.com/#board)

The waiting is cut from the film.

## Checked without a board

| What ran | Result |
|---|---|
| The C3 voice on a Mac | 50 of 50 sentences, every sample the same |
| Its machine code on an emulated RISC-V processor | 50 of 50, every sample the same |
| The whole program on an emulated ESP32-C3, over its serial port | 50 of 50, every sample the same |
| The speaker build on the same emulator | 3 of 3 sentences made, kept in flash and read back without a change |

Built with ESP-IDF v6.1.1. The emulator is Espressif's QEMU. It has no sound output and no USB port of the chip itself. **The I2S amplifier has not been tried on hardware yet.** The emulator is not a guide to speed: it does not count the time a real chip waits for its flash.

You can run all of these: [tests](../firmware/esp32-c3/README.md#check-it).

## Memory

| | Bytes | Where it comes from |
|---|---:|---|
| RAM, test program | 293,580 | measured on the board |
| RAM, this program, sound to the computer | 279,324 | emulator |
| RAM, this program with the speaker | 286,012 | emulator |
| Flash, this program | 683,344 | size of the build with version 1.0.0 of the voice. Version 1.0.1 added 350 bytes; version 1.0.3 with `-DKT_CHIP` takes 778 bytes more flash than 1.0.1, for the speed control and the reading rules, and 153 bytes less static RAM |

The C3 has 400 KB of RAM, and 16 KB of it serve as flash cache. Wi-Fi and Bluetooth are off here and would need RAM of their own. We have not tried them together with the voice.

The voice fits because its tables stay in flash, already unpacked. On an ESP32-S3 with PSRAM the standard engine unpacks them into memory.

## Limits

- **126 sounds in one piece**, counting spaces and marks. Our longest test sentence has 93 characters and fits. A longer text is cut at a sentence end, a comma or a space. The desktop build can take 254 sounds in one piece, so it cuts in other places. A text that long will not have the same samples.
- **512 characters** in one line of text.
- **64 seconds** of sound with the speaker, the size of its place in flash.
- **One sentence at a time.** A line sent while the chip works waits its turn.

## If something goes wrong

- **No board found:** try another USB cable. Some carry only power.
- **No answer from the board:** check that this program is on it, then press RESET once.
- **Samples that differ:** run `python3 listen.py --test 3` and [open an issue](https://github.com/kantiai/kanti-tts/issues) with the output and the name of your board.
