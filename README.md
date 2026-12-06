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
arduino-cli lib install FastLED "MIDI Library"
```

### VSCode Setup
1. Install the [Arduino Community Edition](https://marketplace.visualstudio.com/items?itemName=vscode-arduino.vscode-arduino-community) extension
2. If a board was already selected before or you've added a new library, delete the file `.vscode/arduino.json`
3. Run the command "Arduino: Initialize" and select the desired board, this should generate `.vscode/arduino.json`
4. Run the command "Arduino: Rebuild IntelliSense Configuration" and wait a few seconds, this should (re)generate `.vscode/c_cpp_properties.json`
