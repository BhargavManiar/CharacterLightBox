# Change <ip address> to the ip address of your ESP32-C3
# Change <ota password> to your ota password setup on the ESP32-C3
arduino-cli upload -p 192.168.0.196 --protocol network --fqbn esp32:esp32:esp32c3:PartitionScheme=min_spiffs --upload-field password=changeme --input-file ./character_light_box/build/character_light_box.ino.bin
