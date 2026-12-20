# Character Light Box

An alphabet letter character light box with lighting animations and web ui control.

<!-- markdownlint-disable MD033 -->
<p align="center">
  <img src="./design_files/Finished%20Character%20Light%20Box%20Images/B-Character-Light-Box-Front-On.jpeg" alt="Front on" height="300">
    <img src="./design_files/Finished%20Character%20Light%20Box%20Images/B-Character-Light-Box-Front.jpeg" alt="Front off" height="300">
</p>

## Libraries to Install

### Libraries

```plain
Adafruit NeoPixel     1.16.0
NimBLE-Arduino        2.6.0
```

### Board Support Packages

```plain
esp32:esp32     3.3.12
```

### How to setup project dependencies with Arduino CLI

```bash
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.12
arduino-cli lib install "Adafruit NeoPixel@1.16.0" "NimBLE-Arduino@2.6.0"
```

## Setup, Compile and Upload

### Setup secrets file

1. Create a copy of `secrets.example.h`, name it `secrets.h`.
2. Set your `WIFI_SSID`, `WIFI_PASSWORD`, `OTA_PASSWORD` and `OTA_HOSTNAME` values.
3. If you want to use the `helper.sh` script, create a copy of `config.example.conf`, name it `config.conf` and populate the fields in the file.

### Compile & Upload

After the above has been complete you can compile and upload to the ESP32-C3.
You can compile and upload from the VSCode Arduino IDE Community Edition extension or Arduino IDE by using the verify and upload buttons.

The instructions below are if you want to use the devcontiner or commandline.

If you are using the devcontiner on Windows you can share the port to the devcontiner using `usbipd`.

Note in the below extract x and y are the numbers associated with the busid.

```powershell
usbipd list
usbipd bind -b x-y
udbipd attach --wsl -b x-y
```

#### Compile

```bash
arduino-cli compile --fqbn esp32:esp32:esp32c3:PartitionScheme=min_spiffs character_light_box --build-path ./character_light_box/build 
```

#### Upload

##### Over USB

```bash
arduino-cli upload -p /dev/ttyACM0 --fqbn esp32:esp32:esp32c3:PartitionScheme=min_spiffs --input-file ./character_light_box/build/character_light_box.ino.bin
```

##### Over Wi-Fi

Please note uploading over Wi-Fi is not working from the devcontiner, the following command should be run from the host. Make sure your host machine has the same board support package version as the devcontainer for this to work.

```bash
arduino-cli upload -p <ip-address> --protocol network --fqbn esp32:esp32:esp32c3:PartitionScheme=min_spiffs --upload-field password=YOUR_OTA_PASSWORD --input-file ./character_light_box/build/character_light_box.ino.bin
```

#### Helper Script

This project has a helper script for compiling and upload the software. Here are a few example usages.

```bash
./helper_script/helper.sh compile
./helper_script/helper.sh compile --clean
./helper_script/helper.sh upload 
./helper_script/helper.sh upload -w
./helper_script/helper.sh compile upload 
```
