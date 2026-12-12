# arduino-midi-controller

## Setup

### Setup Arduino CLI
If installing `arduino-cli` for the first time then run:
```
arduino-cli config init
arduino-cli config set directories.user <PATH/TO/PARENT/FOLDER>
```
Otherwise check the current config
```
arduino-cli config dump
```

### Install board cores 
```
arduino-cli config add board_manager.additional_urls \
  https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli config add board_manager.additional_urls \
  https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install rp2040:rp2040
arduino-cli core install esp32:esp32
```

### Install libraries
```
arduino-cli lib update-index
arduino-cli lib install FastLED "MIDI Library" TM1637
```

## Compile
From the repository root, compile the default profile
```
arduino-cli compile -e
```
Or select a profile explicitly. List of available profiles in `sketch.yaml`.
```
arduino-cli compile -e --profile pico_tinyusb
```

### ESP32-S3
The `esp32s3` profile builds the two-footswitch configuration in `src/config_esp32s3.h`. The configuration is chosen automatically from the core being built.
```
arduino-cli compile -e --profile esp32s3
```
Footswitches on GPIO 1 and 2, NeoPixel data on GPIO 7. The board must use the USB-OTG (TinyUSB) mode, set by the profile FQBN.

### Upload
Hold BOOTSEL while connecting the Pico, then copy the exported `.uf2` file to the `RPI-RP2` drive. Alternatively, upload from the CLI:
```
arduino-cli upload -p <port>
```
Find the port with `arduino-cli board list`.

### VSCode Setup
1. Install the [Arduino Community Edition](https://marketplace.visualstudio.com/items?itemName=vscode-arduino.vscode-arduino-community) extension
2. If a board was already selected before, delete the file `.vscode/arduino.json`
3. Run the command "Arduino: Initialize" and select the desired board, this should generate `.vscode/arduino.json`
4. Run the command "Arduino: Board Config" and select the USB Stack to be "Adafruit TinyUSB"
5. Run the command "Arduino: Rebuild IntelliSense Configuration" and wait a few seconds, this should (re)generate `.vscode/c_cpp_properties.json`. Re-do this every time you add a new library.

## Selecting a configuration

The configuration is chosen in `setup()` in `arduino_midi_controller.ino` by the template argument of `Application`, for example `Application<config::Pico>`. Available configurations:

| Configuration | Header | Target |
|---|---|---|
| `config::Pico` | `src/config_pico.h` | Raspberry Pi Pico |

To add a configuration, create `src/config_<name>.h` containing a `config::<Name>` struct with the same static members as `config::Pico`, include it from the sketch and use it as the template argument.
