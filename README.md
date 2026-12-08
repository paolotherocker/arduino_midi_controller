# arduino-midi-controller

## Setup

### Install board cores
```
arduino-cli config add board_manager.additional_urls \
  https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli core update-index
arduino-cli core install rp2040:rp2040
```

### Libraries
```
arduino-cli lib install FastLED "MIDI Library" TM1637
```

### VSCode Setup
1. Install the [Arduino Community Edition](https://marketplace.visualstudio.com/items?itemName=vscode-arduino.vscode-arduino-community) extension
2. If a board was already selected before, delete the file `.vscode/arduino.json`
3. Run the command "Arduino: Initialize" and select the desired board, this should generate `.vscode/arduino.json`
4. Run the command "Arduino: Board Config" and select the USB Stack to be "Adafruit TinyUSB"
4. Run the command "Arduino: Rebuild IntelliSense Configuration" and wait a few seconds, this should (re)generate `.vscode/c_cpp_properties.json`. Re-do this every time you add a new library.

## Selecting a configuration

The configuration is chosen in `setup()` in `arduino_midi_controller.ino` by the template argument of `Application`, for example `Application<config::Pico>`. Available configurations:

| Configuration | Header | Target |
|---|---|---|
| `config::Pico` | `src/config_pico.h` | Raspberry Pi Pico |

To add a configuration, create `src/config_<name>.h` containing a `config::<Name>` struct with the same static members as `config::Pico`, include it from the sketch and use it as the template argument.
