# Lucky Cat

A desk maneki-neko: ESP32-S3 N16R8, INMP441, MAX98357A, 2.8" ST7789 (320x240), VL53L0X, TTP223,
SG90 and 16 WS2812B. The pins are in `config.h`.

- `cat_logic/` is plain C++ without ESP-IDF, so it can be tested on a PC.
- `cat_controller.cc` maps every state to a face, a movement, a light and a sound.
- The wake word is disabled on purpose: the cat only listens after a double tap.

Build: `python scripts/build.py lucky-cat --language vi-VN`
