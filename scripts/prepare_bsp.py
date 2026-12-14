"""Apply narrow, repeatable changes to the isolated RUI3 4.1.0 source tree."""
import os
from pathlib import Path

components = Path(os.environ["ARDUINO_DIRECTORIES_DATA"]) / (
    "packages/rak_rui/hardware/nrf52/4.1.0/cores/nRF5/component"
)


def patch(path, before, after, count=1):
    data = path.read_bytes()
    if data.count(after) == count:
        return
    if data.count(before) != count:
        raise ValueError("Unexpected RUI3 implementation in " + path.name)
    path.write_bytes(data.replace(before, after))


lora = components / "service/lora/service_lora.c"
patch(lora, b"for(uint8_t i; i < 8;i++ )",
      b"for(uint8_t i=0; i < 8;i++ ) /* Field: include selected 500 kHz channels */")

# RUI initializes the LoRaWAN service before calling Arduino setup(). Ignore
# a prior application's saved auto-join flag without overwriting that setting.
auto_join = (b"if ((SERVICE_LORAWAN == service_lora_get_nwm()) && "
             b"(ret == UDRV_RETURN_OK) && service_lora_get_auto_join())")
patch(lora, auto_join, b"#ifdef FIELD_MANUAL_JOIN\n    if (0)\n#else\n    " + auto_join + b"\n#endif")

# Both read and read-modify-write paths originally ignored failed page reads.
# Do not copy or erase after a failure. The compare optimization must also
# fall through to the checked path if it cannot read the current bytes.
flash = components / "udrv/flash/udrv_flash.c"
read = b"uhal_flash_read(actual_addr + page_size*curr_page, page_buff, page_size)"
patch(flash, read + b";", b"if (" + read + b" != UDRV_RETURN_OK) return -UDRV_INTERNAL_ERR;", 2)
for length in (b"buf_size", b"len"):
    read = b"udrv_flash_read(addr + buf_size*i," + length + b",tmp_buff)"
    patch(flash, read + b";", b"if (" + read + b" != UDRV_RETURN_OK) return false;")
