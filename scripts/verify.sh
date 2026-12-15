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
prefix="$ARDUINO_DIRECTORIES_DATA/packages/rak_rui/tools/arm-none-eabi-gcc/9-2019q4/bin/arm-none-eabi"
"$prefix-objcopy" -O binary --gap-fill 0xff .build/obj/Field.ino.elf .build/link-check.bin
python3 scripts/check_dfu.py "$bsp" "$stock" "$image" .build/link-check.bin
"$prefix-nm" .build/obj/Field.ino.elf > .build/symbols
grep -Eq '^000fd800 A BOOT_VERSION$' .build/symbols
grep -Eq ' T udrv_enter_dfu$' .build/symbols
# Verify the actual linked address independently of DFU metadata.
objdump="$prefix-objdump"
"$objdump" -h .build/obj/Field.ino.elf > .build/sections
"$objdump" -d --disassemble=service_lora_init .build/obj/Field.ino.elf > .build/lora-init
grep -q '<service_lora_init>:' .build/lora-init
if grep -q '<service_lora_join>' .build/lora-init; then
    echo "Unexpected automatic LoRaWAN join during SDK startup" >&2
    exit 1
fi
for fn in open close state read send pin; do
    grep -Eq " T field_phone_${fn}$" .build/symbols
done
grep -q 'startupCommand' .build/symbols
"$objdump" -d --disassemble=rui_init .build/obj/Field.ino.elf > .build/rui-init
"$objdump" -d --disassemble=rui_running .build/obj/Field.ino.elf > .build/rui-running
grep -q '<udrv_ble_services_start>' .build/rui-init
grep -q '<nrf_ble_lesc_request_handler>' .build/rui-running
echo "USB startup handler linked. No direct join call in service_lora_init."
awk '$2==".text" && $4=="00027000" && $5=="00027000" {ok=1} END {exit !ok}' .build/sections
(cd .build && sha256sum link-check.bin obj/Field.ino.zip RAK10701-PlusV1.0.1.ino.zip Simulator.html > SHA256SUMS && sha256sum -c SHA256SUMS)
# Only print digests. Neither application nor ZIP is uploaded by CI.
cat .build/SHA256SUMS
python3 scripts/installer.py
python3 tests/installer.py
# Exercise the pinned RUI uploader transport against isolated pseudo-terminals.
python3 tests/dfu_serial.py "$ARDUINO_DIRECTORIES_DATA/packages/rak_rui/tools/pc-nrfutil/v6.1.7/nrfutil" "$image" "$stock"
