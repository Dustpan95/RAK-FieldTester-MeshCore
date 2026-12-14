ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT"
export TOOLS=${FIELD_TOOLS:-$ROOT/.tools}
export PATH="$TOOLS:$TOOLS/wasi/bin:$PATH"
export ARDUINO_DIRECTORIES_DATA="$TOOLS/data" ARDUINO_DIRECTORIES_USER="$TOOLS/user"
export ARDUINO_BOARD_MANAGER_ADDITIONAL_URLS=https://raw.githubusercontent.com/RAKWireless/RAKwireless-Arduino-BSP-Index/main/package_rakwireless_com_rui_index.json
if [[ -n ${HTTPS_PROXY:-} ]]; then export ARDUINO_NETWORK_PROXY="$HTTPS_PROXY"; fi
