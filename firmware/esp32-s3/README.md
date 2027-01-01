# Test: Kanti Tiny on an ESP32-S3 with PSRAM

This program speaks the 50 sentences of [`test/sentences.txt`](../../test/sentences.txt) on both cores and prints a checksum and the time for each, then the speed and the lowest free RAM. It makes no sound. How to build the voice into your own program: [docs/ESP32-S3.md](../../docs/ESP32-S3.md).

With ESP-IDF installed (built with v5.5.5), in this folder:

```sh
idf.py build flash monitor
```

It is set up for quad PSRAM. To leave out the 39,360 bytes of weights in internal RAM, start from an empty `build` folder and add `-D KANTI_HOT_SRAM=OFF`.

Compare the lines with [`test/expected.txt`](../../test/expected.txt), leaving out the ones that start with `time`.

With version 1.0.1 it ran on an M5Stack CoreS3 SE: [the numbers](../../docs/ESP32-S3.md#measured-on-a-real-board-101-quad-psram). It now builds 1.0.3 with the faster options that came in 1.0.2, which have not run on a real board yet. [Tell us](https://github.com/kantiai/kanti-tts/issues) what yours prints.

The program is by [justinmclean](https://github.com/justinmclean).

The files in this folder are under [Apache-2.0](../../LICENSE).
