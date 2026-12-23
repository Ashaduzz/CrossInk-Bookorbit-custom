---
title: Installation
nav_order: 2
---

# Installation

This firmware is for the **Xteink X4 Classic** only. Do not install it on another reader.

## Firmware Files

Every path below starts from the `firmware-x4-classic-*.bin` downloaded from **this fork's**
[releases page](https://github.com/Ashaduzz/CrossInk-Bookorbit-custom/releases). CrossInk's own web installer and update feeds only carry upstream builds,
which have no BookOrbit support. Once this fork is installed,
`Settings > System > Check for Updates` follows this repository's releases, so later
versions arrive over the air. Every merge to `main` publishes one numbered build
(`v2.0.0+bookorbit.2.build.N`), and the reader installs a release only
when its build number is higher than its own. A `.bin` built by hand counts as build 0,
so the first published build replaces it. A reader running another repository's
firmware never sees these releases: install the first one with SD Card Firmware Update
or over USB.

## Web Installation via USB

#### For new installs and updates.

1. Download the `firmware-x4-classic-*.bin` from the releases page.
2. Open the [CrossPoint flash tools](https://crosspointreader.com/#flash-tools), select
   the X4 Classic and choose the custom-firmware option.
3. Give it the downloaded `firmware-*.bin` and start the flash, keeping the reader
   connected through the download-mode and flashing steps.

## USB Drive

Choose `Home > File Transfer > USB Drive` to expose the SD card to
your computer. Eject the drive from the computer before disconnecting it; the
reader restarts to Home when the drive is safely ejected or the cable is
removed.

## SD Card Firmware Update

#### For a device that already runs CrossInk (upstream or this fork). Works on USB-locked devices.

1. Download the `firmware-x4-classic-*.bin` from the releases page.
2. Place it anywhere on the SD card.
3. Go to `Settings > System > SD Card Firmware Update`, navigate to the `.bin` file and
   update.

## Reverting to upstream CrossInk

Flash an upstream build with CrossInk's own
[web installer](https://inky.crossink.dev/#flash-tools), or place an upstream
`firmware-*.bin` on the SD card and use the SD Card Firmware Update above. Settings,
books and reading progress live on the SD card and survive the swap in both directions.
Highlights and bookmarks stay stored too, but upstream does not read the content-keyed
files this fork keeps them in, so they are invisible there — everything returns when the
fork is flashed back.

## Command Line

These instructions are for macOS and Linux.

Install `esptool`:

```sh
pip3 install esptool
```

Download the `firmware-x4-classic-*.bin` file from the
[releases page](https://github.com/Ashaduzz/CrossInk-Bookorbit-custom/releases), then connect
your device with USB-C.

Find the device port:

```sh
# Linux
dmesg | grep tty

# macOS
ls /dev/cu.*
```

Flash the firmware:

```sh
# Linux
esptool.py --chip esp32s3 --port /dev/ttyACM0 --baud 921600 write_flash 0x10000 /path/to/firmware.bin

# macOS
esptool.py --chip esp32s3 --port /dev/cu.usbmodem2101 --baud 921600 write_flash 0x10000 /path/to/firmware.bin
```

Replace the port and firmware path with your actual values.
