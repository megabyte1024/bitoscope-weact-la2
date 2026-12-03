# WeAct Studio Logic Analyzer V2 driver for bitoscope

Driver for the WeAct Studio Logic Analyzer V2 (CH32H417, 16 channels) running its vendor's logic analyzer firmware
(slot 0, version 0.2), for use with the bitoscope host.

## Sample rates

| Link | 1-8 channels (D0-D7) | 9-16 channels, or any of D8-D15 |
|---|---|---|
| USB 2.0 High Speed | 40, 30, 20, 16, 12, 8, 6, 4 MHz | 20, 16, 12, 8, 6, 4 MHz |
| USB 3 SuperSpeed | 4 to 200 MHz, 25 steps | 4 to 200 MHz, 25 steps |

A capture that uses only D0-D7 takes one byte a sample; any channel above D7 makes it two.

Setting `input_level` is the logic level of the signals under test, 1.0 to 3.3 V in 0.1 V steps (default 3.3 V);
the analyzer's high/low threshold follows it (`-c samplerate=20m:input_level=1.8`). The analyzer streams
continuously; when the host cannot keep up, it stops and the capture fails without saving anything.

Tested over USB 2.0 High Speed on Linux. USB 3 and Windows are not tested yet.

## Build

Needs CMake 3.30 or newer, a C++23 compiler and libusb 1.0 (`libusb-1.0-0-dev` and `pkg-config` on Linux). The first
configure downloads Cap'n Proto.

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The driver is `build/drivers/weact_la2`. Copy it into the `drivers` folder beside `bitoscope_cli` and `bitoscope_gui`,
or pass the folder:

```
bitoscope_cli --driver-dir build/drivers --list-devices
bitoscope_cli --driver-dir build/drivers -C 0-7 -c samplerate=40m --samples 40m -o capture.h5
```

## Linux permissions

```
SUBSYSTEM=="usb", ATTR{idVendor}=="1a86", ATTR{idProduct}=="5537", MODE="0660", TAG+="uaccess"
```

in `/etc/udev/rules.d/60-weact-la2.rules`, then `sudo udevadm control --reload` and plug the analyzer in again.

## License

MIT, see `LICENSE`.
