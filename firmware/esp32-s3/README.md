# Test: Kanti Tiny on an ESP32-S3 with PSRAM

This program speaks the 50 sentences of [`test/sentences.txt`](../../test/sentences.txt) on both cores and prints a checksum and the time for each, then the speed and the lowest free RAM. It makes no sound. How to build the voice into your own program: [docs/ESP32-S3.md](../../docs/ESP32-S3.md).

With ESP-IDF installed (built with v5.5.5), in this folder:

```sh
idf.py build flash monitor
```

It is set up for quad PSRAM.

Compare the lines with [`test/expected.txt`](../../test/expected.txt), leaving out the ones that start with `time`.

It has run on an M5Stack CoreS3 SE.

The files in this folder are under [Apache-2.0](../../LICENSE).
