# FujiNet CoCo for the ES3C28P CYD

A port of [FujiNet](https://github.com/FujiNetWIFI/fujinet-firmware) for the Tandy Color Computer
that runs on an **ES3C28P** "Cheap Yellow Display" board. The board works as a standalone
**DriveWire disk server over WiFi**: CoCo emulators connect to it through the Becker port
(TCP 65504), and it serves disk images from its microSD card. A touch screen shows the server's
status and lets you mount and eject disks without a PC.

![FujiNet CoCo status screen on the ES3C28P: WiFi and IP, DriveWire listening on port 65504, and four drives with news.dsk mounted read-only](docs/images/fuji.jpeg)

It was built to be the disk server for the TTGO VGA32 CoCo emulators:

- [TTGO-VGA32-CoCo](https://github.com/reyco2000/TTGO-VGA32-COCO), CoCo 2 and CoCo 3 emulator
- [TTGO-VGA32-COCO3](https://github.com/reyco2000/mame-coco3-ttgovga), CoCo 3 emulator

Any Becker-capable emulator works too, such as XRoar.

## The board

The ES3C28P is a 2.8" ESP32-S3 display board, available on
[AliExpress](https://es.aliexpress.com/w/wholesale-ESP32-S3-tft-2.8.html).

- ESP32-S3 with 16 MB flash and 8 MB PSRAM
- 2.8" 240x320 color TFT (ILI9341) with capacitive touch (FT6336)
- microSD card slot (4-bit SDMMC)

## Features

- DriveWire server over WiFi (Becker-over-IP), on by default
- 4 virtual drives, with disk images read from the microSD card
- Touch UI: WiFi, IP and DriveWire status, the 4 drives, an SD file browser, read-only or
  read/write mount, and eject
- The standard FujiNet web UI at `http://<board-IP>/`

## Getting started

1. Download the latest firmware from [Releases](../../releases) and flash the full image:
   ```sh
   esptool.py --chip esp32s3 --port /dev/ttyACM0 write_flash 0x0 fujinet-coco-es3c28p-<version>-full.bin
   ```
2. Copy your `.dsk` images to the microSD card, and add an `fnconfig.ini` in its root with your
   WiFi details:
   ```ini
   [WiFi]
   SSID=your-network
   passphrase=your-password
   ```
3. Power the board on. It shows its IP address on screen once it joins WiFi.
4. Point your emulator at that IP, port 65504. For XRoar:
   ```sh
   xroar -becker -becker-ip <board-IP> -becker-port 65504
   ```

Tips:

- Only insert or swap the SD card while the board is powered off.
- The touch panel is capacitive, so use a finger rather than a stylus.

## Building from source

The board target is `fujinet-coco-es3c28p`:

```sh
./build.sh -y -s fujinet-coco-es3c28p
./build.sh -b      # build
./build.sh -u      # flash firmware
./build.sh -f      # flash the web UI image
```

See [build-sh.md](build-sh.md) for the build options.

## Original project

This is a fork of [FujiNetWIFI/fujinet-firmware](https://github.com/FujiNetWIFI/fujinet-firmware).
The original project's README is kept in [README-FujiNet.md](README-FujiNet.md). For FujiNet
itself, see [fujinet.online](https://fujinet.online/) and the
[FujiNet wiki](https://github.com/FujiNetWIFI/fujinet-platformio/wiki).
