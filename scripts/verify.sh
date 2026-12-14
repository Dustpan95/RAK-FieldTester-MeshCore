#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
bsp="$ARDUINO_DIRECTORIES_DATA/packages/rak_rui/hardware/nrf52/4.1.0"
image=.build/obj/Field.ino.zip
stock=.build/RAK10701-PlusV1.0.1.ino.zip
mkdir -p .build
if [[ ! -f "$stock" ]]; then
    curl -fsSL --retry 3 https://downloads.rakwireless.com/LoRa/RAK10701-Plus/Firmware/RAK10701-PlusV1.0.1.ino.zip -o "$stock.part"
    mv "$stock.part" "$stock"
fi
echo "06521335715d77856d21237e25483cbddeb1e796c79c3501430158498a6c4190  $stock" | sha256sum -c -
python3 scripts/check_dfu.py "$bsp" "$stock" "$image"
# Verify the actual linked address independently of DFU metadata.
objdump="$ARDUINO_DIRECTORIES_DATA/packages/rak_rui/tools/arm-none-eabi-gcc/9-2019q4/bin/arm-none-eabi-objdump"
"$objdump" -h .build/obj/Field.ino.elf > .build/sections
awk '$2==".text" && $4=="00027000" && $5=="00027000" {ok=1} END {exit !ok}' .build/sections
(cd .build && sha256sum obj/Field.ino.zip RAK10701-PlusV1.0.1.ino.zip Simulator.html > SHA256SUMS && sha256sum -c SHA256SUMS)
