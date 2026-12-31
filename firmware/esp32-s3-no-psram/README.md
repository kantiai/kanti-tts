# Test: Kanti Tiny on an ESP32-S3 without PSRAM

This program speaks the 50 sentences of [`test/sentences.txt`](../../test/sentences.txt) on both cores and prints a checksum for each. It makes no sound. What it is for and what it showed: [docs/ESP32-S3.md](../../docs/ESP32-S3.md#without-psram).

First, generate `engine/kt_tables.h` from the repository root (needs a C99 compiler and `make`):

```sh
cd ../..
make tables
cd firmware/esp32-s3-no-psram
```

Then, with ESP-IDF (built with v6.1.1) and its environment sourced (`. $IDF_PATH/export.sh`), build in this folder:

```sh
idf.py build
```

To check the build in Espressif's QEMU emulator, install `qemu-xtensa` (`python3 $IDF_PATH/tools/idf_tools.py install qemu-xtensa`, then source `. $IDF_PATH/export.sh` again) and `esptool` (`python3 -m pip install esptool`), then run:

```sh
bash test.sh
```

`test.sh` compares the result with the desktop build. It takes about a minute.

On a real board, use `idf.py flash monitor` and compare the lines with [`test/expected.txt`](../../test/expected.txt). It has not run on a real board yet.

The files in this folder are ours, under [Apache-2.0](../../LICENSE). What ESP-IDF adds to your build: [licences](../esp32-c3/LICENCES.md#what-your-build-adds).
