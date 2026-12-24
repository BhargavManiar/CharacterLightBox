
#!/usr/bin/env bash

set -euo pipefail

# --------------------------------------------------
# Configuration
# --------------------------------------------------

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CONFIG_FILE="$SCRIPT_DIR/config.conf"

# Default upload method
UPLOAD_METHOD="cable"

# Build options
CLEAN_BUILD=false

# Actions
ACTIONS=()

# Resolve workspace directory relative to this script
WORKSPACE_DIR="$(dirname "$SCRIPT_DIR")"
ARDUINO_CONFIG="$WORKSPACE_DIR/.vscode/arduino.json"

# Read settings from Arduino configuration
SKETCH=$(jq -r '.sketch' "$ARDUINO_CONFIG")
FQBN=$(jq -r '.board' "$ARDUINO_CONFIG")
BOARD_OPTIONS=$(jq -r '.configuration // empty' "$ARDUINO_CONFIG")
OUTPUT_PATH=$(jq -r '.output' "$ARDUINO_CONFIG")

# Resolve sketch directory
SKETCH_DIR="$WORKSPACE_DIR/$(dirname "$SKETCH")"
SKETCH_NAME="$(basename "$SKETCH" .ino)"
BUILD_DIR="$SKETCH_DIR/build_cli"

# Build command
ARGS=(
    --fqbn "$FQBN"
)

# Apply board menu options if configured
if [[ -n "$BOARD_OPTIONS" ]]; then
    ARGS+=(--board-options "$BOARD_OPTIONS")
fi


# --------------------------------------------------
# Argument parsing
# --------------------------------------------------

while [[ $# -gt 0 ]]; do
    case "$1" in

        -w)
            if [[ "$UPLOAD_METHOD" == "wireless" ]]; then
                echo "Error: -w specified more than once."
                exit 1
            fi

            UPLOAD_METHOD="wireless"
            shift
            ;;

        --clean)
            if [[ "$CLEAN_BUILD" == true ]]; then
                echo "Error: --clean specified more than once."
                exit 1
            fi

            CLEAN_BUILD=true
            shift
            ;;

        compile|upload)
            ACTIONS+=("$1")
            shift
            ;;

        -h|--help)
            echo "Usage: ./helper.sh compile [--clean] [upload] [-w]"
            echo ""
            echo "Actions:"
            echo "  compile       Compile the code"
            echo "  upload        Upload the compiled code"
            echo ""
            echo "Options:"
            echo "  --clean       Clean before compiling"
            echo "  -w            Upload wirelessly (default: cable)"
            echo "  -h, --help    Show this help"
            exit 0
            ;;

        *)
            echo "Error: Unknown argument '$1'"
            exit 1
            ;;

    esac
done

# --------------------------------------------------
# Validate arguments
# --------------------------------------------------

HAS_COMPILE=false
HAS_UPLOAD=false

for action in "${ACTIONS[@]}"; do
    case "$action" in
        compile)
            [[ "$HAS_COMPILE" == false ]] || {
                echo "Error: compile specified more than once."
                exit 1
            }
            HAS_COMPILE=true
            ;;

        upload)
            [[ "$HAS_UPLOAD" == false ]] || {
                echo "Error: upload specified more than once."
                exit 1
            }
            HAS_UPLOAD=true
            ;;
    esac
done

if [[ ${#ACTIONS[@]} -eq 0 ]]; then
    echo "Error: No action specified."
    echo "Usage: ./helper.sh compile [--clean] [upload] [-w]"
    exit 1
fi

if [[ "$CLEAN_BUILD" == true && "$HAS_COMPILE" == false ]]; then
    echo "Error: --clean requires compile."
    exit 1
fi

if [[ "$HAS_UPLOAD" == false && "$UPLOAD_METHOD" == "wireless" ]]; then
    echo "Error: -w requires upload."
    exit 1
fi

# --------------------------------------------------
# Load configuration
# --------------------------------------------------

if [[ ! -f "$CONFIG_FILE" ]]; then
    echo "Error: Configuration file not found: $CONFIG_FILE"
    exit 1
fi

IP_ADDRESS=""
COM_PORT=""
PASSWORD=""

while IFS= read -r line || [[ -n "$line" ]]; do

    [[ "$line" =~ ^[[:space:]]*# ]] && continue
    [[ "$line" =~ ^[[:space:]]*$ ]] && continue

    if [[ "$line" =~ ^[[:space:]]*(IP_ADDRESS|COM_PORT|PASSWORD)[[:space:]]*=[[:space:]]*(.*)$ ]]; then

        key="${BASH_REMATCH[1]}"
        value="${BASH_REMATCH[2]}"

        value="${value#"${value%%[![:space:]]*}"}"
        value="${value%"${value##*[![:space:]]}"}"

        if [[ "$value" =~ ^\"(.*)\"$ ]]; then
            value="${BASH_REMATCH[1]}"
        elif [[ "$value" =~ ^\'(.*)\'$ ]]; then
            value="${BASH_REMATCH[1]}"
        fi

        printf -v "$key" '%s' "$value"
    fi

done < "$CONFIG_FILE"

# --------------------------------------------------
# Validate configuration
# --------------------------------------------------

if [[ "$HAS_UPLOAD" == true ]]; then

    if [[ -z "$PASSWORD" ]]; then
        echo "Error: PASSWORD not configured."
        exit 1
    fi

    if [[ "$UPLOAD_METHOD" == "wireless" && -z "$IP_ADDRESS" ]]; then
        echo "Error: IP_ADDRESS not configured."
        exit 1
    fi

    if [[ "$UPLOAD_METHOD" == "cable" && -z "$COM_PORT" ]]; then
        echo "Error: COM_PORT not configured."
        exit 1
    fi

fi

# --------------------------------------------------
# Compile
# --------------------------------------------------

compile() {

    mkdir -p "$BUILD_DIR"

    if [[ "$CLEAN_BUILD" == true ]]; then
        echo "Clean compile..."
        arduino-cli compile --clean "${ARGS[@]}" "$SKETCH_DIR" --build-path "$BUILD_DIR"
    else
        echo "Compiling..."
        arduino-cli compile "${ARGS[@]}" "$SKETCH_DIR" --build-path "$BUILD_DIR"
    fi

}

# --------------------------------------------------
# Upload
# --------------------------------------------------

upload() {

    case "$UPLOAD_METHOD" in

        wireless)
            echo "Uploading wirelessly..."
            echo "Target IP: $IP_ADDRESS"
            arduino-cli upload -p "$IP_ADDRESS" --protocol network --fqbn "$FQBN" --upload-field password="$PASSWORD" --input-file "$BUILD_DIR/$SKETCH_NAME.ino.bin"
            ;;

        cable)
            echo "Uploading over cable..."
            echo "COM Port: $COM_PORT"
            arduino-cli upload -p "$COM_PORT" --fqbn "$FQBN" --input-file "$BUILD_DIR/$SKETCH_NAME.ino.bin"
            ;;

    esac

}

# --------------------------------------------------
# Execute requested actions
# --------------------------------------------------

for action in "${ACTIONS[@]}"; do

    case "$action" in

        compile)
            compile
            ;;

        upload)
            upload
            ;;
            
    esac

done

echo "All requested operations completed."
