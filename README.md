# WeAct Studio Logic Analyzer V2 driver for bitoscope

Driver for the WeAct Studio Logic Analyzer V2 (CH32H417, 16 channels), for use with the bitoscope host.

## Supported firmware

The driver works with both firmwares of the analyzer and recognizes the one that runs by itself:

| Firmware | Name in bitoscope | USB | Fastest rate, D0-D7 only | Fastest rate, any of D8-D15 |
|---|---|---|---|---|
| WeAct logic analyzer, version 0.2 | WeAct Studio Logic Analyzer V2 | 3 and 2.0 | 200 MHz | 200 MHz |
| [Open source firmware](https://github.com/megabyte1024/weact-la2-firmware) | WeAct Studio Logic Analyzer V2 (open firmware) | 3 and 2.0 | 400 MHz | 200 MHz |

After you switch to the other slot, the analyzer appears again under its other name.

## Sample rates

| Firmware and link | 1-8 channels (D0-D7) | 9-16 channels, or any of D8-D15 |
|---|---|---|
| WeAct firmware, USB 2.0 High Speed | 40, 30, 20, 16, 12, 8, 6, 4 MHz | 20, 16, 12, 8, 6, 4 MHz |
| WeAct firmware, USB 3 SuperSpeed | 4 to 200 MHz, 25 steps | 4 to 200 MHz, 25 steps |
| Open source firmware, USB 2.0 High Speed | 40, 25, 20, 10, 8 MHz | 20, 10, 8 MHz |
| Open source firmware, USB 3 SuperSpeed | 8 to 400 MHz, 24 steps | 8 to 200 MHz, 16 steps |

A capture that uses only D0-D7 takes one byte a sample; any channel above D7 makes it two.

With WeAct firmware, 200 MHz with a channel above D7 may stop after some 35 ms with "analyzer memory filled up, samples
were not sent fast enough": the firmware pauses after every 16 KiB it sends, which left about 393 of the needed 400 MB/s
on the computer tested here. Use 187.5 MHz, only D0-D7, or the open source firmware there.

Setting `input_level` is the logic level of the signals under test, 1.0 to 3.3 V in 0.1 V steps (default 3.3 V);
the analyzer's high/low threshold follows it (`-c samplerate=20m:input_level=1.8`). The analyzer streams
continuously; when the host cannot keep up, it stops and the capture fails without saving anything.

Tested on Linux: both firmwares over USB 2.0 High Speed and USB 3 SuperSpeed.
Tested on Windows 11: the open source firmware 11 over USB 3 SuperSpeed with the WinUSB driver, at every sample rate, with
signals on D0-D3. WeAct firmware and USB 2.0 are not tested on Windows yet.

**Use the open source firmware 11 or newer.** With older versions captures at 8 and 10 MHz contain wrong samples.

## Prerequisites

Linux and Windows.

- CMake 3.30 or newer
- A C++23 compiler: GCC 13 or newer on Linux, MSVC from Visual Studio 2022 or newer (or its Build Tools, with
  the "Desktop development with C++" workload) on Windows
- Git
- libusb-1.0

### Linux

On Debian-based distributions:

```sh
sudo apt install build-essential cmake git pkg-config libusb-1.0-0-dev
```

KDE neon's own CMake is new enough; Ubuntu 24.04's own `cmake` package (3.28) is not: there leave `cmake` out of this command,
or it is found first, and install a newer one, for example with `sudo snap install cmake --classic`.

### Windows

libusb from vcpkg, installed into `C:\vcpkg` (the same in Command Prompt and PowerShell):

```bat
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
C:\vcpkg\vcpkg install libusb:x64-windows
```

## How to compile

### Linux

```sh
git clone https://github.com/megabyte1024/bitoscope-weact-la2.git
cd bitoscope-weact-la2
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel $(cmake -P cmake/BitoscopeBuildJobs.cmake)
```

### Windows

Command Prompt or PowerShell:

```bat
git clone https://github.com/megabyte1024/bitoscope-weact-la2.git
cd bitoscope-weact-la2
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DCMAKE_CONFIGURATION_TYPES=Release
cmake --build build --config Release
```

The driver is `build/drivers/weact_la2` (`build\drivers\Release\weact_la2.exe` on Windows, with `libusb-1.0.dll` beside it).

## Install

bitoscope looks for drivers in the `drivers/` folder next to `bitoscope_gui` and `bitoscope_cli`. Copy the driver there (on
Windows together with `libusb-1.0.dll`), or let CMake do it by passing the folder that holds `bitoscope_gui` as the prefix:

```sh
cmake --install build --prefix /path/to/bitoscope_gui_folder
```

On Windows add `--config Release`.

The command-line program can also use the driver where it was built:

```sh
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
