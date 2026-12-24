#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WORKSPACE_DIR="$(dirname "$SCRIPT_DIR")"
ARDUINO_CONFIG="$WORKSPACE_DIR/.vscode/arduino.json"

SKETCH=$(jq -r '.sketch' "$ARDUINO_CONFIG")
SKETCH_DIR="$WORKSPACE_DIR/$(dirname "$SKETCH")"
SKETCH_NAME="$(basename "$SKETCH" .ino)"
BUILD_DIR="$SKETCH_DIR/build_cli"
RELEASE_DIR="$WORKSPACE_DIR/release"
BLE_OTA_RELEASE_DIR="$RELEASE_DIR/ble_ota_release"
BUILD_RELEASE_DIR="$RELEASE_DIR/build_release"
RELEASE_TAR="$WORKSPACE_DIR/release.tar"

REQUIRED_ARTIFACTS=(
    "$SKETCH_NAME.ino.bin"
    "$SKETCH_NAME.ino.bootloader.bin"
    "$SKETCH_NAME.ino.partitions.bin"
)

for artifact in "${REQUIRED_ARTIFACTS[@]}"; do
    if [[ ! -f "$BUILD_DIR/$artifact" ]]; then
        echo "Error: Required firmware artifact not found: $BUILD_DIR/$artifact"
        exit 1
    fi
done

if [[ ! -d "$SKETCH_DIR/web" ]]; then
    echo "Error: Required web directory not found: $SKETCH_DIR/web"
    exit 1
fi

rm -rf "$BLE_OTA_RELEASE_DIR" "$BUILD_RELEASE_DIR"
mkdir -p "$BLE_OTA_RELEASE_DIR" "$BUILD_RELEASE_DIR"

for artifact in "${REQUIRED_ARTIFACTS[@]}"; do
    rm -f "$RELEASE_DIR/$artifact"
done
rm -f "$RELEASE_DIR/ble_ota.html" "$RELEASE_DIR/style.css"

for artifact in "${REQUIRED_ARTIFACTS[@]}"; do
    cp "$BUILD_DIR/$artifact" "$BUILD_RELEASE_DIR/$artifact"
done

WEB_RELEASE_FILES=(
    style.css
    ble_ota.html
)

for artifact in "${WEB_RELEASE_FILES[@]}"; do
    if [[ ! -f "$SKETCH_DIR/web/$artifact" ]]; then
        echo "Error: Required web artifact not found: $SKETCH_DIR/web/$artifact"
        exit 1
    fi
    cp "$SKETCH_DIR/web/$artifact" "$BLE_OTA_RELEASE_DIR/$artifact"
done

rm -f "$RELEASE_TAR"
tar -czf "$RELEASE_TAR" -C "$WORKSPACE_DIR" release

echo "Release artifacts created in $RELEASE_DIR:"
for artifact in "${REQUIRED_ARTIFACTS[@]}"; do
    echo "  build_release/$artifact"
done

for artifact in "$BLE_OTA_RELEASE_DIR"/*; do
    if [[ -f "$artifact" ]]; then
        echo "  ble_ota_release/$(basename "$artifact")"
    fi
done
echo "  release.tar"
