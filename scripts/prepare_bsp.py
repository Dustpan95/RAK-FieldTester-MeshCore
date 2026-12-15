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

# Use the built-in NUS instance but keep binary frames out of the RUI console.
# All changes are gated on this firmware's compile flag.
ble = components / "core/mcu/nrf52840/uhal/uhal_ble.c"
nus = components.parent / "external/nRF5_SDK/nRF5_SDK_17.0.2_d674dde/components/ble/ble_services/ble_nus/ble_nus.c"


def phone_patch(path, old, new, count=1):
    original = old.encode()
    patch(path, original, b"#ifdef FIELD_PHONE\n" + new.encode() +
          b"\n#else\n" + original + b"\n#endif\n", count)


phone_patch(ble, "int32_t uhal_advertising_start(uint8_t time_out)\n{",
            "int32_t uhal_advertising_start(uint8_t time_out)\n{\n    if(!field_enabled) return -UDRV_INTERNAL_ERR;")
phone_patch(ble, "    .permission = SET_ENC_NO_MITM,", "    .permission = SET_ENC_WITH_MITM,")
phone_patch(ble, "    sec_params.min_key_size   = SEC_PARAMS_MIN_KEY_SIZE;",
            "    sec_params.min_key_size = 16;")
handler = "static void uhal_nus_data_handler(ble_nus_evt_t *p_evt)\n{"
phone_patch(ble, handler, '#include "phone_transport.h"\n' + handler + '\n    field_nus(p_evt); return;')
phone_patch(ble, "    m_conn_handle = p_ble_evt->evt.gap_evt.conn_handle;\n\n    if(ble_parameter.service_mode == DRV_BLE_UART_MODE)",
            "    field_evt(p_ble_evt);\n    if(p_ble_evt->header.evt_id==BLE_GAP_EVT_CONNECTED) m_conn_handle=p_gap_evt->conn_handle;\n    if(ble_parameter.service_mode == DRV_BLE_UART_MODE)")
phone_patch(ble, "        init.config.ble_adv_fast_timeout = APP_ADV_TIMEOUT_IN_SECONDS * 100;",
            "        init.config.ble_adv_fast_timeout = 12000;\n        init.config.ble_adv_on_disconnect_disabled = true;")
phone_patch(ble, "            err_code = ble_advertising_start(&m_advertising, ble_parameter.adv_mode);",
            "            err_code = ble_advertising_start(&m_advertising, ble_parameter.adv_mode);\n            if(err_code!=NRF_SUCCESS)return -UDRV_INTERNAL_ERR;")
phone_patch(ble, "int32_t uhal_nus_write(uint8_t *pdata, uint16_t length)\n{",
            "int32_t uhal_nus_write(uint8_t *pdata, uint16_t length)\n{\n    return -UDRV_INTERNAL_ERR;")
# Prevent passcodes from being printed and disable wireless bootloader entry.
phone_patch(ble, '        case BLE_GAP_EVT_PASSKEY_DISPLAY:', '        case BLE_GAP_EVT_PASSKEY_DISPLAY: break;')
patch(ble, b"#ifdef DFU_SUPPORT\n\n    ble_dfu_buttonless_init_t",
      b"#if defined(DFU_SUPPORT) && !defined(FIELD_PHONE)\n\n    ble_dfu_buttonless_init_t")
for attr, count in (("read_access", 2), ("write_access", 2), ("cccd_write_access", 1)):
    phone_patch(nus, f"    add_char_params.{attr} = SEC_OPEN;",
                f"    add_char_params.{attr} = SEC_MITM;", count)
