
#!/usr/bin/env bash

set -euo pipefail

# Locate configuration file relative to this script
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CONFIG_FILE="$SCRIPT_DIR/config.conf"

UPLOAD_METHOD=""
ACTIONS=()

# Parse arguments
while [[ $# -gt 0 ]]; do
    case "$1" in
        -w)
            [[ -z "$UPLOAD_METHOD" ]] || {
                echo "Error: Choose either -w or -c."
                exit 1
            }
            UPLOAD_METHOD="wireless"
            shift
            ;;

        -c)
            [[ -z "$UPLOAD_METHOD" ]] || {
                echo "Error: Choose either -w or -c."
                exit 1
            }
            UPLOAD_METHOD="cable"
            shift
            ;;

        compile|upload|clean)
            ACTIONS+=("$1")
            shift
            ;;

        -h|--help)
            echo "Usage: ./helper.sh [clean] [compile] [upload] [-w|-c]"
            exit 0
            ;;

        *)
            echo "Unknown argument: $1"
            exit 1
            ;;
    esac
done

# Check configuration file
if [[ ! -f "$CONFIG_FILE" ]]; then
    echo "Error: Configuration file not found: $CONFIG_FILE"
    exit 1
fi

# Read configuration without executing it as shell code
while IFS= read -r line || [[ -n "$line" ]]; do
    [[ "$line" =~ ^[[:space:]]*# ]] && continue
    [[ "$line" =~ ^[[:space:]]*$ ]] && continue

    if [[ "$line" =~ ^[[:space:]]*(IP_ADDRESS|COM_PORT|PASSWORD)[[:space:]]*=[[:space:]]*(.*)$ ]]; then
        key="${BASH_REMATCH[1]}"
        value="${BASH_REMATCH[2]}"

        # Remove surrounding whitespace
        value="${value#"${value%%[![:space:]]*}"}"
        value="${value%"${value##*[![:space:]]}"}"

        # Remove matching surrounding quotes
        if [[ "$value" =~ ^\"(.*)\"$ ]]; then
            value="${BASH_REMATCH[1]}"
        elif [[ "$value" =~ ^\'(.*)\'$ ]]; then
            value="${BASH_REMATCH[1]}"
        fi

        printf -v "$key" '%s' "$value"
    fi
done < "$CONFIG_FILE"

# Execute actions
for action in "${ACTIONS[@]}"; do
    case "$action" in
        clean)
            echo "Cleaning..."
            arduino-cli compile --clean
            ;;

        compile)
            echo "Compiling..."
            arduino-cli compile --fqbn esp32:esp32:esp32c3:PartitionScheme=min_spiffs character_light_box --build-path ./character_light_box/build 
            ;;

        upload)
            case "$UPLOAD_METHOD" in
                wireless)
                    [[ -n "${IP_ADDRESS:-}" ]] || {
                        echo "Error: IP_ADDRESS not configured."
                        exit 1
                    }

                    [[ -n "${PASSWORD:-}" ]] || {
                        echo "Error: PASSWORD not configured."
                        exit 1
                    }

                    echo "Uploading wirelessly to $IP_ADDRESS..."
                    arduino-cli upload -p $IP_ADDRESS --protocol network --fqbn esp32:esp32:esp32c3:PartitionScheme=min_spiffs --upload-field password=$PASSWORD --input-file ./character_light_box/build/character_light_box.ino.bin
                    ;;

                cable)
                    [[ -n "${COM_PORT:-}" ]] || {
                        echo "Error: COM_PORT not configured."
                        exit 1
                    }

                    echo "Uploading over cable using $COM_PORT..."
                    arduino-cli upload -p /dev/cu.usbmodem1453301 --fqbn esp32:esp32:esp32c3:PartitionScheme=min_spiffs wipe=all --input-file character_light_box/build/character_light_box.ino.bin
                    ;;

                *)
                    echo "Error: Specify upload method with -w or -c."
                    exit 1
                    ;;
            esac
    esac
done
