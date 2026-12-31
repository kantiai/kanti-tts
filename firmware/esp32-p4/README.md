# Test: Kanti Tiny on an ESP32-P4

This program speaks the 50 sentences of [`test/sentences.txt`](../../test/sentences.txt) on both cores and prints a checksum for each, then the speed. It makes no sound. What it showed: [docs/ESP32-P4.md](../../docs/ESP32-P4.md).

You need a board with PSRAM. With ESP-IDF installed (built with v5.5.5), in this folder:

```sh
idf.py build flash monitor
```

That is for chips of revision 3.1 and later. For earlier ones:

```sh
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.rev1" build flash monitor
```

Compare the lines with [`test/expected.txt`](../../test/expected.txt). To time the plain C version, start from an empty `build` folder and add `-D KANTI_PLAIN_C=ON`.

The files in this folder are under [Apache-2.0](../../LICENSE).
