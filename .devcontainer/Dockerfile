FROM mcr.microsoft.com/devcontainers/base:resolute

RUN curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sudo BINDIR=/usr/local/bin sh
RUN apt update && apt install -y --no-install-recommends python3 python3-serial

RUN arduino-cli update
RUN arduino-cli config add board_manager.additional_urls https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/arduino/package_m5stack_index.json
RUN arduino-cli core update-index
RUN arduino-cli core install esp32:esp32@3.3.12
RUN arduino-cli lib update-index
RUN arduino-cli lib install "Adafruit NeoPixel@1.16.0" 